"""Generate the 21256.18_D 8:4:4 Unicode case table for ntosrtl/string.c.

The mappings describe this kernel's single-code-unit behavior. Keeping them
explicit makes the result independent of the host's Unicode database.
"""

from pathlib import Path


OUTPUT = Path(__file__).resolve().parents[1] / "src" / "ntosrtl" / "case_table.h"

# Each row gives the first and last uppercase code points (inclusive), the
# first lowercase code point, and the stride used for both sequences.
RANGES = (
    # Basic Latin, Latin-1 and Latin Extended-A/B
    (0x0041, 0x005A, 0x0061, 1),
    (0x00C0, 0x00D6, 0x00E0, 1),
    (0x00D8, 0x00DE, 0x00F8, 1),
    (0x0100, 0x012E, 0x0101, 2),
    (0x0132, 0x0136, 0x0133, 2),
    (0x0139, 0x0147, 0x013A, 2),
    (0x014A, 0x0176, 0x014B, 2),
    (0x0179, 0x017D, 0x017A, 2),
    (0x0182, 0x0184, 0x0183, 2),
    (0x0189, 0x018A, 0x0256, 1),
    (0x01A0, 0x01A4, 0x01A1, 2),
    (0x01B1, 0x01B2, 0x028A, 1),
    (0x01B3, 0x01B5, 0x01B4, 2),
    (0x01C4, 0x01CA, 0x01C6, 3),
    (0x01CD, 0x01DB, 0x01CE, 2),
    (0x01DE, 0x01EE, 0x01DF, 2),
    (0x01FA, 0x0216, 0x01FB, 2),
    # Greek and Coptic
    (0x0388, 0x038A, 0x03AD, 1),
    (0x038E, 0x038F, 0x03CD, 1),
    (0x0391, 0x03A1, 0x03B1, 1),
    (0x03A3, 0x03AB, 0x03C3, 1),
    (0x03E2, 0x03EE, 0x03E3, 2),
    # Cyrillic and Armenian
    (0x0401, 0x040C, 0x0451, 1),
    (0x040E, 0x040F, 0x045E, 1),
    (0x0410, 0x042F, 0x0430, 1),
    (0x0460, 0x0480, 0x0461, 2),
    (0x0490, 0x04BE, 0x0491, 2),
    (0x04C1, 0x04C3, 0x04C2, 2),
    (0x04D0, 0x04EA, 0x04D1, 2),
    (0x04EE, 0x04F4, 0x04EF, 2),
    (0x0531, 0x0556, 0x0561, 1),
    # Latin Extended Additional and Greek Extended
    (0x1E00, 0x1E94, 0x1E01, 2),
    (0x1EA0, 0x1EF8, 0x1EA1, 2),
    (0x1F08, 0x1F0F, 0x1F00, 1),
    (0x1F18, 0x1F1D, 0x1F10, 1),
    (0x1F28, 0x1F2F, 0x1F20, 1),
    (0x1F38, 0x1F3F, 0x1F30, 1),
    (0x1F48, 0x1F4D, 0x1F40, 1),
    (0x1F59, 0x1F5F, 0x1F51, 2),
    (0x1F68, 0x1F6F, 0x1F60, 1),
    (0x1FB8, 0x1FB9, 0x1FB0, 1),
    (0x1FBA, 0x1FBB, 0x1F70, 1),
    (0x1FC8, 0x1FCB, 0x1F72, 1),
    (0x1FD8, 0x1FD9, 0x1FD0, 1),
    (0x1FDA, 0x1FDB, 0x1F76, 1),
    (0x1FE8, 0x1FE9, 0x1FE0, 1),
    (0x1FEA, 0x1FEB, 0x1F7A, 1),
    (0x1FF8, 0x1FF9, 0x1F78, 1),
    (0x1FFA, 0x1FFB, 0x1F7C, 1),
    # Roman numerals, circled letters and fullwidth Latin
    (0x2160, 0x216F, 0x2170, 1),
    (0x24B6, 0x24CF, 0x24D0, 1),
    (0xFF21, 0xFF3A, 0xFF41, 1),
)

