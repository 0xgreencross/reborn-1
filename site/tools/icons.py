#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The site's icons from one 16 x 16 drawing, a lit step key with the R of the name:  python3 tools/icons.py   (writes into src/)"""
from pathlib import Path

from PIL import Image

SRC = Path(__file__).resolve().parents[1] / "src"
INK, KEY, SIDE, LAMP, LIT = "#15171a", "#ff9322", "#b9520f", "#e02410", "#ffe9c9"
R = ["########..",
     "##########",
     "###....###",
     "###....###",
     "##########",
     "########..",
     "###.###...",
     "###..###..",
     "###...###.",
     "###....###"]
px = [[KEY] * 16 for _ in range(16)]
px[14] = px[15] = [SIDE] * 16
px[0] = [LIT] * 16
for y, row in enumerate(R):
    for x, c in enumerate(row):
        if c == "#":
            px[y + 3][x + 3] = INK
for x in range(6, 10):
    px[1][x] = LAMP


def picture(size, scale, corner=False):
    im, off = Image.new("RGBA", (size, size), KEY), (size - 16 * scale) // 2
    for y in range(size):
        for x in range(size):
            u, v = (x - off) // scale, (y - off) // scale
            im.putpixel((x, y), tuple(int(px[min(15, max(0, v))][min(15, max(0, u))][i:i + 2], 16) for i in (1, 3, 5)) + (255,))
    if corner:                                       # the key's corners
        k = max(1, scale)
        for y in list(range(k)) + list(range(size - k, size)):
            for x in list(range(k)) + list(range(size - k, size)):
                im.putpixel((x, y), (0, 0, 0, 0))
    return im


runs = []
for y, row in enumerate(px):
    x = 0
    while x < 16:
        n = x
        while n < 16 and row[n] == row[x]:
            n += 1
        a, b = (max(x, 1), min(n, 15)) if y in (0, 15) else (x, n)
        runs.append((row[x], f"M{a} {y}h{b - a}v1H{a}z"))
        x = n
paths = "".join(f'<path fill="{c}" d="{"".join(d for k, d in runs if k == c)}"/>' for c in dict.fromkeys(k for k, _ in runs))
(SRC / "icon.svg").write_text(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" shape-rendering="crispEdges">{paths}</svg>\n')
small = [picture(16 * s, s, True) for s in (1, 2, 3)]
small[2].save(SRC / "favicon.ico", sizes=[(16, 16), (32, 32), (48, 48)], append_images=small[:2])
picture(180, 11).convert("RGB").save(SRC / "apple-touch-icon.png")
picture(192, 12, True).save(SRC / "icon-192.png")
picture(512, 32, True).save(SRC / "icon-512.png")
picture(512, 22).convert("RGB").save(SRC / "icon-maskable-512.png")
