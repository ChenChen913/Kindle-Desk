"""Create the 47-topic standalone guide and an isolated regression sample."""
from hashlib import sha256
import struct
import zlib
from PIL import ImageFont
from fontTools.ttLib import TTFont
if __package__:
    from .guide import ROOT, PAGES
else:
    from guide import ROOT, PAGES


def sections():
    """102 synthetic sections exercise text paging without an original book."""
    line = "读书时间。第一行记录测试文字，第二行检查阅读位置。"
    sample = ("阅读测试" + line * 4 + "\n") * 48
    return [sample] * 102 + ["\n".join([name, *body]) for name, _, *body in PAGES]


def glyph(font, ch):
    # Each cell is a grayscale font mask. Keep an ideographic baseline.
    mask, (x,y) = font.getmask2(ch, "L", anchor="ms")
    w,h = mask.size
    x += 23
    y += 38
    pixels = bytes(mask)
    cell = bytearray(46*46)
    for row in range(h):
        if 0 <= y+row < 46:
            a,b = max(0,-x),min(w,46-x)
            start = (y+row)*46+x
            cell[start+a:start+b] = pixels[row*w+a:row*w+b]
    assert len(cell)==2116 and (ch.isspace() or any(cell)), repr(ch)
    return cell


MASKS = ROOT / "assets/DeskText.bin"


def make_masks(font_path):
    # Preserve native 46x46 grayscale rasterization when subsetting. Saving a
    # reduced variable TTF before rendering changes the edge coverage.
    chars = sorted(set("".join(sections())) - {"\n"})
    with TTFont(font_path) as face:
        assert set(map(ord, chars)) <= set(face.getBestCmap())
    font = ImageFont.truetype(str(font_path), 42, layout_engine=ImageFont.Layout.BASIC)
    font.set_variation_by_axes([500])
    out = b"".join(struct.pack("<I", ord(c)) + glyph(font, c) for c in chars)
    MASKS.write_bytes(zlib.compress(out, 9))


def build(help_only=False):
    # Keep the old section numbers for the shared text renderer. The reserved
    # offsets are all zero and no book text or book glyphs enter the package.
    book = ["\n".join([name, *body]) for name, _, *body in PAGES] if help_only else sections()
    chars = sorted(set("".join(book))-{"\n"})
    assert len(chars) < 8192
    cells = dict(struct.iter_unpack("<I2116s", zlib.decompress(MASKS.read_bytes())))
    if not set(map(ord, chars)) <= cells.keys():
        raise ValueError("New guide characters require regenerating assets with tools/fonts.py")
    codes = {ch: i+1 for i,ch in enumerate(chars)}
    codes["\n"] = 0
    offsets = [0]
    stream = bytearray()
    for text in book:
        assert 0 < len(text) < 32000
        for ch in text:
            flags = 0x8000 if ch in "，。；：、？！…」』）】﹔﹕﹖﹗》,.!?:;" else 0
            flags |= 0x4000 if ch in "「『（【《" else 0
            stream += struct.pack("<H", codes[ch] | flags)
        offsets.append(len(stream)//2)
    out = ROOT / ("build/next/help-v1.dat" if help_only else "build/fixtures/study-v1.dat")
    out.parent.mkdir(exist_ok=True,parents=True)
    index = [0]*102+offsets if help_only else offsets
    header = struct.pack(f"<8s{1+len(index)}I", b"DSHELP01" if help_only else b"DSBOOK01",len(chars),*index)
    with out.open("wb") as dest:
        dest.write(header)
        dest.write(stream)
        for ch in chars:
            dest.write(cells[ord(ch)])
    payload = out.read_bytes()
    assert len(payload) == len(header) + len(stream) + len(chars)*2116
    for a,b,text in zip(offsets, offsets[1:],book):
        values = struct.unpack_from(f"<{b-a}H",payload,len(header)+2*a)
        assert "".join(chars[(v & 0x3fff)-1] if v else "\n" for v in values) == text
    print("standalone" if help_only else "synthetic regression data",len(PAGES),"help sections", len(chars),"glyphs",
          len(payload),sha256(payload).hexdigest())


if __name__ == "__main__":
    import argparse
    parser=argparse.ArgumentParser()
    parser.add_argument("--legacy",action="store_true",help="Also generate the synthetic legacy paging test input")
    if parser.parse_args().legacy:
        build()
    build(help_only=True)
