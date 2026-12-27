#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The four interface proposals of 2026-12-23 as 240 x 240 screens, drawn with the firmware's own bitmap fonts.
   python3 screens.py OUTDIR"""
import math, os, sys
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
FD = os.path.join(HERE, "..", "..", "assets", "fonts")


def bdf(name):
    g, cur, rows, on = {}, None, [], False
    for ln in open(os.path.join(FD, name)):
        w = ln.split()
        if not w: continue
        if w[0] == "ENCODING": cur = int(w[1])
        elif w[0] == "DWIDTH": adv = int(w[1])
        elif w[0] == "BBX": bw, bh = int(w[1]), int(w[2])
        elif w[0] == "BITMAP": on, rows = True, []
        elif w[0] == "ENDCHAR":
            on = False
            g[cur] = (adv, bw, bh, [(int(r, 16), len(r) * 4) for r in rows])
        elif on: rows.append(w[0])
    return g


S = bdf("reborn-rack-s.bdf")       # 5 x 10
SB = bdf("reborn-rack-sb.bdf")     # 6 x 10
M = bdf("reborn-tall-m.bdf")       # 5 x 12
MB = bdf("reborn-tall-mb.bdf")     # 6 x 12
XB = bdf("reborn-tall-xb.bdf")     # 10 x 20

PC = {"909": "#ff9628", "808": "#ff4840", "303A": "#82f05a", "303B": "#46cdff", "BRK": "#d678ff"}
PARTS = list(PC)
INK, WHT, GRY, DIM = "#0b0c0e", "#f4f4f0", "#9a9ca3", "#55585f"


def rgb(c): return tuple(int(c[i:i + 2], 16) for i in (1, 3, 5))
def mix(a, b, t):
    a, b = rgb(a), rgb(b)
    return "#%02x%02x%02x" % tuple(round(x + (y - x) * t) for x, y in zip(a, b))


class Cv:
    def __init__(s, bg=INK):
        s.im = Image.new("RGB", (240, 240), bg); s.d = ImageDraw.Draw(s.im)

    def rect(s, x, y, w, h, c):
        if w > 0 and h > 0: s.d.rectangle((x, y, x + w - 1, y + h - 1), fill=c)
    def frame(s, x, y, w, h, c): s.d.rectangle((x, y, x + w - 1, y + h - 1), outline=c)
    def grad(s, x, y, w, h, a, b):
        for i in range(h): s.rect(x, y + i, w, 1, mix(a, b, i / max(1, h - 1)))
    def tw(s, t, f, k=1): return sum(f[ord(c)][0] for c in t) * k - k
    def text(s, t, x, y, f, c, al="l", k=1):
        w = s.tw(t, f, k)
        x = int(x - (w / 2 if al == "c" else w if al == "r" else 0))
        for ch in t:
            adv, bw, bh, rows = f[ord(ch)]
            for j, (v, n) in enumerate(rows):
                for i in range(bw):
                    if v >> (n - 1 - i) & 1: s.rect(x + i * k, y + j * k, k, k, c)
            x += adv * k
    def vtext(s, t, x, y1, f, c):
        """reads upwards; x = left edge, y1 = the bottom"""
        for ch in t:
            adv, bw, bh, rows = f[ord(ch)]
            for j, (v, n) in enumerate(rows):
                for i in range(bw):
                    if v >> (n - 1 - i) & 1: s.d.point((x + j, y1 - i), fill=c)
            y1 -= adv
    def aa(s, fn, c, box):
        """antialiased shape: fn(draw, k) paints white on a mask k times as big"""
        k = 4; x, y, w, h = [int(v) for v in box]
        m = Image.new("L", (w * k, h * k)); fn(ImageDraw.Draw(m), k, x, y)
        s.im.paste(Image.new("RGB", (w, h), c), (x, y), m.resize((w, h), Image.BOX))
    def disc(s, x, y, r, c):
        R = int(r + 2)
        s.aa(lambda d, k, X, Y: d.ellipse(((x - r - X) * k, (y - r - Y) * k, (x + r - X) * k, (y + r - Y) * k), fill=255), c, (x - R, y - R, 2 * R + 1, 2 * R + 1))
    def arc(s, x, y, r, a0, a1, c, w=2):
        R = int(r + 3)
        s.aa(lambda d, k, X, Y: d.arc(((x - r - X) * k, (y - r - Y) * k, (x + r - X) * k, (y + r - Y) * k), a0, a1, fill=255, width=int(w * k)), c, (x - R, y - R, 2 * R + 1, 2 * R + 1))
    def line(s, pts, c, w=2):
        s.aa(lambda d, k, X, Y: d.line([((a + .5) * k, (b + .5) * k) for a, b in pts], fill=255, width=int(w * k), joint="curve"), c, (0, 0, 240, 240))
    def poly(s, pts, c):
        s.aa(lambda d, k, X, Y: d.polygon([(a * k, b * k) for a, b in pts], fill=255), c, (0, 0, 240, 240))
    def knob(s, x, y, r, v, col, cap="#17181b", hi="#4a4d53", ptr=WHT, lab=None):
        s.arc(x, y, r + 5, 135, 405, mix(col, INK, .72), 3)
        if v > 0: s.arc(x, y, r + 5, 135, 135 + 270 * v, col, 3)
        s.disc(x, y + 1, r, "#000000"); s.disc(x, y, r, cap)
        s.disc(x - r * .12, y - r * .15, r * .78, mix(cap, hi, .45))
        a = math.radians(135 + 270 * v)
        s.line([(x + math.cos(a) * r * .3, y + math.sin(a) * r * .3), (x + math.cos(a) * (r - 2), y + math.sin(a) * (r - 2))], ptr, 3)
    def play(s, x, y, c="#5be36a"): s.poly([(x, y), (x + 9, y + 5), (x, y + 10)], c)
    def save(s, n): s.im.save(os.path.join(OUT, n + ".png"))


# the groove every screen shows
HITS = {"BD": [0, 4, 8, 12], "SD": [], "LT": [], "MT": [], "HT": [], "RS": [], "CP": [4, 12], "CH": [2, 6, 10, 14, 15], "OH": [7], "CR": [], "RD": []}
D9 = list(HITS)
LINE = {0: 4, 2: 7, 5: 10, 7: 7, 10: 2, 13: 5, 14: 5, 15: 0}      # 303A
LANE = {"909": sorted({s for v in HITS.values() for s in v}), "808": [3, 6, 10, 13], "303A": sorted(LINE), "303B": [0, 3, 8, 11], "BRK": list(range(16))}
PH = 6


def header(c, part, page, col=None):
    c.grad(0, 0, 240, 20, "#1a1b1e", "#0c0d0f")
    col = col or PC.get(part, "#f2d16b")
    w = c.tw(part, MB) + 10
    c.rect(3, 3, w, 14, col); c.text(part, 8, 4, MB, INK)
    c.text(page, w + 10, 4, M, "#c9cace")
    c.rect(134, 2, 76, 16, "#160605"); c.text("P01", 138, 4, MB, "#ff3b22"); c.text("128", 170, 4, MB, "#ff3b22"); c.text("BPM", 192, 5, S, "#8a3a2e")
    c.play(216, 5)


def keybed(c, y, h, white=None, black=None, wf=None, bf=None, wt=None, bt=None):
    """the FM-1's 27 keys as they lie; white/black = label lists, wf/bf = their colours, wt/bt = the ink"""
    AFT = [0, 1, 2, 4, 5, 7, 8, 9, 11, 12, 14]
    kw, bh = 15, h * 55 // 100
    c.rect(0, y - 2, 240, h + 3, "#050506")
    for i in range(16):
        f = (wf or {}).get(i, "#2a2c31"); c.rect(i * kw, y + bh + 2, kw - 1, h - bh - 2, f)
        if white and i < len(white) and white[i] and len(white[i]) == 1: c.text(white[i], i * kw + 5, y + bh + 8, MB, (wt or {}).get(i, WHT))
        elif white and i < len(white) and white[i]: c.vtext(white[i], i * kw + 2, y + h - 5, S, (wt or {}).get(i, WHT))
    for i, a in enumerate(AFT):
        f = (bf or {}).get(i, "#1a1b1f"); x = a * kw + 8
        c.rect(x, y, kw - 1, bh, f)
        if black and i < len(black) and black[i]: c.vtext(black[i], x + 2, y + bh - 4, S, (bt or {}).get(i, WHT))


