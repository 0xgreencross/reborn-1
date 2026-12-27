#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The firmware's own pixel fonts (open/assets/fonts/*.bdf) as web fonts: every lit pixel stays a square.

  python3 site/make_fonts.py OUT_DIR        needs: pip install fonttools brotli

One pixel is 100 units and the em is the font's full height, so at a font-size that is a whole multiple of the em's
pixels (12 or 16) every pixel of the letter lands on whole screen pixels."""
import json
import subprocess
import sys
from pathlib import Path
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen

SRC = Path(__file__).resolve().parents[1] / "open" / "assets" / "fonts"
PX = 100


def read_bdf(path):
    glyphs, asc, desc, g, bits = {}, 0, 0, None, None
    for line in path.read_text().splitlines():
        w = line.split()
        if not w:
            continue
        if w[0] == "FONT_ASCENT":
            asc = int(w[1])
        elif w[0] == "FONT_DESCENT":
            desc = int(w[1])
        elif w[0] == "STARTCHAR":
            g = {}
        elif w[0] == "ENCODING":
            g["cp"] = int(w[1])
        elif w[0] == "DWIDTH":
            g["adv"] = int(w[1])
        elif w[0] == "BBX":
            g["bbx"] = [int(x) for x in w[1:5]]
        elif w[0] == "BITMAP":
            bits = []
        elif w[0] == "ENDCHAR":
            g["rows"] = bits
            glyphs[g["cp"]] = g
            bits = None
        elif bits is not None:
            bits.append((int(w[0], 16), len(w[0]) * 4))
    return glyphs, asc, desc


def outline(g):
    """rectangles, each as tall as it can be, so no hairline shows inside a stroke"""
    pen = TTGlyphPen(None)
    w, h, x0, y0 = g["bbx"]
    lit = {(x, y0 + h - 1 - r) for r, (v, n) in enumerate(g["rows"]) for x in range(w) if v >> (n - 1 - x) & 1}
    left = set(lit)
    for x, y in sorted(lit):
        if (x, y) not in left:
            continue
        t = y
        while (x, t + 1) in left:
            t += 1
        r = x
        while all((r + 1, k) in left for k in range(y, t + 1)):
            r += 1
        left -= {(a, b) for a in range(x, r + 1) for b in range(y, t + 1)}
        a, b, c, d = (x0 + x) * PX, y * PX, (x0 + r + 1) * PX, (t + 1) * PX
        pen.moveTo((a, b)); pen.lineTo((a, d)); pen.lineTo((c, d)); pen.lineTo((c, b)); pen.closePath()
    return pen.glyph()


def pixel_skins():
    """the letters of the three pixel skins, as read_bdf gives them; small letters stand in for missing capitals, and the other way round"""
    here = Path(__file__).parent
    for f in json.loads(subprocess.run(["node", here / "skin_fonts.mjs"], check=True, capture_output=True).stdout):
        rows = len(next(iter(f["g"].values())))
        desc, glyphs = rows - f["cap"], {32: {"cp": 32, "adv": f["sp"] + f["gap"], "bbx": [0, 0, 0, 0], "rows": []}}
        for ch, g in f["g"].items():
            w = len(g[0])
            if ch != " ":
                glyphs[ord(ch)] = {"cp": ord(ch), "adv": w + f["gap"], "bbx": [w, rows, 0, -desc], "rows": [(int(r.replace("#", "1").replace(".", "0"), 2), w) for r in g]}
        for a in range(65, 91):
            if a in glyphs or a + 32 in glyphs:
                glyphs.setdefault(a, glyphs.get(a + 32))
                glyphs.setdefault(a + 32, glyphs[a])
        for a, b in ((0x2019, 39), (0x2018, 39), (0x201C, 34), (0x201D, 34), (0x2013, 45), (59, 44)):
            glyphs.setdefault(a, glyphs[b])
        yield f["name"], glyphs, f["cap"], desc


def build(bdf, family, out):
    write(*read_bdf(SRC / bdf), family, out)


def write(glyphs, asc, desc, family, out):
    names = {cp: f"uni{cp:04X}" for cp in glyphs}
    order = [".notdef"] + list(names.values())
    fb = FontBuilder((asc + desc) * PX, isTTF=True)
    fb.setupGlyphOrder(order)
    fb.setupCharacterMap({cp: n for cp, n in names.items()})
    shapes = {".notdef": TTGlyphPen(None).glyph()}
    shapes.update({names[cp]: outline(g) for cp, g in glyphs.items()})
    fb.setupGlyf(shapes)
    fb.setupHorizontalMetrics({".notdef": (500, 0), **{names[cp]: (g["adv"] * PX, 0) for cp, g in glyphs.items()}})
    fb.setupHorizontalHeader(ascent=asc * PX, descent=-desc * PX)
    fb.setupNameTable({"familyName": family, "styleName": "Regular"})
    fb.setupOS2(sTypoAscender=asc * PX, sTypoDescender=-desc * PX, usWinAscent=asc * PX, usWinDescent=desc * PX)
    fb.setupPost()
    fb.font.flavor = "woff2"
    fb.save(out)
    print(out, asc + desc, "px em,", len(glyphs), "glyphs")


if __name__ == "__main__":
    dst = Path(sys.argv[1])
    dst.mkdir(parents=True, exist_ok=True)
    build("reborn-tall-xb.bdf", "ReBorn Black", dst / "reborn-black.woff2")
    for name, glyphs, asc, desc in pixel_skins():
        write(glyphs, asc, desc, "ReBorn " + name, dst / (name.lower().replace(" ", "-") + ".woff2"))
