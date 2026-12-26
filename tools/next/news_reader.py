"""Private AIHOT desktop reader. One temporary UI on loopback, no device I/O."""
import contextlib
import gzip
import io
import json
import math
import re
import secrets
import threading
import time
import webbrowser
from datetime import datetime, timedelta, timezone
from email.utils import parsedate_to_datetime
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.error import HTTPError
from urllib.request import Request, HTTPRedirectHandler, build_opener

ROOT = Path(__file__).resolve().parents[2]
PAGE = Path(__file__).with_name("ai-news.html")
if not PAGE.is_file():
    PAGE = ROOT / "build/next/ai-news.html"
UA = "Kindle-Desk/35 (personal reader)"
LIMIT = 512 * 1024
BJ = timezone(timedelta(hours=8))
ID = re.compile(r"[a-f0-9]{8}-(?:[a-f0-9]{4}-){3}[a-f0-9]{12}")


class NoRedirect(HTTPRedirectHandler):
    def redirect_request(self, *args):
        return None


def as_seconds(value, now):
    try:
        if str(value).isdigit():
            return int(value)
        return max(1, math.ceil(parsedate_to_datetime(value).timestamp() - now))
    except (ValueError, TypeError, OverflowError):
        return 3600


def decode(stream, enc):
    data = stream.read(LIMIT + 1)
    if len(data) > LIMIT or enc not in ("gzip", "identity"):
        raise ValueError("Unsupported response")
    if enc == "gzip":
        with gzip.GzipFile(fileobj=io.BytesIO(data)) as compressed:
            data = compressed.read(LIMIT + 1)
    if len(data) > LIMIT:
        raise ValueError("Response too large")
    return json.loads(data.decode("utf8"))


class Reader:
    def __init__(self):
        self.http = build_opener(NoRedirect())
        self.accepted = set()
        self.cache = {}
        self.next = {}
        self.pause = 0
        self.lock = threading.Lock()

    def read(self, path):
        # Only the two feeds and the five IDs just returned by the feed.
        if path not in ("hot-topics", "dailies/latest") and path not in self.accepted:
            return 404, None, 0
        now = time.time()
        due = max(self.pause, self.next.get(path, 0))
        if due > now:
            return 429, None, math.ceil(due - now)
        self.next[path] = now + 60
        headers = {"User-Agent": UA, "Accept-Encoding": "gzip", "Accept": "application/json"}
        old = self.cache.get(path)
        if old:
            headers["If-None-Match"] = old[0]
        try:
            with self.http.open(Request("https://aihot.news/api/v1/" + path, headers=headers), timeout=9) as f:
                if f.status != 200 or f.headers.get_content_type() != "application/json":
                    raise ValueError("Unexpected content")
                data = decode(f, f.headers.get("Content-Encoding", "identity"))
                policy = f.headers
        except HTTPError as e:
            with contextlib.closing(e):
                if e.code == 304 and old:
                    data = old[1]
                    policy = e.headers
                elif e.code in (429, 503, 566, 567, 403):
                    wait = as_seconds(e.headers.get("Retry-After"), now)
                    if e.code in (403, 566, 567):
                        wait = max(wait, 3600)
                    self.pause = now + wait
                    return e.code, None, wait
                else:
                    self.cache.pop(path, None)
                    return e.code if e.code >= 400 else 502, None, 0
        if not isinstance(data, dict) or str(data.get("schemaVersion")) != "1":
            raise ValueError("Unexpected format")
        if path == "hot-topics":
            top = [it for it in data["items"] if isinstance(it.get("rank"), int) and 1 <= it["rank"] <= 5]
            if sorted(it["rank"] for it in top) != list(range(1, 6)):
                raise ValueError("Incomplete ranks")
            self.accepted = {"stories/" + it["storyPublicId"] for it in top if ID.fullmatch(it["storyPublicId"])}
            if len(self.accepted) != 5:
                raise ValueError("Invalid story IDs")
            self.cache = {k:v for k,v in self.cache.items() if not k.startswith("stories/") or k in self.accepted}
            # Preserve the site's links, attribution and notice, never collect ranks 6 to 10.
            data = dict(data, items=top, count=5)
        elif path == "dailies/latest":
            issue = data["report"]["date"]
            today = datetime.now(BJ)
            next_issue = today.replace(hour=8, minute=0, second=0, microsecond=0)
            if next_issue <= today:
                next_issue += timedelta(days=1)
            if issue == str(today.date()) or today.hour < 8:
                self.next[path] = max(self.next[path], next_issue.timestamp())
            else:
                self.next[path] = now + 3600
        elif data["story"]["publicId"] != path.split("/")[-1]:
            raise ValueError("Mismatched story")
        ctl = policy.get("Cache-Control", "").lower()
        age = re.search(r"(?:^|,)\s*max-age=(\d+)", ctl)
        if age:
            self.next[path] = max(self.next[path], now + int(age.group(1)))
        tag = policy.get("ETag") or (old[0] if old else None)
        if tag and "no-store" not in ctl:
            self.cache[path] = (tag, data)
        else:
            self.cache.pop(path, None)
        return 200, data, 0


class Window(BaseHTTPRequestHandler):
    def setup(self):
        super().setup()
        self.connection.settimeout(10)

    def log_message(self, *args):
        pass

    def reply(self, code, body=b"", mime="application/json", wait=0):
        self.send_response(code)
        self.send_header("Content-Type", mime+"; charset=utf-8")
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Frame-Options", "DENY")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("Content-Length", str(len(body)))
        if wait:
            self.send_header("Retry-After", str(wait))
        self.end_headers()
        with contextlib.suppress(ConnectionError):
            self.wfile.write(body)

    def do_GET(self):
        app = self.server
        if self.headers.get("Host") != app.host or self.headers.get("Sec-Fetch-Site") not in (None,"none","same-origin"):
            return self.reply(403)
        if self.path == app.entry:
            app.last = time.monotonic()
            return self.reply(200, app.page, "text/html")
        if not self.path.startswith("/read/") or self.headers.get("X-Preview") != app.nonce:
            return self.reply(404)
        app.last = time.monotonic()
        if not app.reader.lock.acquire(blocking=False):
            return self.reply(409)
        try:
            code, payload, wait = app.reader.read(self.path[6:])
            data = json.dumps(payload, ensure_ascii=False, allow_nan=False).encode("utf8")
        except (OSError, EOFError, ValueError, KeyError, TypeError, AttributeError, OverflowError):
            return self.reply(502)
        finally:
            app.reader.lock.release()
        self.reply(code, data, wait=wait)


def create():
    page = PAGE.read_text(encoding="utf8")
    service = ThreadingHTTPServer(("127.0.0.1", 0), Window)
    service.host = "127.0.0.1:" + str(service.server_port)
    service.nonce = secrets.token_hex(16)
    service.entry = "/" + secrets.token_hex(16)
    service.page = page.replace("LOCAL_SESSION", service.nonce).encode("utf8")
    service.reader = Reader()
    service.timeout = 1
    service.last = time.monotonic()
    return service


if __name__ == "__main__":
    with create() as app:
        print("正在打开每日 AI 资讯。仅本机访问，关闭此窗口即可停止。")
        print("连续 15 分钟没有取数会自动结束。")
        url = "http://"+app.host+app.entry
        webbrowser.open(url)
        print("如未打开，请在本机浏览器访问 "+url)
        with contextlib.suppress(KeyboardInterrupt):
            while time.monotonic()-app.last < 900:
                app.handle_request()