# ================================================================= 1  SIGNPOSTS: today's rack, bigger, with named tabs
def p1_tabs(c, names, on, col, y=20):
    n = len(names); w = 240 / n
    c.rect(0, y, 240, 18, "#060708")
    for i, t in enumerate(names):
        x0, x1 = round(i * w), round((i + 1) * w)
        c.rect(x0 + 1, y + 1, x1 - x0 - 2, 17, col if i == on else "#24262b")
        c.text(t, (x0 + x1) / 2, y + 4, S, INK if i == on else "#c0c2c8", "c")


def p1_four(c, y, h, items, col, top="#c3c6cc", bot="#9a9ea6", ink="#15161a"):
    c.grad(0, y, 240, h, top, bot); c.rect(0, y, 240, 1, "#ffffff"); c.rect(0, y + h - 1, 240, 1, "#4b4e54")
    for i, (n, v, t) in enumerate(items):
        x = 30 + 60 * i
        c.text(n, x, y + 6, MB, ink, "c")
        c.knob(x, y + 45, 17, v, col)
        c.rect(x - 24, y + 69, 48, 15, "#101114"); c.text(t, x, y + 71, MB, col, "c")


def p1_foot(c, a, b=""):
    c.rect(0, 224, 240, 16, "#0c0d0f"); c.text(a, 5, 227, S, "#c0c2c8"); c.text(b, 235, 227, S, GRY, "r")


