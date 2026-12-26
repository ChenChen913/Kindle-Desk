import unittest

from tools.next.note_check import LIMIT, fit_size, parse_tasks, ui_glyphs


class DraftCheck(unittest.TestCase):
    def test_bom_newlines_and_duplicate_lines(self):
        source = "\ufeff  读书\t20 分钟 \r\n\n散步\r读书 20 分钟\n".encode()
        self.assertEqual(parse_tasks(source), (["读书 20 分钟", "散步"], [4]))

    def test_non_utf8_and_hidden_controls(self):
        for raw in (b"\xff", b" ", b"a\x00b", "a\u202eb".encode(), "a\u200bb".encode()):
            with self.subTest(raw=raw), self.assertRaises(ValueError):
                parse_tasks(raw)

    def test_limits_do_not_truncate(self):
        self.assertEqual(parse_tasks(b"x"*80)[0], ["x"*80])
        for raw in (b"x"*81, b"x" + b" "*LIMIT, b"1\n2\n3\n4\n5\n6\n7"):
            with self.assertRaises(ValueError):
                parse_tasks(raw)
        self.assertEqual(len(parse_tasks(b"1\n2\n3\n4\n5\n6\n1")[0]), 6)

    def test_ui_subset_and_width(self):
        glyphs = ui_glyphs("static const Glyph labels[]={{65,676,labels_0},{35835,1000,ui_35835}};")
        self.assertEqual(glyphs, set(" 读A"))
        with self.assertRaises(ValueError):
            ui_glyphs("static const Glyph figures[]={};")
        def measure(text, size):
            return len(text)*size
        self.assertEqual(fit_size("读书", 92, measure), 46)
        self.assertEqual(fit_size("读书", 64, measure), 32)
        self.assertIsNone(fit_size("读书", 63, measure))
