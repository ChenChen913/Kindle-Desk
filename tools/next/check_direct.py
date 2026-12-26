"""Native transport and mobile page checks. All data are synthetic."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile

from playwright.sync_api import sync_playwright, expect

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from build_screenprobe import ROOT, zig_cc
from share_build import prepare_share

prepare_share(ROOT, ROOT/"build")
with tempfile.TemporaryDirectory(dir=ROOT/".deps") as tmp:
    for arch in ("x86_64-linux-musl","arm-linux-musleabi"):
        program = Path(tmp)/"test"
        zig_cc(arch,ROOT/"tests/share_transport.c",program)
        cmd = [program.relative_to(ROOT).as_posix()]
        if arch.startswith("arm"):
            cmd = [(".deps/arm-test/qemu-arm" if Path(".deps/arm-test/qemu-arm").exists() else "qemu-arm"),"-cpu","cortex-a9",*cmd]
        if os.name=="nt":
            cmd = ["wsl.exe","-d","Ubuntu","--exec",*cmd]
        subprocess.run(cmd,cwd=ROOT,check=True,timeout=50)
        print(arch,"native transport passed",flush=True)

with sync_playwright() as pw:
    browser=pw.chromium.launch(channel="msedge",headless=True)
    page=browser.new_page(viewport={"width":360,"height":740},has_touch=True)
    page.set_default_timeout(4500)
    requests=[]
    def route(req):
        if req.request.method=="GET":
            req.fulfill(path=Path(__file__).with_name("send_kindle.html"),content_type="text/html; charset=utf-8")
        else:
            requests.append((req.request.url,req.request.post_data,req.request.headers["x-session"]))
            req.fulfill(status=204)
    page.route("**/*",route)
    for mode in ("n","p"):
        url="http://192.168.1.2:50001/"
        page.goto("about:blank")
        page.goto(url+"#"+mode+"1"*32)
        page.wait_for_function("!location.hash")
        entry=page.locator("#draft")
        send=page.locator("#send")
        entry.fill("A" if mode=="n" else "90.2,0")
        expect(send).to_be_disabled()
        if mode=="n":
            entry.fill("读书\n下午３点取快递\n读书")
            expect(page.locator("#status")).to_contain_text("合并 1")
        else:
            entry.fill("-33.86, 151.21")
        for width in (320,390,360):
            page.set_viewport_size({"width":width,"height":740})
            assert page.evaluate("document.documentElement.scrollWidth<=innerWidth")
        page.screenshot(path=ROOT/"build/next"/("direct-"+mode+".png"),full_page=True)
        send.tap()
        expect(page.locator("#title")).to_contain_text("已发送")
        assert not entry.input_value()
        assert requests[-1]==(url+("notes" if mode=="n" else "place"),
                              "读书\n下午3点取快递" if mode=="n" else "-33.8600,151.2100","1"*32)
    page.goto("about:blank")
    page.goto(url)
    expect(page.locator("#notice")).to_contain_text("系统浏览器")
    expect(page.locator("#form")).to_be_hidden()
    assert len(requests)==2
    browser.close()
print("Direct phone pages OK: three widths, notes, coordinates, origin, confirmation")
