"""Build the standalone USB draft editor with the current Kindle character set."""
import sys
from tempfile import TemporaryDirectory

from note_check import ROOT, ui_glyphs

OUT = ROOT / "build/next/usb-notes.html"


def build():
    header = (ROOT / "build/daily_glyphs.h").read_text(encoding="ascii")
    valid = "".join(sorted(ch for ch in ui_glyphs(header)
                           if "0" <= ch <= "9" or "\u4e00" <= ch <= "\u9fff"))
    assert len(valid) >= 6773 and valid.startswith("0123456789")
    source = (ROOT / "tools/next/usb_notes.html").read_text(encoding="utf8")
    assert source.count("/*CHARACTERS*/") == 1
    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_text(source.replace("/*CHARACTERS*/", valid), encoding="utf8")
    print("USB draft editor", len(valid), "characters and digits")


def check():
    from playwright.sync_api import sync_playwright
    with TemporaryDirectory(dir=ROOT/"build") as tmp, sync_playwright() as pw:
        browser = pw.chromium.launch(channel="msedge", headless=True)
        page = browser.new_page(offline=True)
        page.set_default_timeout(5000)
        errors = []
        page.on("pageerror", lambda error: errors.append(str(error)))
        page.on("request", lambda req: errors.append(req.url) if req.url.startswith("http") else None)
        page.goto(OUT.as_uri())
        entry, save = page.locator("#input"), page.locator("#save")
        assert save.is_disabled()
        page.locator("#sample").click()
        assert page.locator("#sample").is_disabled()
        assert page.locator("li").count() == 3
        for w, h in ((1100, 820), (390, 760), (320, 680)):
            page.set_viewport_size({"width": w, "height": h})
            assert page.evaluate("document.documentElement.scrollWidth<=innerWidth")
            page.screenshot(path=OUT.with_name(f"usb-{w}.png"), full_page=True)
        for value in ("1\n2\n3\n4\n5\n6\n7", "1"*17, "字，字", "A", "空\u200b白",
                      "1\n🕐", " "*16384+"1", "　\n"):
            entry.fill(value)
            assert save.is_disabled() and page.locator("li").count() == 0
        entry.fill("１"*16+"\n2\n3\n4\n5\n6\n６")
        assert save.is_enabled() and page.locator("li").count() == 6
        entry.fill("\ufeff读书 20 分钟\r\n\n 下午３点取快递\n读书20分钟\n")
        assert "合并 1 行" in page.locator("#message").inner_text()
        with page.expect_download() as event:
            save.click()
        download = event.value
        assert download.suggested_filename == "tasks.txt"
        from pathlib import Path
        path = Path(tmp)/"tasks.txt"
        download.save_as(path)
        assert path.read_bytes() == "读书20分钟\r\n下午3点取快递\r\n".encode()
        assert not errors, errors
        browser.close()
    print("Offline OK: sample, 3 widths, limits, no unsupported characters, duplicates, UTF-8 export")


if __name__ == "__main__":
    build()
    if "--check" in sys.argv:
        check()