def grid_steps(c, y, h, on, col, ph=PH, bg="#2b2d32", acc=()):
    for i in range(16):
        x = 2 + i * 15
        f = col if i in on else ("#3a3d43" if i // 4 % 2 == 0 else bg)
        if i == ph: f = WHT if i in on else "#777a82"
        c.rect(x, y, 12, h, f)
        if i in acc: c.rect(x, y - 4, 12, 2, "#ff3b22")


def roll(c, y, h, col, bg="#0d120d"):
    c.rect(0, y, 240, h, bg)
    c.rect(2 + PH * 15, y, 13, h, mix(bg, col, .22))
    for s, n in LINE.items(): c.rect(3 + s * 15, y + h - 6 - round(n * (h - 12) / 11), 12, 4, WHT if s == PH else col)


def p1():
    c = Cv(); header(c, "303A", "SOUND"); p1_tabs(c, ["FILTER", "VOICE", "LEVEL + SENDS"], 0, PC["303A"])
    p1_four(c, 38, 90, [("CUTOFF", .42, "54"), ("RESO", .75, "95"), ("ENV MOD", .62, "79"), ("DECAY", .4, "920MS")], PC["303A"])
    roll(c, 132, 62, PC["303A"]); grid_steps(c, 199, 20, LANE["303A"], PC["303A"]); p1_foot(c, "WHITE KEYS: STEPS", "HOLD EDIT: ALL TABS"); c.save("p1_303")

    for z, dl in (("0", 0), ("", .45)):
        c = Cv(); header(c, "303A", "SOUND"); p1_tabs(c, ["FILTER", "VOICE", "LEVEL + SENDS"], 2, PC["303A"])
        p1_four(c, 38, 90, [("LEVEL", .7, "-2.6DB"), ("PAN", .5, "C"), ("REVERB", 0, "0%"), ("DELAY", dl, "%d%%" % (dl * 100))], PC["303A"])
        roll(c, 132, 62, PC["303A"]); grid_steps(c, 199, 20, LANE["303A"], PC["303A"]); p1_foot(c, "WHITE KEYS: STEPS", "HOLD EDIT: ALL TABS"); c.save("p1_send" + z)

    for z, cp in (("0", 0), ("", .55)):
        c = Cv(); header(c, "808", "MIX"); p1_tabs(c, ["LEVEL", "EQ", "COMP", "SENDS", "INS", "KIT", "MAIN"], 2, PC["808"])
        p1_four(c, 38, 90, [("COMP", cp, "%d%%" % round(cp * 100)), ("DRIVE", .2, "20%"), ("LF", 0, "SHELF"), ("HF", 1, "BELL")], PC["808"], "#3c4044", "#24272b", WHT)
        # the five channels stay in sight
        for i, p in enumerate(PARTS):
            x = i * 48; on = p == "808"
            c.rect(x, 130, 47, 92, "#3a3d43" if on else "#1c1e22")
            if on: c.frame(x, 130, 47, 92, PC[p])
            lv = [.7, .55, .62, .5, .8][i]
            c.rect(x + 14, 138, 3, 62, "#000000"); c.rect(x + 8, 138 + int(62 * (1 - lv)), 15, 7, "#d9dbe0"); c.rect(x + 8, 141 + int(62 * (1 - lv)), 15, 1, "#000000")
            for k in range(15): c.rect(x + 30, 196 - k * 4, 7, 3, ("#ff3b22" if k > 12 else "#ffc830" if k > 9 else "#46e05a") if k < lv * 14 else "#0d0e10")
            c.rect(x + 2, 205, 43, 14, PC[p]); c.text(p, x + 24, 206, MB, INK, "c")
        p1_foot(c, "BLACK KEYS: CHANNEL", "HOLD LFO: ALL TABS"); c.save("p1_comp" + z)

    for z, part in (("a", "303A"), ("", "808")):
        c = Cv(); header(c, part, "MIX")
        c.rect(0, 20, 240, 220, "#121317"); c.text("LFO IS HELD: PRESS A KEY", 8, 25, MB, PC[part])
        for i, (a, b) in enumerate([("LEVEL", "LEVEL PAN MUTE"), ("EQ", "LF MF HF LOW CUT"), ("COMP", "COMP DRIVE"), ("SENDS", "REVERB DELAY C D"), ("INS", "INSERTS 1 AND 2"), ("KIT", "EVERY DRUM'S LEVEL"), ("MAIN", "MASTER, BUS COMP")]):
            y = 42 + i * 17
            c.rect(8, y, 15, 14, WHT); c.text(str(i + 1), 15, y + 1, MB, INK, "c")
            c.text(a, 30, y + 1, MB, WHT); c.text(b, 78, y + 2, S, GRY)
        keybed(c, 168, 54, ["1", "2", "3", "4", "5", "6", "7"], PARTS, {i: WHT for i in range(7)}, {i: PC[p] if p == part else mix(PC[p], INK, .6) for i, p in enumerate(PARTS)}, {i: INK for i in range(7)}, {i: INK if p == part else WHT for i, p in enumerate(PARTS)})
        p1_foot(c, "LET GO: BACK TO WHERE YOU WERE"); c.save("p1_hold" + z)

    c = Cv(); header(c, "909", "SOUND"); p1_tabs(c, ["CLAP", "LEVEL + SENDS", "KIT"], 0, PC["909"])
    p1_four(c, 38, 90, [("LEVEL", .78, "99"), ("TUNE", .5, "64"), ("TAIL", .4, "51"), ("DECAY", .85, "108")], PC["909"], "#d8d6cf", "#aeaca4")
    c.rect(0, 128, 240, 96, "#101114")
    for r, d in enumerate(D9):
        y = 131 + r * 7
        on = d == "CP"
        if on: c.rect(0, y - 1, 240, 8, "#4a2f10")
        for i in range(16): c.rect(3 + i * 15, y, 12, 5, (WHT if i == PH else PC["909"] if on else "#a8661f") if i in HITS[d] else ("#33363c" if i // 4 % 2 == 0 else "#25272b"))
    c.rect(2 + PH * 15, 130, 1, 78, "#8a8c92")
    c.text("CLAP", 5, 210, MB, PC["909"]); c.text("HITS ON 5, 13", 34, 211, S, GRY)
    p1_foot(c, "BLACK: DRUM  WHITE: STEPS", "ENV: ACCENT"); c.save("p1_909")


# ================================================================= 2  SIGNAL PATH: one thing at a time, drawn big
def p2_head(c, part, names, on):
    col = PC[part]
    c.rect(0, 0, 240, 24, INK)
    c.text(part, 4, 3, XB, col); c.text("P01", 148, 6, MB, GRY); c.text("128", 176, 6, MB, WHT); c.play(222, 7)
    n = len(names); w = 240 / n
    c.rect(0, 36, 240, 2, mix(col, INK, .6))
    for i, t in enumerate(names):
        x0, x1 = round(i * w), round((i + 1) * w)
        if i == on: c.rect(x0, 26, x1 - x0, 14, col)
        else: c.rect((x0 + x1) // 2 - c.tw(t, S) // 2 - 3, 30, c.tw(t, S) + 6, 12, INK)
        c.text(t, (x0 + x1) / 2, 28 if i == on else 28, S, INK if i == on else GRY, "c")


def p2_vals(c, items, col, hot=None):
    for i, (n, v, t) in enumerate(items):
        x = i * 60
        c.rect(x + 1, 178, 58, 62, col if i == hot else "#1b1d21")
        ik, sk = (INK, INK) if i == hot else (WHT, GRY)
        c.text(n, x + 30, 182, MB, sk, "c")
        f = XB if c.tw(t, XB) <= 56 else MB
        c.text(t, x + 30, 197 if f is XB else 202, f, ik, "c")
        c.rect(x + 6, 226, 48, 6, mix(col, INK, .25) if i == hot else "#000000")
        c.rect(x + 6, 226, max(2, round(48 * v)), 6, INK if i == hot else col)


PATH3 = ["VOICE", "FILTER", "EQ", "COMP", "INSERT", "SEND"]


def p2():
    A = PC["303A"]
    c = Cv(); p2_head(c, "303A", PATH3, 1)
    # filter: the response, its fill, and the envelope's reach
    def resp(x, fc, q):
        r = 10 ** ((x - fc) / 60.0)
        return 20 * math.log10(1 / math.sqrt((1 - r * r) ** 2 + (r / q) ** 2))
    def curve(fc): return [(x, min(172, max(46, 112 - resp(x, fc, 4.2) * 3.4))) for x in range(0, 240)]
    c.poly(curve(172) + [(240, 174), (0, 174)], mix(A, INK, .86)); c.line(curve(172), mix(A, INK, .6), 1)
    cu = curve(112); c.poly(cu + [(239, 174), (0, 174)], mix(A, INK, .62)); c.line(cu, A, 3)
    c.rect(112, 50, 1, 124, WHT); c.text("ENV OPENS IT", 152, 48, S, mix(A, WHT, .3)); c.line([(120, 60), (168, 60)], A, 2); c.poly([(168, 56), (174, 60.5), (168, 65)], A)
    p2_vals(c, [("CUTOFF", .42, "54"), ("RESO", .75, "95"), ("ENV", .62, "79"), ("DECAY", .4, "920")], A, 0); c.save("p2_303")

    for z, dl in (("0", 0), ("", .45)):
        c = Cv(); p2_head(c, "303A", PATH3, 5)
        base = 160
        c.rect(0, base, 240, 1, DIM)
        c.poly([(10, base), (16, 100)] + [(x, base - 60 * math.exp(-(x - 16) / 60)) for x in range(17, 236, 4)] + [(236, base)], "#1d2c4a")
        c.text("REVERB 20%", 235, 48, S, "#7fa8ff", "r")
        c.rect(6, 56, 14, base - 56, WHT); c.text("303A", 26, 48, S, WHT)
        for k in range(1, 6):
            h = round(96 * dl * 1.5 * .72 ** (k - 1)); x = 6 + k * 38
            c.rect(x, base - h, 14, h, mix(A, INK, k * .1))
        c.text("DELAY %d%%" % round(dl * 100), 235, 60, S, A, "r"); c.text("1/8. TAPE", 235, 72, S, GRY, "r"); c.text("FX AGAIN: THE REVERB, THE DELAY", 4, 164, S, GRY)
        p2_vals(c, [("REVERB", .2, "20"), ("DELAY", dl, "%d" % round(dl * 100)), ("FX C", 0, "OFF"), ("FX D", 0, "OFF")], A, 1); c.save("p2_send" + z)

    R = PC["808"]
    c = Cv(); p2_head(c, "808", ["DRUM", "EQ", "COMP", "INSERT", "SEND"], 1)
    for k in range(5): c.rect(0, 60 + k * 25, 240, 1, "#4a4d54" if k == 2 else "#22252a")
    eq = [(x, 110 - 26 / (1 + (x / 60) ** 4) - 16 * math.exp(-((x - 190) / 34) ** 2) + 14 * math.exp(-((x - 118) / 26) ** 2)) for x in range(240)]
    c.poly(eq + [(239, 174), (0, 174)], mix(R, INK, .72)); c.line(eq, R, 3)
    for x, t in ((24, "LOW"), (118, "MID"), (190, "HIGH")): c.disc(x, eq[x][1], 5, WHT); c.text(t, x, 154, S, GRY, "c")
    p2_vals(c, [("LOW", .8, "+8"), ("MID", .3, "-4"), ("HIGH", .7, "+5"), ("CUT", 0, "OFF")], R, 0); c.save("p2_eq")
    c = Cv(); p2_head(c, "808", ["DRUM", "EQ", "COMP", "INSERT", "SEND"], 0)
    c.text("COWBELL", 6, 44, XB, WHT); c.text("BLACK KEY 8 OF 11", 154, 49, S, GRY)
    pts = [(x, 106 - 36 * math.exp(-(x - 10) / 50) * (.7 + .3 * math.sin(x * 1.7))) for x in range(10, 236)]
    c.poly([(10, 106)] + pts + [(236, 106)] + [(x, 212 - y) for x, y in reversed(pts)], R)
    grid_steps(c, 148, 24, [3, 10], R); p2_vals(c, [("LEVEL", .6, "76"), ("TUNE", .5, "64"), ("DECAY", .7, "89"), ("DRIVE", 0, "0")], R); c.save("p2_808")
    for z, cp in (("0", 0), ("", .55)):
        c = Cv(); p2_head(c, "808", ["DRUM", "EQ", "COMP", "INSERT", "SEND"], 2)
        # transfer curve left, gain reduction right
        c.rect(8, 48, 122, 122, "#17191d")
        for k in range(1, 4): c.rect(8, 48 + k * 30, 122, 1, "#2a2d33"); c.rect(8 + k * 30, 48, 1, 122, "#2a2d33")
        c.line([(8, 169), (129, 48)], DIM, 1); kx, ky = (68, 88) if cp else (128, 48); c.poly([(8, 169), (kx, 109 if cp else 49), (129, ky), (129, 169)], mix(R, INK, .72)); c.line([(8, 169), (kx, 109 if cp else 49), (129, ky)], R, 3)
        c.disc(98, 98.5 if cp else 79, 5, WHT)
        c.text("SQUEEZING", 142, 50, S, GRY); c.text("-6" if cp else "0", 142, 62, XB, R, "l", 2 if cp else 1); c.text("DB", 186 if cp else 156, 82 if cp else 67, MB, R)
        for k in range(12): c.rect(142 + k * 8, 112, 6, 24, R if cp and k < 6 else "#26282d")
        c.text("0", 142, 140, S, GRY); c.text("6", 188, 140, S, GRY); c.text("12", 236, 140, S, GRY, "r")
        p2_vals(c, [("COMP", cp, "%d" % round(cp * 100)), ("DRIVE", .2, "20"), ("LF", 0, "SHELF"), ("HF", 1, "BELL")], R, 0); c.save("p2_comp" + z)

    O = PC["909"]
    c = Cv(); p2_head(c, "909", ["DRUM", "EQ", "COMP", "INSERT", "SEND"], 0)
    c.text("CLAP", 6, 44, XB, WHT, "l", 1); c.text("BLACK KEY 7 OF 11", 154, 49, S, GRY)
    pts = [(10, 106)]
    for x in range(10, 236):
        t = x - 10; e = max([math.exp(-(t - b) / 5) for b in (0, 12, 24) if t >= b] + [0]) if t < 34 else .9 * math.exp(-(t - 34) / 42)
        pts.append((x, 106 - 36 * e * (.72 + .28 * math.sin(t * 2.1))))
    c.poly(pts + [(236, 106)] + [(x, 212 - y) for x, y in reversed(pts)], O)
    grid_steps(c, 148, 24, HITS["CP"], O, acc=(4,))
    p2_vals(c, [("LEVEL", .78, "99"), ("TUNE", .5, "64"), ("TAIL", .4, "51"), ("DECAY", .85, "108")], O, 2); c.save("p2_909")

    c = Cv()
    c.text("ALL PARTS", 4, 3, XB, WHT); c.text("128", 176, 6, MB, WHT); c.play(222, 7)
    for i, t in enumerate(["SOUND", "EQ", "COMP", "INS", "SEND", "LEVEL"]): c.text(t, 52 + i * 34, 28, S, GRY, "c")
    for r, p in enumerate(PARTS):
        y = 42 + r * 34; col = PC[p]; on = p == "303A"
        c.rect(0, y, 240, 32, mix(col, INK, .72) if on else "#17191d")
        c.text(p, 3, y + 10, MB, col)
        c.rect(34, y + 16, 200, 1, mix(col, INK, .4))
        def glyph(i, live): c.rect(52 + i * 34 - 11, y + 5, 23, 22, col if live else "#24262b"); return INK if live else DIM
        k = glyph(0, True); c.line([(44, y + 20), (50, y + 11), (54, y + 20), (60, y + 11)], k, 2)
        k = glyph(1, p in ("808", "BRK")); c.line([(78, y + 20), (84, y + 12), (90, y + 18), (95, y + 14)], k, 2)
        k = glyph(2, p == "808"); c.line([(112, y + 21), (119, y + 14), (129, y + 12)], k, 2)
        k = glyph(3, p.startswith("303")); c.rect(148, y + 11, 13, 3, k); c.rect(148, y + 18, 13, 3, k)
        k = glyph(4, p in ("303A", "BRK"));
        for q in range(4): c.rect(180 + q * 5, y + 11 + q * 3, 3, 12 - q * 3, k)
        lv = [.7, .55, .62, .5, .8][r]; c.rect(212, y + 6, 20, 20, "#000000"); c.rect(212, y + 6 + round(20 * (1 - lv)), 20, round(20 * lv), col)
    c.text("LIT = SOMETHING IS SWITCHED ON THERE", 4, 215, S, GRY); c.text("ALGORITHM: PART   SELECT: ALONG THE PATH", 4, 227, S, GRY); c.save("p2_all")


# ================================================================= 3  HOLD AND PLAY: the groove stays; a held button turns the keys into its controls
def p3_head(c, t, col=WHT, right="LET GO: BACK"):
    c.rect(0, 0, 240, 18, col); c.text(t, 5, 3, MB, INK); c.text(right, 235, 4, S, INK, "r")


def p3_vals(c, y, items, col, hot=None):
    for i, (n, v, t) in enumerate(items):
        x = i * 60; c.rect(x + 1, y, 58, 60, "#1d1f24"); c.rect(x + 1, y + 60 - round(60 * v), 58, round(60 * v), mix(col, INK, .35 if i == hot else .68))
        c.text(n, x + 30, y + 5, MB, WHT, "c"); f = XB if c.tw(t, XB) <= 56 else MB
        c.text(t, x + 30, y + (27 if f is XB else 32), f, WHT, "c")


def p3():
    c = Cv("#08090b")
    c.text("P01", 5, 4, MB, "#ff3b22"); c.text("128 BPM", 32, 4, MB, "#ff3b22"); c.text("909 CLAP", 180, 4, MB, PC["909"], "r"); c.play(222, 5)
    y = 21
    for d in D9:
        on = d == "CP"
        for i in range(16): c.rect(27 + i * 13 + i // 4, y, 11, 8, (WHT if i == PH else PC["909"]) if i in HITS[d] and on else mix(PC["909"], INK, .45) if i in HITS[d] else "#5a5d64" if i == PH else "#34373d" if on else "#1c1e22")
        c.text(d, 5, y - 1, S, PC["909"] if on else GRY); y += 10
    y = 136
    for p in PARTS[1:]:
        c.rect(0, y, 3, 16, PC[p]); c.text(p, 5, y + 3, S, PC[p])
        for i in range(16): c.rect(27 + i * 13 + i // 4, y + 1, 11, 14, (WHT if i == PH else PC[p]) if i in LANE[p] else "#5a5d64" if i == PH else "#1c1e22")
        y += 18
    c.rect(0, 210, 240, 30, "#17191d")
    for i, (n, t) in enumerate([("LEVEL", "99"), ("TUNE", "64"), ("TAIL", "51"), ("DECAY", "108")]):
        c.text(n, 30 + i * 60, 212, S, GRY, "c"); c.text(t, 30 + i * 60, 224, MB, PC["909"], "c")
    c.save("p3_home")

    W6 = ["LEVEL", "EQ", "COMP", "ROUTE", "INS 1", "INS 2", "KIT"]
    MAIN = ["MASTR", "BUSCP", "REV", "DELAY", "FX C", "FX D"]
    def mixlayer(part, sel, title, items, hot, name):
        col = PC[part]; c = Cv("#08090b"); p3_head(c, "HOLDING LFO: MIX", col)
        c.text(part, 5, 22, XB, col); c.text(title, 60, 27, MB, WHT)
        p3_vals(c, 46, items, col, hot)
        labs = W6 + [None, None, None] + MAIN
        wf = {i: "#3a3d44" for i in range(7)}; wf.update({i: "#26282d" for i in range(10, 16)}); wf[sel] = col
        keybed(c, 114, 122, labs, PARTS, wf, {i: PC[p] if p == part else mix(PC[p], INK, .6) for i, p in enumerate(PARTS)}, {sel: INK}, {i: INK if p == part else WHT for i, p in enumerate(PARTS)})
        c.save(name)
    lev = lambda l, dl, t: [("LEVEL", l, t), ("PAN", .5, "C"), ("REVERB", 0, "0"), ("DELAY", dl, "%d" % round(dl * 100))]
    mixlayer("303A", 0, "LEVEL + SENDS", lev(.7, 0, "-2.6"), None, "p3_send0")
    mixlayer("303A", 0, "LEVEL + SENDS", lev(.7, .45, "-2.6"), 3, "p3_send")
    mixlayer("808", 0, "LEVEL + SENDS", lev(.55, 0, "+2"), None, "p3_level8")
    for z, cp in (("0", 0), ("", .55)):
        mixlayer("808", 2, "COMP + DRIVE", [("COMP", cp, "%d" % round(cp * 100)), ("DRIVE", .2, "20"), ("LF", 0, "SHELF"), ("HF", 1, "BELL")], 0, "p3_comp" + z)

    col = PC["303A"]; c = Cv("#08090b"); p3_head(c, "HOLDING EDIT: SOUND", col)
    c.text("303A", 5, 22, XB, col); c.text("FILTER", 60, 27, MB, WHT)
    p3_vals(c, 46, [("CUTOFF", .42, "54"), ("RESO", .75, "95"), ("ENV", .62, "79"), ("DECAY", .4, "920")], col, 0)
    keybed(c, 114, 122, ["FILTR", "VOICE", "TUNE", "DRIVE"], PARTS, {0: col, 1: "#3a3d44", 2: "#3a3d44", 3: "#3a3d44"}, {i: PC[p] if p == "303A" else mix(PC[p], INK, .6) for i, p in enumerate(PARTS)}, {0: INK}, {2: INK})
    c.save("p3_303")

    c = Cv("#08090b"); p3_head(c, "HOLDING FX: PUNCH IN", "#ffd23c")
    c.text("REPEAT", 5, 22, XB, "#ffd23c"); c.text("LOOPS WHAT IS PLAYING", 82, 28, S, GRY)
    p3_vals(c, 46, [("LENGTH", .5, "1/8"), ("PITCH", 0, "0"), ("FILTER", .5, "OFF"), ("SCENE", 0, "A")], "#ffd23c", 0)
    fx = ["REPT", "STOP", "REVRS", "FREEZ", "HALF", "DOUBL", "SEQRV", "SHUFL", "SCRCH", "GATE", "NOSWG", "JUMP", "PAGE"]
    wf = {i: "#6b5a1c" for i in range(13)}; wf[0] = "#ffd23c"
    keybed(c, 114, 122, fx, PARTS + ["FILL", "QUANT", "SCN A", "SCN B", "RELD", "REC"], wf, {i: mix(PC[p], INK, .5) for i, p in enumerate(PARTS)}, {0: INK}); c.save("p3_fx")


# ================================================================= 4  THE MAP: every page has its own key
MAP = [("SOUND", "303A"), ("STEPS", 0), ("WRITE", 0), ("PATTERNS", 0), ("LEVEL", 0), ("EQ", 0), ("COMP", 0), ("INSERTS", 0), ("REVERB", 0), ("DELAY", 0), ("FX C", 0), ("FX D", 0), ("MASTER", 0), ("BUS COMP", 0), ("SONG", 0), ("SETTINGS", 0)]
GC = ["#f1ede2", "#ffd23c", "#7fb0ff", "#ff8f7a"]
GN = ["PLAY", "CHANNEL", "EFFECTS", "WHOLE SONG"]
VAL = {4: "-2.6 DB", 5: "FLAT", 6: "OFF", 7: "RAT", 8: "ROOM", 9: "1/8. TAPE", 10: "OFF", 11: "OFF", 12: "COMP 75%", 13: "OFF", 14: "4 BARS", 15: "", 0: "", 1: "16 STEPS", 2: "A MIN", 3: "P01"}


def p4_page(part, num, name, items, hot, fn, low=None):
    col = PC[part]; c = Cv("#101114")
    c.rect(0, 0, 240, 44, col); c.text(part, 6, 3, XB, INK); c.text("P01 128", 192, 6, MB, INK, "r"); c.play(222, 7, INK)
    c.text(name, 6, 25, MB, INK, "l"); g = GC[(num - 1) // 4]
    c.rect(214, 24, 20, 16, INK); c.text(str(num), 224, 26, MB, g, "c"); c.text("KEY", 208, 27, S, INK, "r")
    for i, (n, v, t) in enumerate(items):
        x = i * 60; H = 84
        c.rect(x + 2, 48, 56, H, "#25272c"); h = round(H * v)
        c.rect(x + 2, 48 + H - h, 56, h, g if i == hot else mix(g, INK, .5))
        c.rect(x + 8, 52, 44, 13, "#101114"); c.text(n, x + 30, 53, MB, WHT, "c")
        f = XB if c.tw(t, XB) <= 48 else MB; w = c.tw(t, f) + 8
        c.rect(x + 30 - w // 2, 104, w, 23, "#101114"); c.text(t, x + 30, 106 if f is XB else 110, f, WHT, "c")
    c.rect(0, 136, 240, 104, "#101114")
    low(c, col); c.save(fn)


def p4_map(part, fn):
    c = Cv("#101114"); val = dict(VAL)
    if part == "808": val.update({2: "KIT LEVELS", 4: "+2 DB", 5: "LOW +8", 7: "OFF"})
    for i, p in enumerate(PARTS):
        x = i * 48; on = p == part
        c.rect(x, 0, 47, 26, PC[p] if on else mix(PC[p], INK, .7)); c.text(p, x + 24, 7, MB, INK if on else PC[p], "c")
    for i, (n, _) in enumerate(MAP):
        x, y = i % 4 * 60, 29 + i // 4 * 46; g = GC[i // 4]
        off = val[i] in ("OFF", "FLAT")
        c.rect(x + 1, y, 58, 44, mix(g, INK, .8) if off else g); k = g if off else INK
        c.text(str(i + 1), x + 5, y + 3, S, k); c.text(n, x + 30, y + 14, MB, k, "c"); c.text(val[i], x + 30, y + 28, S, k, "c")
    for i in range(16): c.rect(1 + i * 15, 215, 13, 13, GC[i // 4])
    c.text("BLACK KEYS: PART    WHITE KEYS: PAGE", 120, 229, S, GRY, "c"); c.save(fn)


def p4():
    for z, part in (("", "303A"), ("8", "808")):
        p4_map(part, "p4_map" + z)


    def bass(c, col): roll(c, 140, 66, col, "#17191d"); grid_steps(c, 212, 22, LANE["303A"], col)
    p4_page("303A", 1, "SOUND 1 OF 3: FILTER", [("CUTOFF", .42, "54"), ("RESO", .75, "95"), ("ENV", .62, "79"), ("DECAY", .4, "920")], 0, "p4_303", bass)
    for z, dl in (("0", 0), ("", .45)):
        p4_page("303A", 5, "LEVEL AND SENDS", [("LEVEL", .7, "-2.6"), ("PAN", .5, "C"), ("REVERB", 0, "0"), ("DELAY", dl, "%d" % round(dl * 100))], 3, "p4_send" + z, bass)
    def eight(c, col): 
        for r, d in enumerate(["BD", "RS", "CB", "OH"]):
            c.text(d, 4, 142 + r * 17, MB, GRY)
            for i in range(16): c.rect(27 + i * 13 + i // 4, 142 + r * 17, 11, 13, col if (r, i) in {(1, 6), (1, 13), (2, 3), (2, 10)} else "#5a5d64" if i == PH else "#25272c")
        grid_steps(c, 212, 22, [6, 13], col)
    for z, cp in (("0", 0), ("", .55)):
        p4_page("808", 7, "COMP AND DRIVE", [("COMP", cp, "%d" % round(cp * 100)), ("DRIVE", .2, "20"), ("LF", .04, "SHELF"), ("HF", 1, "BELL")], 0, "p4_comp" + z, eight)
    def nine(c, col):
        for r, d in enumerate(D9):
            y = 137 + r * 7
            for i in range(16): c.rect(2 + i * 15, y, 12, 5, (col if d == "CP" else mix(col, INK, .5)) if i in HITS[d] else "#5a5d64" if i == PH else "#25272c")
        grid_steps(c, 217, 20, HITS["CP"], col)
    p4_page("909", 1, "SOUND: CLAP", [("LEVEL", .78, "99"), ("TUNE", .5, "64"), ("TAIL", .4, "51"), ("DECAY", .85, "108")], 2, "p4_909", nine)


OUT = sys.argv[1]
os.makedirs(OUT, exist_ok=True)
p1(); p2(); p3(); p4()
