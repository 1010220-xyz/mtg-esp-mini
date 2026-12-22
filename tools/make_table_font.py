#!/usr/bin/env python3
"""Makes table7/font_data.h: the letters and numbers the 7" table display
draws, as small 4-bit pictures (smooth edges). Needs Pillow and the DejaVu
Sans Bold font. Usage: python3 tools/make_table_font.py"""
import os
from PIL import Image, ImageDraw, ImageFont

TTF = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "table7", "font_data.h")
TEXT = [c for c in range(0x20, 0x7F)] + [c for c in range(0xA1, 0x180) if c != 0xAD] + \
       [0x2013, 0x2014, 0x2018, 0x2019, 0x201C, 0x201D, 0x2026, 0x25B6, 0x265B]
NUM = [ord(c) for c in "0123456789"] + [0x2212]
SETS = [("text16", 16, TEXT), ("text22", 22, TEXT), ("text30", 30, TEXT),
        ("num48", 48, NUM), ("num66", 66, NUM), ("num90", 90, NUM), ("num124", 124, NUM), ("num168", 168, NUM)]

out = ["/* Made by tools/make_table_font.py from DejaVu Sans Bold (free licence,",
       "   https://dejavu-fonts.github.io/License.html). Don't edit by hand. */",
       "#ifndef TABLE7_FONT_DATA_H", "#define TABLE7_FONT_DATA_H", ""]
total = 0
for name, size, chars in SETS:
    f = ImageFont.truetype(TTF, size)
    asc, desc = f.getmetrics()
    if name.startswith("num"):               # numbers: no empty space above or below
        tops = [f.getbbox(chr(c)) for c in chars if c != 0x2212]
        trim, height = min(b[1] for b in tops), max(b[3] for b in tops) - min(b[1] for b in tops)
    else:
        trim, height = 0, asc + desc
    data, glyphs = [], []
    for c in sorted(chars):
        ch = chr(c)
        x0, y0, x1, y1 = f.getbbox(ch)
        w, h = max(0, x1 - x0), max(0, y1 - y0)
        off = len(data)
        if w and h:
            im = Image.new("L", (w, h), 0)
            ImageDraw.Draw(im).text((-x0, -y0), ch, font=f, fill=255)
            px = [(v * 15 + 127) // 255 for v in im.tobytes()]
            for r in range(h):               # each row starts on a new byte
                row = px[r * w:(r + 1) * w] + [0]
                data += [row[i] << 4 | row[i + 1] for i in range(0, w, 2)]
        glyphs.append("{%d,%d,%d,%d,%d,%d,%d}" % (off, c, w, h, x0, max(0, y0 - trim), round(f.getlength(ch))))
    total += len(data)
    out.append("static const uint8_t %s_px[] = {" % name)
    out += [",".join(map(str, data[i:i + 32])) + "," for i in range(0, len(data), 32)]
    out.append("};")
    out.append("static const glyph_t %s_g[] = {%s};" % (name, ",".join(glyphs)))
    out.append("static const font_t %s = {%s_px, %s_g, %d, %d};\n" % (name, name, name, len(glyphs), height))
out.append("#endif")
open(OUT, "w").write("\n".join(out) + "\n")
print("font_data.h: %d KB of pictures" % (total // 1024))
