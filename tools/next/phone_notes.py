"""One-shot draft relay for a trusted LAN. No device access or saved server state."""
import argparse
import base64
import ipaddress
import json
import re
import secrets
import select
import socket
import time
import webbrowser
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path

import cv2
import numpy as np

from note_check import ROOT, ui_glyphs

LOCAL = "127.0.0.1"
NETWORKS = tuple(map(ipaddress.ip_network, ("10.0.0.0/8", "172.16.0.0/12", "192.168.0.0/16")))


def qr_png(url):
    # Verify the exact raster that the desktop will display. A valid pattern
    # occasionally eludes the detector. Re-encode the same URL, never log it.
    detector = cv2.QRCodeDetector()
    params = cv2.QRCodeEncoder_Params()
    for level in (cv2.QRCodeEncoder_CORRECT_LEVEL_M, cv2.QRCodeEncoder_CORRECT_LEVEL_Q,
                  cv2.QRCodeEncoder_CORRECT_LEVEL_H, cv2.QRCodeEncoder_CORRECT_LEVEL_L):
        params.correction_level = level
        pixels = cv2.QRCodeEncoder_create(params).encode(url)
        square = np.pad(pixels, 4, constant_values=255)
        scale = 288 // len(square)
        image = cv2.resize(square, None, fx=scale, fy=scale, interpolation=cv2.INTER_NEAREST)
        if detector.detectAndDecode(image)[0] == url:
            ok, png = cv2.imencode(".png", image)
            if ok:
                return png.tobytes()
    raise ValueError("二维码未通过本机识别，请重新启动手机录入")


def clean(text, allowed):
    tasks = []
    for i, line in enumerate(re.split(r"\r\n?|\n", text), 1):
        row = re.sub("[ \t　]", "", line).translate(str.maketrans("０１２３４５６７８９", "0123456789"))
        if not row:
            continue
        if len(row) > 16 or not set(row) <= allowed:
            raise ValueError(f"第 {i} 行请用 16 字以内的常用汉字和数字")
        if row not in tasks:
            tasks.append(row)
        if len(tasks) > 6:
            raise ValueError("一次最多六项")
    if not tasks:
        raise ValueError("请先填写待办")
    return tasks


class Endpoint(HTTPServer):
    allow_reuse_address = False

    def __init__(self, address, desk, relay):
        super().__init__((address, 0), Page)
        self.desk = desk
        self.relay = relay
        self.host = f"{address}:{self.server_port}"
        self.secret = secrets.token_urlsafe(24)
        self.url = f"http://{self.host}/#{self.secret}"

    def get_request(self):
        connection, source = super().get_request()
        connection.settimeout(1.5)
        return connection, source


