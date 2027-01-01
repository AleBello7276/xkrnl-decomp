import unittest

from tools import gen_case_table


class CaseTableTests(unittest.TestCase):
    def test_generated_header_is_current(self):
        self.assertEqual(
            gen_case_table.OUTPUT.read_text(encoding="utf-8"),
            gen_case_table.render(),
        )

    def test_case_boundaries_and_exceptions(self):
        upper, lower = gen_case_table.case_maps()
        self.assertEqual((len(upper), len(lower)), (636, 673))
        for ch, expected in [
            (0x0060, 0x0060), (0x0061, 0x0041), (0x007A, 0x005A), (0x007B, 0x007B),
            (0x00DF, 0x00DF), (0x00FF, 0x0178), (0x01C5, 0x01C5), (0x01C6, 0x01C4),
            (0x03C2, 0x03A3), (0x03C3, 0x03A3), (0x10D0, 0x10D0), (0xFF5A, 0xFF3A),
        ]:
            self.assertEqual(upper.get(ch, ch), expected)
        for ch, expected in [
            (0x0040, 0x0040), (0x0041, 0x0061), (0x005A, 0x007A), (0x005B, 0x005B),
            (0x03A3, 0x03C3), (0x10A0, 0x10D0), (0x10C5, 0x10F5), (0x10C6, 0x10C6),
            (0x1F08, 0x1F00), (0xFF21, 0xFF41), (0xFFFF, 0xFFFF),
        ]:
            self.assertEqual(lower.get(ch, ch), expected)

    def test_every_packed_lookup(self):
        upper, lower = gen_case_table.case_maps()
        pages, up, down, deltas = gen_case_table.build_table()
        self.assertEqual((len(pages), len(up), len(down), len(deltas)), (256, 208, 208, 992))
        for ch in range(0x10000):
            block = pages[ch >> 8] + ((ch >> 4) & 15)
            up_delta = deltas[up[block] * 4 + (ch & 15)]
            down_delta = deltas[down[block] * 4 + (ch & 15)]
            self.assertEqual((ch - up_delta) & 0xFFFF, upper.get(ch, ch), hex(ch))
            self.assertEqual((ch + down_delta) & 0xFFFF, lower.get(ch, ch), hex(ch))


if __name__ == "__main__":
    unittest.main()