# Isolated uppercase/lowercase pairs, including Latin letters with IPA forms.
PAIRS = (
    (0x0178, 0x00FF), (0x0181, 0x0253), (0x0186, 0x0254), (0x0187, 0x0188),
    (0x018B, 0x018C), (0x018E, 0x01DD), (0x018F, 0x0259), (0x0190, 0x025B),
    (0x0191, 0x0192), (0x0193, 0x0260), (0x0194, 0x0263), (0x0196, 0x0269),
    (0x0197, 0x0268), (0x0198, 0x0199), (0x019C, 0x026F), (0x019D, 0x0272),
    (0x019F, 0x0275), (0x01A7, 0x01A8), (0x01A9, 0x0283), (0x01AC, 0x01AD),
    (0x01AE, 0x0288), (0x01AF, 0x01B0), (0x01B7, 0x0292), (0x01B8, 0x01B9),
    (0x01BC, 0x01BD), (0x01F1, 0x01F3), (0x01F4, 0x01F5), (0x0386, 0x03AC),
    (0x038C, 0x03CC), (0x04C7, 0x04C8), (0x04CB, 0x04CC), (0x04F8, 0x04F9),
    (0x1FEC, 0x1FE5),
)


def case_maps() -> tuple[dict[int, int], dict[int, int]]:
    lower = dict(PAIRS)
    for first, last, target, step in RANGES:
        for ch in range(first, last + 1, step):
            lower[ch] = target + ch - first
    upper = {small: capital for capital, small in lower.items()}

    # Final sigma uppercases to sigma. The legacy Georgian mapping only goes down.
    upper[0x03C2] = 0x03A3
    for ch in range(0x10A0, 0x10C6):
        lower[ch] = ch + 0x30
    return upper, lower


def pack_block(deltas: list[int], block: tuple[int, ...]) -> int:
    # Use the first matching 16-entry window, allowing partial overlap at
    # the end. Each byte in the block index addresses a group of four.
    for start in range(0, len(deltas) + 1, 4):
        overlap = min(16, len(deltas) - start)
        if tuple(deltas[start:start + overlap]) == block[:overlap]:
            deltas.extend(block[overlap:])
            return start // 4
    raise ValueError("Unaligned delta table")


def build_table() -> tuple[list[int], list[int], list[int], list[int]]:
    upper, lower = case_maps()
    pages = []
    unique = {}
    for start in range(0, 0x10000, 256):
        chars = range(start, start + 256)
        # The uppercase lookup subtracts its delta, the lowercase one adds it.
        up = tuple((ch - upper.get(ch, ch)) & 0xFFFF for ch in chars)
        down = tuple((lower.get(ch, ch) - ch) & 0xFFFF for ch in chars)
        pages.append(unique.setdefault((up, down), len(unique) * 16))

    # Both directions share the same pool, with lowercase blocks packed first.
    deltas = []
    indices = ([], [])
    for direction in (1, 0):
        for pair in unique:
            for start in range(0, 256, 16):
                block = pair[direction][start:start + 16]
                indices[direction].append(pack_block(deltas, block))
    return pages, indices[0], indices[1], deltas


def render() -> str:
    lines = [
        "// Generated by python tools/gen_case_table.py from 21256.18_D case mappings.",
        "// clang-format off",
        "const NLS844_CASE_TABLE Nls844UnicodeCaseTable = {",
    ]
    for name, values in zip(("Page", "Upper", "Lower", "Delta"), build_table()):
        lines.append("    { // " + name)
        for start in range(0, len(values), 16):
            row = values[start:start + 16]
            lines.append("        " + ", ".join(str(x) for x in row) + ",")
        lines.append("    },")
    return "\n".join(lines + ["};", "// clang-format on", ""])


if __name__ == "__main__":
    OUTPUT.write_text(render(), encoding="utf-8")
