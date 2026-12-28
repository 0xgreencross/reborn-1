# SPDX-License-Identifier: GPL-3.0-only
"""The manual's drawings, as inline SVG: the FM-1's front with what each control does, the keys on each screen, and the diagrams.
Text uses the page's own fonts; the colours are the site's."""
from html import escape as esc

INK, GRID, RED, AMB = "#15171a", "#3a4048", "#ff3b22", "#ffb057"
PART = {"303A": "#e3e7ea", "303B": "#a9bac6", "808": "#a3a878", "909": "#f3d9b4"}   # the parts, in the order of the rack, near the colours of their fronts
GROUPS = {"FILTER": "#ff5a4e", "KILL": "#ffa53c", "ECHO": "#f3e34a", "DIRT": "#f1f1f4", "RISE": "#b4cbdc"}   # PUNCH-INS' white keys, as on the screen
AFTER = [0, 1, 2, 4, 5, 7, 8, 9, 11, 12, 14]                  # black key k sits after this white key


def svg(w, h, body, label, cls=""):
    return f'<svg class="draw {cls}" viewBox="0 0 {w} {h}" role="img" aria-label="{esc(label, True)}">{body}</svg>'


def t(x, y, s, size=16, fill="#e9e9ea", anchor="middle", weight=600):
    return f'<text x="{x:g}" y="{y:g}" font-size="{size}" fill="{fill}" text-anchor="{anchor}" font-weight="{weight}">{esc(str(s))}</text>'


def lines(x, y, s, size, fill, gap=None, **k):
    """text in the lines | marks, the block's middle at y"""
    ls, gap = str(s).split("|"), gap or size * 1.05
    y0 = y - (len(ls) - 1) * gap / 2 + size * .35
    return "".join(t(x, y0 + i * gap, a, size, fill, **k) for i, a in enumerate(ls))


def rect(x, y, w, h, fill, r=0, extra=""):
    return f'<rect x="{x:g}" y="{y:g}" width="{w:g}" height="{h:g}" fill="{fill}"' + (f' rx="{r:g}"' if r else "") + f" {extra}/>"


def line(x1, y1, x2, y2, c, w=2, extra=""):
    return f'<line x1="{x1:g}" y1="{y1:g}" x2="{x2:g}" y2="{y2:g}" stroke="{c}" stroke-width="{w}" {extra}/>'


def keybed(x0, y0, w, h, white=None, black=None, wfill=None, bfill=None, size=15):
    """the 16 white and 11 black keys: labels and colours by number from 1; a key without either is plain"""
    white, black, wfill, bfill = white or {}, black or {}, wfill or {}, bfill or {}
    s = [rect(x0, y0, w, h, "#1e2023", 20)]
    pitch = (w - 24) / 16
    kw = pitch * .84
    for i in range(1, 17):
        x, y, kh = x0 + 12 + (i - 1) * pitch + (pitch - kw) / 2, y0 + h * .44, h * .5
        s.append(rect(x - 2, y - 2, kw + 4, kh + 6, "#0b0c0d", kw / 2 + 2) + rect(x, y, kw, kh, wfill.get(i, "#e4e5e8"), kw / 2))
        if i in white:
            s.append(lines(x + kw / 2, y + kh / 2, white[i], size, INK))
    for k, a in enumerate(AFTER, 1):
        x, y, kh = x0 + 12 + (a + 1) * pitch - kw / 2, y0 + 15, h * .35
        s.append(rect(x - 2, y - 2, kw + 4, kh + 6, "#0b0c0d", kw / 2 + 2) + rect(x, y, kw, kh, bfill.get(k, "#b9bbc0"), kw / 2))
        if k in black:
            s.append(lines(x + kw / 2, y + kh / 2, black[k], size, INK))
    return "".join(s)


def press(keys):
    """a step's keys, lit: 'b1,w1,w5' -> the keybed with those numbers on it"""
    w = {int(k[1:]): k[1:] for k in keys if k[0] == "w"}
    b = {int(k[1:]): k[1:] for k in keys if k[0] == "b"}
    said = " and ".join(f"{n} {', '.join(str(i) for i in sorted(d))}" for n, d in (("black key" + "s" * (len(b) > 1), b), ("white key" + "s" * (len(w) > 1), w)) if d)
    return svg(940, 232, keybed(2, 0, 936, 230, w, b, {k: "#ffab45" for k in w}, {k: "#ffab45" for k in b}, 26), "The keys to press: " + said, "press")


