"""Render four library covers locally and fetch the pinned Windows book converter."""
import argparse
import hashlib
import io
import os
from pathlib import Path
from urllib.request import urlopen
from zipfile import ZipFile

from playwright.sync_api import sync_playwright

NAMES = ("clock", "timer", "notes", "study", "guide")

ROOT = Path(__file__).resolve().parents[1]
KIT = ROOT / ".deps/guide/kf8/epub3-kindle.exe"
URL = ("https://github.com/cbz-tools/Epub3-Kindle/releases/download/"
       "v0.5.5/epub3-kindle-v0.5.5-windows-x64.zip")
ZIP_HASH = "2c32ffef8236ec810961b144a56a4efd0e70915f9f83e8ee4a6de7ae9c00ff27"
EXE_HASH = "6ffa3a5f6b668a68fa088d33ba779eb910bdb7bb97d9cfba6e40ae316754d947"


def converter():
    if os.environ.get("EPUB3_KINDLE"):
        print("Using user-supplied converter", os.environ["EPUB3_KINDLE"])
        return
    if os.name != "nt":
        raise RuntimeError("Set EPUB3_KINDLE to the v0.5.5 converter for this system")
    if not KIT.is_file():
        with urlopen(URL, timeout=90) as response:
            data = response.read(64 << 20)
        if hashlib.sha256(data).hexdigest() != ZIP_HASH:
            raise ValueError("Invalid converter archive")
        with ZipFile(io.BytesIO(data)) as archive:
            name, = [p for p in archive.namelist() if Path(p).name == KIT.name]
            exe = archive.read(name)
        if hashlib.sha256(exe).hexdigest() != EXE_HASH:
            raise ValueError("Unexpected converter binary")
        KIT.parent.mkdir(parents=True, exist_ok=True)
        KIT.write_bytes(exe)
    if hashlib.sha256(KIT.read_bytes()).hexdigest() != EXE_HASH:
        raise ValueError("Unexpected cached converter binary")


def render(redraw=False):
    output = ROOT / "build/next"
    output.mkdir(parents=True, exist_ok=True)
    if not redraw:
        for name in NAMES:
            icon = ROOT / "assets/covers" / (name + ".png")
            (output / icon.name).write_bytes(icon.read_bytes())
        return
    with sync_playwright() as pw:
        browser = pw.chromium.launch(channel="msedge", headless=True)
        page = browser.new_page(viewport={"width": 1072, "height": 1448}, offline=True)
        for name in NAMES:
            path = ROOT / (f"tools/next/{name}-cover.svg" if name in ("study", "guide") else f"assets/{name}.svg")
            page.set_content('<body style="margin:0">' + path.read_text(encoding="utf8"))
            if name not in ("study", "guide"):
                page.locator("svg").evaluate("""el => {
                    el.id='print'
                    el.style='position:absolute;top:0;left:0;background:white;width:1072px;height:1448px'
                }""")
            page.evaluate("document.fonts.ready")
            page.screenshot(path=output / (name + ".png"))
        browser.close()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--redraw", action="store_true", help="Use SVGs and local fonts instead of release PNGs")
    converter()
    render(parser.parse_args().redraw)
