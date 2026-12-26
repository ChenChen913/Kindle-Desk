"""Offline draft check, without reading or writing a device or a user's DN1 records."""
import argparse
import os
from pathlib import Path
import re
import tempfile
import unicodedata

ROOT = Path(__file__).resolve().parents[2]
LIMIT = 16 * 1024
SLOTS = 6
ORIENTATIONS = ((1072, 1448), (1448, 1072))


def parse_tasks(raw):
    if len(raw) > LIMIT:
        raise ValueError("文本超过 16 KB")
    try:
        text = raw.decode("utf-8-sig")
    except UnicodeDecodeError as error:
        raise ValueError("请选择 UTF-8 文本") from error
    tasks = []
    duplicates = []
    for line, row in enumerate(text.replace("\r\n", "\n").replace("\r", "\n").split("\n"), 1):
        if any(unicodedata.category(ch) in {"Cc", "Cf", "Zl", "Zp"} and ch != "\t" for ch in row):
            raise ValueError(f"第 {line} 行有控制符或隐藏字符")
        title = unicodedata.normalize("NFC", " ".join(row.split()))
        if not title:
            continue
        if len(title) > 80:
            raise ValueError(f"第 {line} 行超过 80 个字符")
        if title in tasks:
            duplicates.append(line)
        elif len(tasks) == SLOTS:
            raise ValueError(f"第 {line} 行超过每天六项，请分到其他日期")
        else:
            tasks.append(title)
    if not tasks:
        raise ValueError("没有待办内容")
    return tasks, duplicates


def ui_glyphs(header):
    table = re.search(r"static const Glyph labels\[\]=\{(.*?)\};", header, re.S)
    if not table:
        raise ValueError("未找到时钟界面字形表，请先构建 daily")
    return {chr(int(n)) for n in re.findall(r"\{(\d+),", table[1])} | {" "}


def fit_size(text, width, measure):
    for size in (46, 42, 38, 34, 32):
        if measure(text, size) <= width:
            return size
    return None


def preview(tasks, ui, font_file):
    # Imported only by the PC renderer. Parsing tests run without font packages.
    from fontTools.ttLib import TTFont
    from PIL import Image, ImageDraw, ImageFont

    needed = set("".join(tasks))
    with TTFont(str(font_file)) as face:
        coverage = set(map(chr, face.getBestCmap()))
    missing = needed - coverage
    if missing:
        codes = " ".join(f"U+{ord(ch):04X}" for ch in sorted(missing))
        raise ValueError("预览字体缺字 " + codes)
    fonts = {}
    for size in (46, 42, 38, 34, 32):
        font = ImageFont.truetype(str(font_file), size, layout_engine=ImageFont.Layout.BASIC)
        font.set_variation_by_axes([475])
        fonts[size] = font

    def measure(text, size):
        left, _, right, _ = fonts[size].getbbox(text)
        return max(right, fonts[size].getlength(text)) - min(0, left)

    screens = []
    for w, h in ORIENTATIONS:
        screen = Image.new("L", (w, h), 255)
        draw = ImageDraw.Draw(screen)
        side = round(w * .052)
        draw.text((side, h * .085), "每日手记", font=fonts[46], anchor="lm", fill=0)
        draw.text((w-side, h * .085), "电脑预览  ·  未导入", font=fonts[34], anchor="rm", fill=0)
        draw.line((side, h * .148, w-side, h * .148), fill=0, width=3)
        draw.text((w/2, h * .214), f"待办   {len(tasks)} / {SLOTS}", font=fonts[42], anchor="mm", fill=0)
        # Keep the checkbox and remove action at native/notes.h coordinates.
        # The short sentence includes its own time, so it uses the unit slot.
        for i, text in enumerate(tasks):
            cy = round(h * (.328 + .087*i))
            x, edge = side + 94, w-side-175
            size = fit_size(text, edge-x-16, measure)
            if size is None:
                raise ValueError(f"去重后第 {i+1} 项在宽 {w} 的屏幕上放不下，请缩短或分行")
            draw.rectangle((side+10, cy-27, side+64, cy+27), outline=0, width=3)
            draw.text((x, cy), text, font=fonts[size], anchor="lm", fill=0)
            draw.text((w-side-77, cy), "移除", font=fonts[34], anchor="mm", fill=0)
        draw.line((side, h * .854, w-side, h * .854), fill=0, width=2)
        draw.text((w/2, h * .91), "仅检查短句和字形，未读取设备清单", font=fonts[32], anchor="mm", fill=0)
        screens.append(screen)
    return screens, needed - ui


def main():
    parser = argparse.ArgumentParser(description="只在电脑检查手记草稿，生成两张私有预览")
    parser.add_argument("draft", type=Path, nargs="?", default=Path(__file__).with_name("tasks.txt"))
    args = parser.parse_args()
    try:
        with args.draft.open("rb") as source:
            tasks, duplicates = parse_tasks(source.read(LIMIT+1))
        ui = ui_glyphs((ROOT/"build/daily_glyphs.h").read_text(encoding="ascii"))
        font = os.environ.get("CLOCK_UI_FONT", str(ROOT / "assets/DeskUI.ttf"))
        screens, extra = preview(tasks, ui, font)
        folder = ROOT/"build"/"note-previews"
        folder.mkdir(parents=True, exist_ok=True)
        out = Path(tempfile.mkdtemp(prefix="draft-", dir=folder))
        for image, name in zip(screens, ("portrait.png", "wide.png")):
            image.save(out/name)
        print(f"共 {len(tasks)} 项，重复 {len(duplicates)} 行，旧界面需补 {len(extra)} 个字形")
        print("竖屏和横屏均可单行显示，预览在", out)
    except (ValueError, OSError) as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