def panel(screen):
    """the front, each control with its use in a word or two"""
    W, H = 1000, 760
    s = ['<defs><linearGradient id="pbody" x2="0" y2="1"><stop offset="0" stop-color="#4a4e55"/><stop offset="1" stop-color="#303338"/></linearGradient>'
         '<radialGradient id="pcap" cx=".4" cy=".3" r=".9"><stop offset="0" stop-color="#4c5057"/><stop offset="1" stop-color="#121315"/></radialGradient></defs>',
         rect(4, 4, W - 8, H - 8, "url(#pbody)", 46)]

    def knob(x, y, name, use):
        s.append(t(x, y - 40, name, 16) + f'<circle cx="{x}" cy="{y}" r="30" fill="#17191b"/><circle cx="{x}" cy="{y}" r="22" fill="url(#pcap)"/>'
                 + line(x, y - 23, x, y - 12, "#fff", 3.5) + t(x, y + 51, use, 16, AMB))

    def button(x, y, name, use, w=56):
        s.append(rect(x - 1.5, y - 1.5, w + 3, 51, "#0e0f11", 10) + rect(x, y, w, 46, "#373b41", 9))
        s.append(lines(x + w / 2, y + 23, name, 13 if "|" in name else 16, "#e9e9ea") + lines(x + w / 2, y + 66, use, 15, AMB))

    knob(105, 92, "MASTER", "volume"); knob(215, 92, "SELECT", "filter")
    knob(105, 212, "PRESETS", "pattern"); knob(215, 212, "ALGORITHM", "part")
    button(70, 292, "OCT-", "knobs, steps", 82); button(168, 292, "OCT+", "knobs, steps", 82)
    s.append(rect(300, 44, 250, 250, "#08090a", 26) + f'<image x="305" y="49" width="240" height="240" href="{screen}" />')
    for i in range(4):
        x = 610 + i * 104
        s.append(t(x, 52, f"KNOB {i + 1}", 16) + f'<circle cx="{x}" cy="92" r="28" fill="#17191b"/><circle cx="{x}" cy="92" r="20" fill="url(#pcap)"/>' + line(x, 71, x, 81, "#fff", 3.5))
    s.append(t(766, 146, "the four knobs on the screen", 16, AMB))
    s.append(rect(568, 164, 404, 218, "#22252a", 18))
    for i, (n, u) in enumerate([("FX", "effects"), ("SEL", "mutes,|scenes"), ("ENV", "sound"), ("LFO", "mixer"), ("EDIT", "length,|copy"), ("GLO", "settings")]):
        button(582 + i * 63, 176, n, u)
    for i, (n, u) in enumerate([("HOME", "the rack,|song"), ("SAVE", "save,|copy"), ("ARP", "bass|lines"), ("SEQ", "steps"), ("PLAY|STOP", "play"), ("REC", "record")]):
        button(582 + i * 63, 278, n, u)
    s.append(keybed(36, 440, 928, 290, {i: i for i in range(1, 17)}, {i: i for i in range(1, 12)}, size=22))
    s.append(t(52, 424, "Black keys: drums, mutes", 17, AMB, "start") + t(948, 424, "White keys: the 16 steps, or 16 patterns", 17, AMB, "end"))
    return svg(W, H, "".join(s), "The FM-1's front, with what each control does. The table below says the same in words.", "panel")


