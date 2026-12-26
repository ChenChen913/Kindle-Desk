"""Shared glyph converter for the daily clock."""
from fontTools.pens.basePen import BasePen


class Outline(BasePen):
    """Keep the original quadratic outlines as equivalent cubic Cairo curves."""
    def __init__(self, glyphs):
        super().__init__(glyphs)
        self.output = []

    def add(self, tag, *points):
        self.output.append(tag)
        for point in points:
            self.output.extend(round(v) for v in point)

    def _moveTo(self, p):
        self.add(1, p)

    def _lineTo(self, p):
        self.add(2, p)

    def _curveToOne(self, a, b, c):
        self.add(3, a, b, c)

    def _closePath(self):
        self.add(4)
