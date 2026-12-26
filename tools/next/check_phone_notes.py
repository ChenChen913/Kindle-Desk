"""Run both sides on loopback with synthetic input and a real rendered QR."""
import http.client
import random
import string
from pathlib import Path
import tempfile
import threading

import cv2
import numpy as np
from playwright.sync_api import expect, sync_playwright

from unittest.mock import patch
from phone_notes import ROOT, Relay, choose_address, qr_png


with patch("socket.getaddrinfo", return_value=[(0, 0, 0, "", (ip, 0)) for ip in
                                             ["127.0.0.1", "192.168.1.2", "192.168.1.2", "203.0.113.1"]]), \
        patch("builtins.input", return_value="1"), patch("builtins.print"):
    assert choose_address() == "192.168.1.2"


def launch(seconds=35):
    relay = Relay(seconds=seconds)
    thread = threading.Thread(target=relay.serve, daemon=True)
    thread.start()
    return relay, thread


def request(server, route, token, body=b"1"):
    client = http.client.HTTPConnection("127.0.0.1", server.server_port, timeout=3)
    try:
        client.request("POST", route, body, {"X-Session": token, "Origin": "http://"+server.host})
        res = client.getresponse()
        res.read()
        return res.status
    finally:
        client.close()


def check_closed(server):
    try:
        request(server, "/submit", server.secret)
    except ConnectionRefusedError:
        return
    raise AssertionError("stale endpoint")


def check_codes():
    # Same seed as the six failed detections in the v29 regression sample.
    rng = random.Random(20261222)
    alphabet = string.ascii_letters+string.digits+"-_"
    for host in ["127.0.0.1"]*50 + ["192.168.100.222", "10.0.0.2", "172.16.10.11"]:
        url = f"http://{host}:52000/#"+"".join(rng.choice(alphabet) for _ in range(32))
        arr = cv2.imdecode(np.frombuffer(qr_png(url), np.uint8), cv2.IMREAD_GRAYSCALE)
        assert arr.shape[0] == arr.shape[1] <= 288
        assert cv2.QRCodeDetector().detectAndDecode(arr)[0] == url
    print("QR OK: 50 original samples and 3 synthetic LAN URLs")


check_codes()
with tempfile.TemporaryDirectory(dir=ROOT/"build") as folder, sync_playwright() as pw:
    browser = pw.chromium.launch(channel="msedge", headless=True, args=["--no-proxy-server"])
    desk = browser.new_page(viewport={"width": 920, "height": 860})
    phone = browser.new_page(viewport={"width": 360, "height": 700}, has_touch=True)
    errors = []
    for page in (desk, phone):
        page.set_default_timeout(8000)
        page.on("pageerror", lambda e: errors.append(str(e)))
        page.route("**/*", lambda route: route.continue_() if route.request.url.startswith("http://127.0.0.1:") else route.abort())
    relay, thread = launch()
    assert request(relay.phone, "/submit", "expired") == 403
    assert request(relay.phone, "/submit", relay.phone.secret, b" "*16384) == 422
    for length in [16385]*20+[32768, 65536, 99999]:
        assert request(relay.phone, "/submit", relay.phone.secret, b" "*length) == 413
        assert not relay.tasks
    assert request(relay.phone, "/status", relay.phone.secret) == 410
    desk.goto(relay.desk.url)
    qr = desk.locator("#qr")
    qr.wait_for()
    qr.evaluate("image => image.decode()")
    assert qr.evaluate("image => image.naturalWidth === image.width")
    image = cv2.imdecode(np.frombuffer(qr.screenshot(), np.uint8), cv2.IMREAD_GRAYSCALE)
    url = cv2.QRCodeDetector().detectAndDecode(image)[0]
    assert url == relay.phone.url
    phone.goto(url)
    assert "#" not in phone.url and "#" not in desk.url
    entry = phone.locator("#draft")
    sent = []
    phone.on("request", lambda req: sent.append(req.method))
    submit = phone.locator("#submit")
    expect(submit).to_be_disabled()
    for invalid, hint in (("1"*17,"超出 1 字"), ("一\n二\n三\n四\n五\n六\n七","第 7 行"),
                          ("读书\nabc","第 2 行"), ("读书\u200b","第 1 行"),
                          ("　\t ","共 0 项"), (" "*16385,"分批填写")):
        entry.fill(invalid)
        expect(submit).to_be_disabled()
        expect(phone.locator("#count")).to_contain_text(hint)
        assert not sent and not relay.tasks
        assert request(relay.phone, "/submit", relay.phone.secret, invalid.encode()) == (
            413 if len(invalid.encode()) > 16384 else 422)
    entry.fill("1"*16+"\n二\n三\n四\n五\n六\n六")
    expect(submit).to_be_enabled()
    expect(phone.locator("#count")).to_have_text("共 6 项，已合并 1 行重复内容")
    entry.fill(" 下午３点取快递\n明早读书\n下午3点取快递")
    expect(phone.locator("#count")).to_have_text("共 2 项，已合并 1 行重复内容")
    assert not phone.locator("#info").inner_text() and not sent
    for width in (320, 390, 360):
        phone.set_viewport_size({"width":width,"height":700})
        assert phone.evaluate("document.documentElement.scrollWidth<=innerWidth")
    phone.screenshot(path=ROOT/"build/next/phone-write.png", full_page=True)
    # A server limit error must leave the user's draft editable for resubmission.
    phone.route("**/submit", lambda route: route.fulfill(status=413, json={"message":"文字太多，请分批填写"}), times=1)
    submit.tap()
    expect(phone.locator("#info")).to_contain_text("分批填写")
    expect(entry).to_be_editable()
    assert "明早读书" in entry.input_value() and not relay.tasks
    assert sent == ["POST"]
    sent.clear()
    submit.tap()
    phone.get_by_text("已提交，请在电脑上核对").wait_for()
    assert sent == ["POST"] and not entry.input_value()
    desk.locator("#review").wait_for()
    assert desk.locator("li").all_text_contents() == ["下午3点取快递", "明早读书"]
    check_closed(relay.phone)
    desk.screenshot(path=ROOT/"build/next/phone-review.png", full_page=True)
    with desk.expect_download() as event:
        desk.locator("#accept").click()
    download = event.value
    dest = Path(folder)/download.suggested_filename
    assert dest.name == "tasks.txt"
    download.save_as(dest)
    assert dest.read_bytes() == "下午3点取快递\r\n明早读书\r\n".encode()
    thread.join(3)
    assert relay.closed and not thread.is_alive() and not relay.tasks
    check_closed(relay.desk)
    old = relay.phone.secret
    relay, thread = launch()
    for size in (1, 100, 4096, 16384) * 5:
        assert request(relay.phone, "/submit", old, b"x"*size) == 403
        assert not relay.tasks and not relay.closed
    desk.goto(relay.desk.url)
    desk.locator("#cancel").click()
    thread.join(3)
    assert relay.closed and not thread.is_alive()
    check_closed(relay.phone)
    relay, thread = launch(0.2)
    thread.join(3)
    assert not thread.is_alive() and not errors, errors
    check_closed(relay.phone)
    check_closed(relay.desk)
    browser.close()
    print("Local relay OK: QR, local-only draft checks, 3 widths, duplicate count, server validation, one submission, approval, export, cancellation and expiry")