KEYS = {
    "909": ("The keys on the 909: black keys are bass drum, snare, low, mid and high tom, rim shot, clap, closed hat, open hat, crash and ride. White keys are the 16 steps.",
            None, dict(enumerate("BD SD LT MT HT RS CP CH OH CR RD".split(), 1)), None, "#ffb05c"),
    "808": ("The keys on the 808: black keys are bass drum, snare, low, mid and high tom, rim shot, clap, cowbell, cymbal, open hat and closed hat. White keys are the 16 steps.",
            None, dict(enumerate("BD SD LT MT HT RS CP CB CY OH CH".split(), 1)), None, "#ff7a70"),
    "home": ("The keys on LIVE: white keys are patterns 1 to 16, or 17 to 32.", {i: f"P{i}" for i in range(1, 17)}, None, None, None),
    "live": ("The black keys: 1 to 4 mute 303A, 303B, 808 and 909, 5 is FILL, 6 to 9 solo the same four, 10 taps the tempo, 11 is QUANTISE.",
             None, {i + o: ("M|" if o == 1 else "S|") + n for o in (1, 6) for i, n in enumerate(PART)} | {5: "FILL", 10: "TAP", 11: "QUAN-|TISE"}, None, None),
    "punch-w": ("PUNCH-INS' white keys, 1 to 16: low-pass, high-pass, band, acid, kill low, kill mid, kill high, throw, echo freeze, wash, crush, drive, pump, octave up, build, drop.",
                dict(enumerate("LOW|PASS,HIGH|PASS,BAND,ACID,KILL|LOW,KILL|MID,KILL|HIGH,THROW,ECHO|FREEZE,WASH,CRUSH,DRIVE,PUMP,OCT|UP,BUILD,DROP".split(","), 1)), None, None, None),
    "punch-b": ("PUNCH-INS' black keys, 1 to 11: repeat, page loop, jump back, reverse, sequence reverse, tape stop, freeze, gate, half-time, double-time, scratch.",
                None, dict(enumerate("REPEAT,PAGE|LOOP,JUMP|BACK,RE-|VERSE,SEQ|REV,TAPE|STOP,FREEZE,GATE,HALF|TIME,DOUBLE|TIME,SCRA-|TCH".split(","), 1)), None, None),
}


def keymap(name):
    label, white, black, _, bcol = KEYS[name]
    wf, bf, size = None, {k: bcol for k in black} if bcol else None, 17
    if name == "punch-w":
        wf, size = dict(enumerate([c for c, n in zip(GROUPS.values(), (4, 3, 3, 3, 3)) for _ in range(n)], 1)), 12.5
    elif name == "punch-b":
        bf, size = {k: "#fff3d6" for k in black}, 12.5
    elif name == "live":
        bf, size = {i + o: c for o in (1, 6) for i, c in enumerate(PART.values())} | {5: "#ffab45"}, 13.5
    elif name != "home":
        white = {i: i for i in range(1, 17)}
    return svg(940, 262, keybed(2, 0, 936, 260, white, black, wf, bf, size), label, "map")


