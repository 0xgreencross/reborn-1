#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""WALNUT & WIRE's lettering: one bold grotesque drawn from shapes (GLYPHWOLF, 2026), no font file involved.

Every glyph is a test "is this point inside" over a cell 1 high; it is sampled 6 x 6 per pixel at each cap height in SIZES
and kept as 2-bit coverage, rows packed from the left, 4 pixels a byte. Narrower and bigger letters are made from these
on the FM-1 (app/walnut.c). The 0 is one open ring cut by a slanting gap, so it is no O; the 8 is two rings, the upper one smaller.
usage: walnut_font.py OUT.h
"""
import sys
from math import floor

SIZES = (12, 14, 16, 20, 24)
TK = 0.205


def box(x, y, a, b, c, d):
    return a <= x < c and b <= y < d


def rr(x, y, a, b, c, d, r, lq=1):
    if not box(x, y, a, b, c, d):
        return False
    dx = (a + r - x if lq else 0) if x < a + r else x - c + r if x > c - r else 0
    dy = b + r - y if y < b + r else y - d + r if y > d - r else 0
    return dx * dx + dy * dy <= r * r


def ring(x, y, a, b, c, d, r, lq=1, t=TK):
    return rr(x, y, a, b, c, d, r, lq) and not rr(x, y, a + t, b + t, c - t, d - t, max(0.03, r - t), lq)


def dg(x, y, x0, y0, x1, y1, t=0.24):
    return y0 <= y < y1 and abs(x - x0 - (x1 - x0) * (y - y0) / (y1 - y0)) < t / 2


def six(x, y):
    return ring(x, y, 0, .37, .64, 1, .31) or dg(x, y, .42, 0, .13, .62, .25)


def big_a(x, y):
    o, d = 0.13 + 0.27 * y, abs(x - 0.4)
    return d <= o and (d > o - 0.225 or box(x, y, 0, 0.61, 1, 0.79))


GL = {
    'A': (.8, big_a),
    'B': (.68, lambda x, y: ring(x, y, 0, 0, .63, .57, .27, 0) or ring(x, y, 0, .4, .68, 1, .29, 0)),
    'C': (.7, lambda x, y: ring(x, y, 0, 0, .72, 1, .36) and not box(x, y, .4, .36, 1, .64)),
    'D': (.72, lambda x, y: ring(x, y, 0, 0, .72, 1, .36, 0)),
    'E': (.58, lambda x, y: x < TK or y < .19 or y > .81 or box(x, y, 0, .41, .54, .59)),
    'F': (.56, lambda x, y: x < TK or y < .19 or box(x, y, 0, .43, .52, .62)),
    'G': (.74, lambda x, y: (ring(x, y, 0, 0, .74, 1, .36) and not box(x, y, .4, .34, 1, .6))
          or box(x, y, .4, .48, .74, .66) or box(x, y, .54, .48, .74, .8)),
    'H': (.7, lambda x, y: x < TK or x > .495 or box(x, y, 0, .4, 1, .6)),
    'I': (TK, lambda x, y: True),
    'J': (.56, lambda x, y: box(x, y, .355, 0, .56, .7) or (ring(x, y, 0, 0, .56, 1, .28) and y > .64)),
    'K': (.74, lambda x, y: x < TK or dg(x, y, .6, 0, .2, .6, .27) or (dg(x, y, .26, .3, .61, 1, .26) and x > TK)),
    'L': (.54, lambda x, y: x < TK or y > .81),
    'M': (.9, lambda x, y: x < TK or x > .695 or dg(x, y, .13, 0, .45, .8) or dg(x, y, .77, 0, .45, .8)),
    'N': (.72, lambda x, y: x < TK or x > .515 or dg(x, y, .13, 0, .59, 1, .26)),
    'O': (.8, lambda x, y: ring(x, y, 0, 0, .8, 1, .4)),
    'P': (.66, lambda x, y: x < TK or ring(x, y, 0, 0, .66, .63, .3, 0)),
    'Q': (.8, lambda x, y: ring(x, y, 0, 0, .8, 1, .4) or dg(x, y, .44, .62, .7, 1)),
    'R': (.7, lambda x, y: x < TK or ring(x, y, 0, 0, .67, .6, .29, 0) or dg(x, y, .36, .5, .58, 1)),
    'S': (.66, lambda x, y: (ring(x, y, .02, 0, .64, .59, .29) and not box(x, y, .33, .3, 1, .39)
                             and not (x > .36 and y > .3))
          or (ring(x, y, 0, .4, .66, 1, .29) and not (x < .3 and y < .7))),
    'T': (.64, lambda x, y: y < .19 or box(x, y, .215, 0, .425, 1)),
    'U': (.7, lambda x, y: box(x, y, 0, 0, TK, .65) or box(x, y, .495, 0, .7, .65)
          or (ring(x, y, 0, 0, .7, 1, .35) and y > .6)),
    'V': (.78, lambda x, y: dg(x, y, .12, 0, .39, 1) or dg(x, y, .66, 0, .39, 1)),
    'W': (1.1, lambda x, y: dg(x, y, .12, 0, .32, 1, .23) or dg(x, y, .55, 0, .32, 1, .23)
          or dg(x, y, .55, 0, .78, 1, .23) or dg(x, y, .98, 0, .78, 1, .23)),
    'X': (.76, lambda x, y: dg(x, y, .14, 0, .62, 1, .27) or dg(x, y, .62, 0, .14, 1, .27)),
    'Y': (.76, lambda x, y: dg(x, y, .13, 0, .38, .6, .26) or dg(x, y, .63, 0, .38, .6, .26)
          or box(x, y, .28, .5, .48, 1)),
    'Z': (.64, lambda x, y: y < .19 or y > .81 or dg(x, y, .5, 0, .14, 1, .28)),
    '0': (.64, lambda x, y: ring(x, y, 0, 0, .64, 1, .32) and not dg(x, y, .6, 0, .04, 1, .15)),
    '1': (.5, lambda x, y: box(x, y, .24, 0, .45, 1) or (.06 < y < .36 and x < .3 and abs(y + .62 * x - .28) < .1)),
    '2': (.62, lambda x, y: ((ring(x, y, 0, 0, .62, .62, .3) and (y < .24 or x > .36)) and not (x < .36 and y > .3)
                             and y < .42) or dg(x, y, .49, .4, .15, .86, .27) or y > .81),
    '3': (.62, lambda x, y: box(x, y, .03, 0, .58, .18) or dg(x, y, .45, .1, .27, .5, .25)
          or (ring(x, y, 0, .36, .62, 1, .31) and not (x < .27 and y < .72))),
    '4': (.68, lambda x, y: box(x, y, .37, 0, .57, 1) or box(x, y, 0, .6, .68, .78) or dg(x, y, .42, 0, .11, .7, .23)),
    '5': (.62, lambda x, y: box(x, y, .06, 0, .58, .18) or box(x, y, .06, 0, .25, .54)
          or (ring(x, y, 0, .35, .62, 1, .31) and not (x < .26 and y < .72))),
    '6': (.64, six),
    '7': (.6, lambda x, y: y < .19 or dg(x, y, .47, .1, .22, 1)),
    '8': (.66, lambda x, y: ring(x, y, .07, 0, .59, .53, .26, 1, .18) or ring(x, y, 0, .42, .66, 1, .29)),
    '9': (.64, lambda x, y: six(.64 - x, 1 - y)),
    '-': (.44, lambda x, y: box(x, y, 0, .42, 1, .6)),
    '+': (.56, lambda x, y: box(x, y, 0, .42, 1, .6) or box(x, y, .19, .23, .37, .79)),
    '.': (.22, lambda x, y: y > .78),
    ':': (.22, lambda x, y: y > .78 or box(x, y, 0, .3, 1, .52)),
    '/': (.5, lambda x, y: dg(x, y, .4, 0, .1, 1, .19)),
    '#': (.78, lambda x, y: box(x, y, .16, 0, .31, 1) or box(x, y, .47, 0, .62, 1) or box(x, y, 0, .24, 1, .4)
          or box(x, y, 0, .6, 1, .76)),
    '%': (.92, lambda x, y: ring(x, y, 0, 0, .4, .46, .19, 1, .13) or ring(x, y, .52, .54, .92, 1, .19, 1, .13)
          or dg(x, y, .68, 0, .24, 1, .14)),
    '!': (.22, lambda x, y: y < .66 or y > .78),
    '?': (.6, lambda x, y: (ring(x, y, 0, 0, .6, .6, .3) and not (x < .3 and y > .28)) or box(x, y, .2, .42, .4, .68)
          or box(x, y, .2, .79, .4, 1)),
    '>': (.6, lambda x, y: x < .6 * (1 - abs(y - .5) * 2)),
    '<': (.6, lambda x, y: .6 - x < .6 * (1 - abs(y - .5) * 2)),
    ',': (.24, lambda x, y: box(x, y, 0, .78, .22, 1) and not (x < .09 and y > .9)),
    "'": (.2, lambda x, y: y < .34),
    '(': (.36, lambda x, y: ring(x, y, 0, 0, .72, 1, .36, 1, .19) and x < .34),
    ')': (.36, lambda x, y: ring(x, y, -.36, 0, .36, 1, .36, 1, .19) and x > .02),
    '=': (.56, lambda x, y: box(x, y, 0, .28, 1, .45) or box(x, y, 0, .58, 1, .75)),
    '&': (.8, lambda x, y: ring(x, y, .08, 0, .56, .5, .24, 1, .17) or ring(x, y, 0, .42, .62, 1, .29, 1, .19)
          or dg(x, y, .28, .4, .72, 1, .23)),
}


def rnd(v):
    return floor(v + 0.5)


def main():
    chars = sorted(GL)
    w, off, data = [], [], bytearray()
    for s in SIZES:
        for ch in chars:
            gw, f = GL[ch]
            n = max(2, rnd(gw * s))
            sx = gw / n
            off.append(len(data))
            w.append(n)
            for row in range(s):
                acc = 0
                for col in range(n):
                    k = sum(bool(f((col + (u + .5) / 6) * sx, (row + (v + .5) / 6) / s)) for v in range(6) for u in range(6))
                    acc = acc << 2 | rnd(k / 12)
                    if col & 3 == 3 or col == n - 1:
                        data.append(acc << 2 * (3 - (col & 3)) & 0xFF)
                        acc = 0
    idx = [255] * 64
    for i, ch in enumerate(chars):
        idx[ord(ch) - 32] = i
    with open(sys.argv[1], 'w') as o:
        o.write('/* made by tools/walnut_font.py: do not edit */\n')
        o.write('#define WF_N %du\n#define WF_SIZES %du\n' % (len(chars), len(SIZES)))
        for name, ty, v in (('WF_SIZE', 'uint8_t', SIZES), ('WF_IDX', 'uint8_t', idx), ('WF_W', 'uint8_t', w),
                            ('WF_OFF', 'uint16_t', off), ('WF_DATA', 'uint8_t', data)):
            o.write('static const %s %s[%d] = {\n' % (ty, name, len(v)))
            for i in range(0, len(v), 24):
                o.write('    ' + ','.join(map(str, v[i:i + 24])) + ',\n')
            o.write('};\n')
    print('walnut font: %d glyphs x %d sizes, %d bytes' % (len(chars), len(SIZES), len(data)))


main()
