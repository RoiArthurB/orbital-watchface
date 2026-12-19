import struct
import sys
from pathlib import Path

import freetype

HERE = Path(__file__).parent
OUT = HERE.parent / "watchface" / "resources" / "fonts"

ASCII = list(range(32, 127))
FONTS = {
    "small.bin": ("BarlowCondensed-Bold.ttf", 9, ASCII + [0xB7, 0xD7, 0x2026]),
    "title.bin": ("BarlowCondensed-SemiBold.ttf", 12,
                  ASCII + list(range(0xA0, 0x100)) + [0x2013, 0x2014, 0x2018, 0x2019, 0x201C, 0x201D, 0x2026, 0x20AC]),
    "big.bin": ("BarlowCondensed-Bold.ttf", 18, [ord(c) for c in " 0123456789EFHMR"]),
}


def pack(ttf, height, codepoints):
    face = freetype.Face(str(HERE / "fonts" / ttf))
    face.set_pixel_sizes(0, height)
    entries, glyphs = [], bytearray()
    for cp in sorted(set(codepoints)):
        if not face.get_char_index(cp):
            continue
        face.load_char(cp, freetype.FT_LOAD_RENDER | freetype.FT_LOAD_MONOCHROME | freetype.FT_LOAD_TARGET_MONO)
        g = face.glyph
        bm = g.bitmap
        bits = []
        for r in range(bm.rows):
            row = bm.buffer[r * bm.pitch:(r + 1) * bm.pitch]
            for c in range(bm.width):
                bits.append((row[c >> 3] >> (7 - (c & 7))) & 1)
        data = bytearray((len(bits) + 7) // 8)
        for i, b in enumerate(bits):
            data[i >> 3] |= b << (i & 7)
        entries.append((cp, len(glyphs)))
        glyphs += struct.pack("<BBbbB", bm.width, bm.rows, g.bitmap_left, height - g.bitmap_top, g.advance.x >> 6) + data
    head = struct.pack("<BBH", height, 0, len(entries))
    table = b"".join(struct.pack("<HH", cp, off) for cp, off in entries)
    return head + table + bytes(glyphs)


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    for name, spec in FONTS.items():
        blob = pack(*spec)
        (OUT / name).write_bytes(blob)
        print(name, len(blob), file=sys.stderr)


if __name__ == "__main__":
    main()