def cells(x, y, n, on, colour, w=26, h=26, gap=4, off=GRID, group=4):
    s, at = [], []
    for i in range(n):
        xx = x + i * (w + gap) + (i // group * 5 if group else 0)
        at.append(xx)
        s.append(rect(xx, y, w, h, colour if i in on else off, 3))
    return "".join(s), at


def lengths():
    """a 16-step beat over a 12-step line for three bars"""
    s, w = [rect(0, 0, 940, 208, "#101215", 8)], 15.2
    for row, (name, n, on, c) in enumerate([("909, 16 steps", 16, {0, 4, 8, 12}, PART["909"]), ("303A, 12 steps", 12, {0, 3, 5, 8, 10}, PART["303A"])]):
        y = 44 + row * 76
        s.append(t(20, y - 11, name, 17, c, "start"))
        for i in range(48):
            x = 20 + i * (w + 3.55)
            s.append(rect(x, y, w, 30, c if i % n in on else GRID, 2))
            if i % n == 0:
                s.append(line(x - 2, y - 5, x - 2, y + 36, "#fff", 2))
    s.append(t(20, 190, "Each white line is a new start. They meet again after 48 steps, three bars of the 909.", 17, "#c9ccd2", "start", 500))
    return svg(940, 208, "".join(s), "A 909 pattern of 16 steps over a 303 line of 12 steps. The two start together, drift apart and meet again after 48 steps.")


def cond():
    s = [rect(0, 0, 940, 236, "#101215", 8)]
    rows = [("100%", [1, 1, 1, 1]), ("1:2", [1, 0, 1, 0]), ("3:4", [0, 0, 1, 0]), ("NOT 1:4", [0, 1, 1, 1]), ("1ST", [1, 0, 0, 0])]
    for p in range(4):
        s.append(t(260 + p * 180, 32, f"pass {p + 1}", 17, "#c9ccd2", weight=500))
    for r, (n, on) in enumerate(rows):
        y = 46 + r * 36
        s.append(t(20, y + 20, n, 18, AMB, "start"))
        for p in range(4):
            s.append(rect(180 + p * 180, y, 160, 26, PART["909"] if on[p] else GRID, 3))
    return svg(940, 236, "".join(s), "When a step plays over four passes of its pattern. 100%: every pass. 1:2: passes 1 and 3. 3:4: pass 3. NOT 1:4: passes 2, 3 and 4. 1ST: only the first.")


def ratchet():
    s = [rect(0, 0, 940, 170, "#101215", 8)]
    items = [("one hit", [(0, 1)]), ("x3", [(0, 1), (1 / 3, 1), (2 / 3, 1)]), ("x4, louder", [(0, .35), (.25, .55), (.5, .78), (.75, 1)]), ("FLAM", [(-.09, .45), (0, 1)]), ("6/48 early", [(-.125, 1)])]
    for i, (n, hits) in enumerate(items):
        x, w = 36 + i * 180, 140
        s.append(rect(x, 24, w, 92, GRID, 3))
        for a, v in hits:
            s.append(rect(x + a * w, 116 - 92 * v, 7, 92 * v, PART["909"], 1))
        s.append(t(x + w / 2, 146, n, 18, "#e9e9ea"))
    return svg(940, 170, "".join(s), "Five versions of one step: one hit; three hits in the step; four hits getting louder; a flam, with a soft hit just before; and one hit 6/48 of a step early.")


def repeat():
    s = [rect(0, 0, 940, 214, "#101215", 8)]
    cols = ["#e8bd3e", "#ef8232", "#d2503f", "#f0e8d2"]

    def beats(y, seq, hot=()):
        for i, b in enumerate(seq):
            x = 130 + i * 98
            s.append(rect(x, y, 92, 40, cols[b % 4], 3, 'opacity=".35"' if i in hot else "") + t(x + 46, y + 27, b + 1, 20, INK))
    s.append(t(20, 78, "the song", 17, "#c9ccd2", "start", 500) + t(20, 158, "you hear", 17, "#c9ccd2", "start", 500))
    beats(52, range(8), (3, 4, 5))
    beats(132, [0, 1, 2, 2, 2, 2, 6, 7])
    s.append(rect(130 + 3 * 98 - 3, 24, 3 * 98, 164, "none", 5, f'stroke="{RED}" stroke-width="3"') + t(130 + 4.5 * 98 - 3, 18, "black key 1 held", 17, "#ff8a78"))
    s.append(t(130 + 6 * 98, 204, "let go: back on beat 7", 17, "#ff8a78", "start"))
    return svg(940, 214, "".join(s), "Beat repeat. While black key 1 is held over beats 4, 5 and 6, you hear beat 3 again and again. The song keeps counting underneath, so when you let go it carries on at beat 7.")


def notes():
    s = [rect(0, 0, 940, 200, "#101215", 8)]
    g, x0, w = PART["303A"], 24, 55.6
    for i in range(16):
        s.append(rect(x0 + i * w + 1, 16, w - 3, 130, "#1b1e22"))
        s.append(t(x0 + i * w + w / 2, 166, i + 1, 15, "#8d939c", weight=500))

    def n(a, l, y):
        s.append(rect(x0 + a * w + 3, y, l * w - 9, 20, g, 3))
    n(0, 1, 100); n(3, 3, 74); n(8, 2, 100); n(10, 1.4, 48); n(14, 1, 74)
    s.append(f'<path d="M{x0 + 10 * w - 6} 110C{x0 + 10 * w + 8} 110 {x0 + 10 * w - 12} 58 {x0 + 10 * w + 6} 58" stroke="{g}" stroke-width="5" fill="none"/>')
    for a, y, c in ((.5, 92, "NOTE"), (4.5, 66, "3 STEPS"), (9, 92, "SLIDE"), (14.5, 66, "NOTE")):
        s.append(t(x0 + a * w, y, c, 15, "#fff"))
    s.append(t(24, 190, "Steps 5 and 6 are ties. They hold step 4's note.", 16, "#c9ccd2", "start", 500))
    return svg(940, 200, "".join(s), "A 303 line on 16 steps: a one-step note on step 1, a note three steps long on step 4, a note on step 9 that slides into step 11, and a one-step note on step 15.")


def flow():
    """from the four parts to the outputs"""
    W, H = 1000, 560
    s = [rect(0, 0, W, H, "#101215", 8), '<defs><marker id="ar" viewBox="0 0 8 8" refX="7" refY="4" markerWidth="7" markerHeight="7" orient="auto"><path d="M0 0L8 4L0 8z" fill="#c9ccd2"/></marker></defs>']

    def box(x, y, w, h, title, sub="", fill="#2b3037", col="#e9e9ea"):
        n = len(sub.split("|")) if sub else 0
        top = y + h / 2 - (n * 18 + 24) / 2 + 12 if n else y + h / 2
        s.append(rect(x, y, w, h, fill, 5) + lines(x + w / 2, top, title, 18, col))
        if n:
            s.append(lines(x + w / 2, top + 14 + n * 9, sub, 15, "#c9ccd2", 18, weight=500))

    def go(*p, c="#c9ccd2", dash=""):
        d = "M" + "L".join(f"{x} {y}" for x, y in p)
        s.append(f'<path d="{d}" fill="none" stroke="{c}" stroke-width="2.5" marker-end="url(#ar)" {dash}/>')
    for i, (n, c) in enumerate(PART.items()):
        y = 24 + i * 82
        box(20, y, 90, 48, n, fill=c, col=INK)
        go((110, y + 24), (140, y + 24))
    box(144, 24, 216, 296, "Channel strip", "EQ, compressor|two inserts|level, pan")
    s.append(line(395, 200, 395, 400, "#c9ccd2", 2.5))
    go((360, 96), (690, 96)); s.append(t(420, 86, "dry", 15, "#c9ccd2", "start", 500))
    go((360, 200), (430, 200)); s.append(t(412, 160, "sends", 15, "#c9ccd2", "start", 500))
    box(434, 172, 196, 148, "Effects", "C, D|delay, reverb|each with a return strip")
    go((630, 216), (660, 216), (660, 132), (690, 132))
    go((395, 400), (430, 400)); box(434, 356, 196, 88, "Bus B", "strip, two inserts")
    go((630, 400), (676, 400), (676, 156), (690, 156))
    box(694, 60, 130, 260, "Master", "two inserts|bus compressor|DRIVE, COMP|PUMP, FILTER|limiter")
    go((824, 130), (866, 130)); go((824, 250), (866, 250))
    box(870, 96, 112, 68, "Phones,|line out", fill="#e4e5e8", col=INK); box(870, 216, 112, 68, "USB 1, 2", fill=AMB, col=INK)
    go((250, 320), (250, 506), (866, 506)); s.append(t(262, 496, "each part on its own channels, before the master", 15, "#c9ccd2", "start", 500))
    box(870, 472, 112, 68, "USB|3 to 10", fill=AMB, col=INK)
    go((560, 320), (560, 340), (800, 340), (800, 490), (866, 490))
    s.append(t(806, 420, "returns", 15, "#c9ccd2", "start", 500))
    return svg(W, H, "".join(s),
               "Where the sound goes. Each part runs through its channel strip, then to the master. Sends go to the effects, whose returns also reach the master, and to Bus B. "
               "The master feeds the headphones, the line out and USB channels 1 and 2. The parts and the returns also go to USB channels 3 to 10 before the master.")


def cable():
    s = [rect(0, 0, 940, 288, "#101215", 8)]
    rows = [("1, 2", "Main mix, left and right", "#e9e9ea"), ("3", "303A", PART["303A"]), ("4", "303B", PART["303B"]), ("5, 6", "808, left and right", PART["808"]),
            ("7, 8", "909, left and right", PART["909"]), ("9, 10", "Effects, left and right", "#a9bbe8")]
    s.append(rect(28, 84, 200, 120, "#3b3f45", 14) + rect(108, 97, 44, 44, "#08090a", 5) + rect(40, 155, 176, 40, "#1e2023", 6))
    for i in range(16):
        s.append(rect(45 + i * 10.6, 169, 8, 22, "#e4e5e8", 4))
    s.append(t(128, 231, "FM-1", 18) + line(228, 144, 352, 144, "#c9ccd2", 7) + t(290, 129, "USB", 16, "#c9ccd2"))
    for i, (ch, n, c) in enumerate(rows):
        y = 18 + i * 42
        s.append(rect(356, y, 566, 38, "#24282e", 3) + rect(356, y, 7, 38, c) + t(380, y + 26, ch, 18, "#c9ccd2", "start") + t(450, y + 26, n, 18, "#e9e9ea", "start"))
    return svg(940, 288, "".join(s), "The FM-1's USB channels: 1 and 2 the main mix, 3 the 303A, 4 the 303B, 5 and 6 the 808, 7 and 8 the 909, 9 and 10 the effects.")


DIAGRAMS = {"lengths": lengths, "cond": cond, "ratchet": ratchet, "repeat": repeat, "notes": notes, "flow": flow, "cable": cable}
