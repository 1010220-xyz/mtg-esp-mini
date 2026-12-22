#!/usr/bin/env python3
"""Makes the app icon from one drawing: a five-color ring around "40" on a
fan of cards (our own drawing: no Magic logo, card back or mana symbols).
Writes mtg_esp_mini/icon.h (the page's /icon.png: iPhone home screen, browser
tab) and the Android app's icon. Needs Pillow, playwright and Chrome.
Usage: python3 tools/make_icon.py [--preview FILE.png]"""
import io
import math
import os
import re
import sys

from PIL import Image
from playwright.sync_api import sync_playwright

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
RES = os.path.join(ROOT, "android/app/src/main/res")
BG, CARD, EDGE = "#15151F", "#3D3470", "#CFC6F2"
RING = ["#F5ECC9", "#2B7FE0", "#7A6F8C", "#E0452C", "#2A9A4A"]


def pt(deg, r=30):
    a = math.radians(deg)
    return "%.2f,%.2f" % (50 + r * math.cos(a), 57 + r * math.sin(a))


# the drawing, in a 100 x 100 square: (path, fill, line colour, line width, turn around 50,80)
CARDPATH = "M35,7 H65 A4,4 0 0,1 69,11 V59 A4,4 0 0,1 65,63 H35 A4,4 0 0,1 31,59 V11 A4,4 0 0,1 35,7 Z"
SHAPES = [(CARDPATH, CARD, EDGE, 1.8, t) for t in (-50, -25, 50, 25, 0)]
SHAPES.append(("M14,57 A36,36 0 1,1 86,57 A36,36 0 1,1 14,57 Z", BG, None, 0, 0))
SHAPES += [("M%s A30,30 0 0,1 %s" % (pt(-122 + 72 * k), pt(-122 + 72 * k + 63.4)), None, c, 10, 0) for k, c in enumerate(RING)]
SHAPES.append(("M45,65.2 V48.8 L35.6,60.8 H48.4", None, "#FFFFFF", 3.8, 0))
SHAPES.append(("M52.4,57 A5.6,8.2 0 1,1 63.6,57 A5.6,8.2 0 1,1 52.4,57 Z", None, "#FFFFFF", 3.8, 0))


def svg():
    s = '<svg xmlns="http://www.w3.org/2000/svg" width="180" height="180" viewBox="0 0 100 100"><rect width="100" height="100" fill="%s"/>' % BG
    for d, fill, line, w, turn in SHAPES:
        s += '<path d="%s" fill="%s"%s%s/>' % (d, fill or "none", ' stroke="%s" stroke-width="%s" stroke-linejoin="round" stroke-linecap="%s"' % (line, w, "round" if w < 5 else "butt") if line else "",
                                               ' transform="rotate(%d 50 80)"' % turn if turn else "")
    return s + "</svg>"


def android():
    """The front layer: 108 x 108, of which phones show about the middle 72."""
    x = ['<?xml version="1.0" encoding="utf-8"?>', "<!-- Made by tools/make_icon.py. Don't edit by hand. -->",
         '<vector xmlns:android="http://schemas.android.com/apk/res/android" android:width="108dp" android:height="108dp" android:viewportWidth="108" android:viewportHeight="108">',
         '    <group android:translateX="18" android:translateY="18" android:scaleX="0.72" android:scaleY="0.72">']
    for d, fill, line, w, turn in SHAPES:
        p = '<path android:pathData="%s"' % d
        if fill:
            p += ' android:fillColor="%s"' % fill
        if line:
            p += ' android:strokeColor="%s" android:strokeWidth="%s" android:strokeLineJoin="round" android:strokeLineCap="%s"' % (line, w, "round" if w < 5 else "butt")
        p += " />"
        x.append('        <group android:rotation="%d" android:pivotX="50" android:pivotY="80">%s</group>' % (turn, p) if turn else "        " + p)
    return "\n".join(x + ["    </group>", "</vector>", ""])


def save(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    open(path, "w").write(text)


with sync_playwright() as pw:
    chrome = "/usr/bin/google-chrome"
    b = pw.chromium.launch(executable_path=chrome if os.path.exists(chrome) else None)
    pg = b.new_page(viewport={"width": 180, "height": 180})
    pg.set_content("<style>body{margin:0}svg{display:block}</style>" + svg())
    im = Image.open(io.BytesIO(pg.screenshot())).convert("RGB")
    b.close()
buf = io.BytesIO()
im.quantize(48, dither=Image.Dither.NONE).save(buf, "PNG", optimize=True)
png = buf.getvalue()
if "--preview" in sys.argv:
    open(sys.argv[sys.argv.index("--preview") + 1], "wb").write(png)

rows = [",".join(str(c) for c in png[k:k + 24]) for k in range(0, len(png), 24)]
save(os.path.join(ROOT, "mtg_esp_mini/icon.h"),
     "/* The icon at /icon.png (180 x 180 PNG): iPhone home screen, browser tab.\n   Made by tools/make_icon.py. Don't edit by hand. */\n"
     "#ifndef MINI_ICON_H\n#define MINI_ICON_H\n\nstatic const unsigned char ICON_PNG[%d] = {\n%s\n};\n\n#endif\n" % (len(png), ",\n".join(rows)))
save(os.path.join(RES, "drawable/ic_app_front.xml"), android())
save(os.path.join(RES, "mipmap-anydpi-v26/ic_app.xml"),
     '<?xml version="1.0" encoding="utf-8"?>\n<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">\n'
     '    <background android:drawable="@color/icon_back" />\n    <foreground android:drawable="@drawable/ic_app_front" />\n</adaptive-icon>\n')
save(os.path.join(RES, "values/colors.xml"), '<?xml version="1.0" encoding="utf-8"?>\n<resources>\n    <color name="icon_back">%s</color>\n</resources>\n' % BG)
print("icon.png: %d bytes" % len(png))
