"""Rebuild two renamed OFL subsets from user-supplied Noto SC variable TTFs."""
from pathlib import Path
from fontTools import subset
from fontTools.ttLib import TTFont


ASSETS = Path(__file__).resolve().parents[1] / "assets"


def font_subset(path, family, chars):
    with TTFont(path, recalcTimestamp=False) as font:
        if font["head"].unitsPerEm != 1000 or "fvar" not in font:
            raise ValueError("Supply a Noto SC variable TrueType font (1000 units)")
        if not set(map(ord, chars)) <= set(font.getBestCmap()):
            raise ValueError("The font does not cover the selected characters")
        opt = subset.Options()
        opt.layout_features = []
        opt.name_IDs = [0, 1, 2, 3, 4, 5, 6, 13, 14]
        opt.hinting = False
        opt.drop_tables += ["BASE", "vhea", "vmtx"]
        sub = subset.Subsetter(opt)
        sub.populate(text="".join(sorted(set(chars))))
        sub.subset(font)
        for rec in font["name"].names:
            if rec.nameID in (1, 3, 4, 6, 16, 18, 21, 25):
                rec.string = family.encode(rec.getEncoding())
        font.save(ASSETS / (family + ".ttf"))


if __name__ == "__main__":
    import argparse
    from daily_data import make_daily
    from next.study_data import make_masks
    from tempfile import TemporaryDirectory

    parser = argparse.ArgumentParser()
    parser.add_argument("sans", type=Path)
    parser.add_argument("serif", type=Path)
    args = parser.parse_args()
    with TemporaryDirectory(dir=ASSETS.parent) as tmp:
        make_daily(ASSETS, Path(tmp), args.sans)
    make_masks(args.serif)