class Page(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def send(self, status, data, kind="application/json"):
        if kind == "application/json":
            data = json.dumps(data).encode()
        self.send_response(status)
        self.send_header("Content-Type", kind)
        self.send_header("Cache-Control", "no-store")
        self.send_header("Referrer-Policy", "no-referrer")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("Content-Security-Policy", "default-src 'none'; img-src data:; connect-src 'self'; "
                         "script-src 'unsafe-inline'; style-src 'unsafe-inline'; frame-ancestors 'none'; base-uri 'none'")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        if self.path != "/" or self.headers.get("Host") != self.server.host:
            return self.send(404, {})
        role = b"desktop" if self.server.desk else b"phone"
        relay = self.server.relay
        glyphs = b"" if self.server.desk else "".join(sorted(relay.allowed)).encode("utf8")
        page = relay.template.replace(b"__ROLE__", role).replace(b"__GLYPHS__", glyphs)
        self.send(200, page, "text/html; charset=utf-8")

    def discard(self, length, seconds):
        # Do not retain or parse any rejected body. A bounded drain avoids
        # resetting the just-sent HTTP response on Windows.
        deadline = min(self.server.relay.deadline, time.monotonic() + seconds)
        previous = self.connection.gettimeout()
        try:
            while length and time.monotonic() < deadline:
                self.connection.settimeout(max(.01, deadline - time.monotonic()))
                chunk = self.rfile.read1(min(length, 4096))
                if not chunk:
                    break
                length -= len(chunk)
        except OSError:
            pass
        finally:
            self.connection.settimeout(previous)

    def do_POST(self):
        server, relay = self.server, self.server.relay
        header = self.headers.get("Content-Length", "")
        framed = (re.fullmatch(r"[0-9]{1,5}", header) and "Transfer-Encoding" not in self.headers and
                  len(self.headers.get_all("Content-Length")) == 1)
        if (self.headers.get("Host") != server.host or self.headers.get("Origin") != "http://"+server.host or
                not secrets.compare_digest(self.headers.get("X-Session", "").encode(), server.secret.encode())):
            self.send(403, {})
            if framed and int(header) <= 16384:
                self.discard(int(header), .1)
            return
        if not framed:
            return self.send(413, {"message": "请分批填写并重新提交"})
        length = int(header)
        if length > 16384:
            self.discard(length, 1)
            return self.send(413, {"message": "文字太多，请分批填写"})
        raw = self.rfile.read(length)
        if len(raw) != length or relay.expired():
            return self.send(410, {})
        if server.desk:
            if self.path == "/status":
                return self.send(200, {"tasks": relay.tasks, "seconds": int(relay.deadline-time.monotonic()),
                                       "qr": "" if relay.tasks else relay.qr, "local": relay.local})
            if self.path == "/cancel":
                relay.closed = True
                return self.send(200, {})
            if self.path == "/accept" and relay.tasks:
                relay.closed = True
                return self.send(200, {"tasks": relay.tasks})
        elif self.path == "/submit" and not relay.tasks:
            try:
                tasks = clean(raw.decode("utf8"), relay.allowed)
            except ValueError as exc:
                return self.send(422, {"message": str(exc)})
            relay.tasks = tasks
            return self.send(200, {"received": True})
        self.send(410, {})


class Relay:
    def __init__(self, address=LOCAL, seconds=180):
        ip = ipaddress.IPv4Address(address)
        self.local = address == LOCAL
        if not self.local and not any(ip in net for net in NETWORKS):
            raise ValueError("请指定这台电脑的家庭网络 IPv4 地址")
        chars = ui_glyphs((ROOT/"build/daily_glyphs.h").read_text(encoding="ascii"))
        self.allowed = {ch for ch in chars if "0" <= ch <= "9" or "\u4e00" <= ch <= "\u9fff"}
        self.template = Path(__file__).with_suffix(".html").read_bytes()
        self.closed = False
        self.tasks = []
        self.deadline = time.monotonic() + seconds
        self.wall_deadline = time.time() + seconds
        self.desk = Endpoint(LOCAL, True, self)
        try:
            self.phone = Endpoint(address, False, self)
            self.qr = base64.b64encode(qr_png(self.phone.url)).decode()
        except Exception:
            self.desk.server_close()
            if hasattr(self, "phone"):
                self.phone.server_close()
            raise

    def expired(self):
        return self.closed or time.monotonic() >= self.deadline or time.time() >= self.wall_deadline

    def serve(self):
        # Handle at most one submission. Stop listening on the phone interface
        # before accepting the final decision on the desktop.
        sockets = [self.desk, self.phone]
        try:
            while not self.expired():
                for server in select.select(sockets, [], [], 0.2)[0]:
                    if self.expired():
                        break
                    server.handle_request()
                if self.tasks and self.phone in sockets:
                    sockets.remove(self.phone)
                    self.phone.server_close()
        finally:
            self.phone.server_close()
            self.desk.server_close()
            self.closed = True
            self.tasks.clear()


def choose_address():
    # Only list addresses when the user deliberately starts the LAN trial.
    choices = sorted({item[4][0] for item in socket.getaddrinfo(socket.gethostname(), None, socket.AF_INET)
                      if any(ipaddress.ip_address(item[4][0]) in net for net in NETWORKS)})
    if not choices:
        raise SystemExit("没有找到家庭网络地址，请检查电脑连接。")
    print("仅在可信家庭网络使用。手机和电脑应在同一网络。传输为明文 HTTP，请勿发送敏感信息。")
    for index, address in enumerate(choices, 1):
        print(f"{index}  {address}")
    reply = input("输入电脑所在家庭网络的序号开始接收，直接回车取消。").strip()
    if reply not in map(str, range(1, len(choices)+1)):
        raise SystemExit(0)
    return choices[int(reply)-1]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="一次性手机待办试用，默认只允许本机演示")
    parser.add_argument("--address", default=LOCAL, help="仅在可信家庭网络指定本机 IPv4，使用明文 HTTP")
    parser.add_argument("--choose", action="store_true", help="选择家庭网络地址并显示二维码")
    args = parser.parse_args()
    session = Relay(choose_address() if args.choose else args.address)
    print("三分钟内有效。关闭接收请在电脑页点取消，或在本窗口按 Ctrl+C。")
    webbrowser.open(session.desk.url)
    try:
        session.serve()
    except KeyboardInterrupt:
        pass
