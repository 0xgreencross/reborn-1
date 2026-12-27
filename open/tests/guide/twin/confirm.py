#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""What the simulator found, asked of the FM-1 itself.   twin/confirm.py OUT_DIR  -> script.json for play.py, marks.json (what is when,
and what the simulator did), sim_log.json.  Starts from the factory sounds (a FACTORY RESET is not in it: PART and pattern 1 cleared by commands)
and leaves notes behind: restore the project afterwards."""
import json, os, random, sys
import numpy as np
import trace, run
from press import KEYS

HOLD = 700


class Hands(trace.Twin):
    """presses at any moment: play([(ms, control, held ms or clicks)])"""
    def play(s, l, rest):
        t = 0; ev = []
        for a, c, h in l:
            if c in run.ENC: ev += [(a + 75 * i, 1, c, 1 if h > 0 else -1) for i in range(abs(h))]; s.ev += [[s.ms() + a + 75 * i, "turn", 64 + run.ENC[c], 1 if h > 0 else -1] for i in range(abs(h))]
            else: ev += [(a, 1, c, 0), (a + h, 0, c, 0)]; s.ev.append([s.ms() + a, "press", s.code(c), h])
        for a, on, c, d in sorted(ev, key=lambda e: (e[0], e[1])):
            s.run(a - t); t = a
            if c in run.ENC: s.x.web_enc(run.ENC[c], d)
            elif c in run.BTN: s.b = s.b | 1 << run.BTN[c] if on else s.b & ~(1 << run.BTN[c]); s.x.web_buttons(s.b)
            else: i = (run.WHITE if c[0] == "w" else run.BLACK)[int(c[1:]) - 1]; s.k = s.k | 1 << i if on else s.k & ~(1 << i); s.x.web_keys(s.k)
        s.run(rest)
    def midi(s, *b): s.out.append([s.ms(), ["midi", *b]]); s.x.t_midi(*(list(b) + [0, 0])[:3])
    def state(s):
        r = s.rack(51, 1, want=57, ms=150); s.rack(51, 0); return r[0] if r else None


def main():
    out = sys.argv[1]; os.makedirs(out, exist_ok=True); so = os.path.join(out, "sim.so"); run.build(so); s = Hands(so); M = []
    def mark(kind, **k): M.append(dict(t=s.ms(), kind=kind, **k))
    setp = lambda t, v, i, x: s.rack(43, t, v, i, x, ms=8)
    def clear():
        for p in (0, 1):
            for v in range(11):
                for i in range(16): s.rack(48, p, i, v, 0, ms=6)
        for p in (2, 3):
            for i in range(16): s.rack(48, p, i, 45, 0, ms=6)
        for i in range(16): s.rack(48, 4, i, 0, ms=6)
    s.sysex([0x7D, 0x53, 0x52, 1]); s.run(500); clear()
    # 1. ATTACK and the DRIVEs, low then high, four times: one drum, a hit every beat
    for t, v, i, n in ((0, 0, 1, "909 BD ATTACK"), (0, 2, 3, "909 LT ATTACK"), (0, 3, 3, "909 MT ATTACK"), (0, 4, 3, "909 HT ATTACK"), (1, 0, 4, "808 BD ATTACK"), (1, 6, 3, "808 CP ATTACK"),
                       (0, 0, 0, "909 BD TUNE"), (5, 0, 4, "909 channel DRIVE"), (5, 1, 4, "808 channel DRIVE")):
        kit, dr = (t, v) if t < 2 else (v, 0); d = s.rack(41, t, v, i)[0][5]
        for q in (0, 4, 8, 12): s.rack(48, kit, q, dr, 1)
        s.rack(49, 1); s.run(1000)
        for turn in range(4):
            for x in (0, 127): setp(t, v, i, x); s.run(300); s.wave = []; mark("sound", name=n, value=x, ms=3840); s.run(3840); M[-1]["n"] = turn
        s.rack(49, 0); setp(t, v, i, d)
        for q in (0, 4, 8, 12): s.rack(48, kit, q, dr, 0)
        s.run(400)
    # 2. a button and a key, slowly and quickly, in three interfaces
    for iface in (0, 1, 5):
        s.play([(0, "GLO", 400), (150, {0: "w6", 1: "w1", 5: "w5"}[iface], 90)], 900)
        for home in (1, 0):
            for b in ("SEQ", "EDIT", "LFO"):
                for k in ("b3", "w3"):
                    for gap in (40, 120, 220, 450, HOLD):
                        s.play([(0, "EDIT", 80)] + ([(400, "HOME", 80)] if home else []), 500)
                        for q in range(4): s.rack(53, q, 127, 0, ms=8)
                        s.rack(52, 0, 0); s.run(100); a = s.state(); mark("press", iface=iface, start="HOME" if home else "EDIT", keys=f"{b}+{k}", gap=gap, before=a)
                        s.play([(0, b, gap + 200), (gap, k, 90)], 600); M[-1]["after"] = s.state(); M[-1]["steps"] = s.rack(47, 0, 0)[0][:6]
                        s.play([(0, "HOME", 80)], 300)
    s.play([(0, "GLO", 400), (150, "w6", 90)], 900); clear()
    # 3. HOME held with a black key on HOME
    s.play([(0, "EDIT", 80), (400, "HOME", 80)], 600); mark("home+black", before=s.state()); s.play([(0, "HOME", 500), (250, "b3", 90)], 600); M[-1]["after"] = s.state(); s.rack(53, 2, 127, 0); s.play([(0, "EDIT", 80)], 500)
    # 4. a step held: KNOB 1 its note, OCT- and OCT+ its octave, on both 303s; on the drum machines' EDIT page KNOB 1 its TUNE
    N = [45, 48, 52, 57, 40, 43, 47, 50, 45, 55, 38, 41, 45, 60, 36, 50]; part = 0
    for iface, steps in ((5, range(1, 17)), (0, (1, 6, 11, 16)), (3, (2, 7, 12)), (4, (3, 8, 13))):
        s.play([(0, "GLO", 400), (150, f"w{ {0: 6, 3: 3, 4: 4, 5: 5}[iface]}", 90)], 900)
        for p in (2, 3, 0, 1):
            s.play([(0, "EDIT", 80)], 500); s.play([(0, "HOME", 80)], 500) if iface == 3 else None; part = ("909", "808", "303A", "303B").index(s.st()["part"])
            if p != part: s.play([(0, "ALGO", p - part)], 500)
            s.play([(0, "SEQ" if p > 1 else "EDIT", 80)] + ([(400, "HOME", 80)] if iface == 3 and p < 2 else []), 700)
            for i in range(16): s.rack(48, p, i, *([N[i], 1] if p > 1 else [0, i % 2]), ms=8)
            for playing in (0, 1):
                s.rack(49, playing); s.run(300)
                for st in steps if p > 1 or iface else steps[:2]:
                    for c, n in (("K1", 1), ("OCT+", 80), ("OCT-", 80), ("K1", -1)) if p > 1 else (("K1", 2), ("K1", -2)):
                        pat = s.st()["ppat"][p]; mark("hold", iface=iface, part=p, playing=playing, step=st, what=c, by=n, before=s.rack(47, p, pat)[0]); s.play([(0, f"w{st}", 650), (300, c, n)], 300); M[-1]["st"] = [s.st()["part"], s.st()["title"], s.st()["iface"]]; M[-1]["said"] = [x[1] for x in s.said][-3:]; M[-1]["after"] = s.rack(47, p, pat)[0]
            s.rack(49, 0); s.run(200)
    s.play([(0, "ALGO", -1)], 300); s.play([(0, "GLO", 400), (150, "w6", 90)], 900); clear()
    # 5. MIDI: every controller of the manual's table, every note of it
    for ch, ccs in ((1, [16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 71, 102, 103, 104, 105]), (2, [7, 10, *range(16, 28), 91, 93]), (3, [7, 10, *range(16, 28), 91, 93]),
                    (10, [7, 10, 12, *range(20, 31), 70, 71, 72, 73, 74, 76, 77, 78, 79, 80, 91, 93, *range(102, 113)]), (11, [7, 10, 12, *range(20, 31), *range(70, 81), 91, 93, *range(102, 113)])):
        for cc in ccs: s.midi(0xB0 | ch - 1, cc, 90); s.run(25)
    s.run(500); mark("cc"); s.ppat = [0] * 4; M[-1]["dump"] = s.dump(1.5)
    for t, v in trace.ROWS:                                         # each setting's default again
        for i in range(16):
            d = s.rack(41, t, v, i, ms=6)
            if d: s.rack(43, t, v, i, d[0][5], ms=6)
    s.run(800)
    for ch, ns in ((10, [36, 38, 41, 45, 50, 37, 39, 42, 46, 49, 51]), (11, [36, 38, 41, 45, 50, 37, 39, 42, 46, 49, 56]), (2, [33, 45, 57]), (3, [33, 45, 57])):
        for n in ns: mark("note", ch=ch, note=n, ms=600); s.midi(0x90 | ch - 1, n, 110); s.run(300); s.midi(0x80 | ch - 1, n, 0); s.run(500)
    # 6. a clock from the computer, unsteady tempo steps, then its own tempo again
    for q in (0, 4, 8, 12): s.rack(48, 0, q, 0, 1)
    s.midi(0xFA)
    for bpm in (60, 120, 174, 90):
        for i in range(24 * 8): s.midi(0xF8); s.run(60000 / bpm / 24)
        mark("clock", bpm=bpm, state=s.state())
    s.midi(0xFC); s.run(2500); mark("clock gone", state=s.state())
    # 7. everything at once for five minutes, with random hands on the panel (never SAVE, never GLO)
    R = random.Random(26)
    for t in (0, 1):
        for v in range(11):
            for q in range(R.randint(0, 3), 16, R.choice([1, 2, 3, 4])): s.rack(48, t, q, v, 1, ms=8)
    for p in (2, 3):
        for q in range(16): s.rack(48, p, q, R.randint(30, 60), R.choice([1, 5, 9, 13]), ms=8)
    for p in range(4): setp(5, p, 1, 60); setp(5, p, 2, 60)
    mark("heavy", stats=s.rack(61)); s.rack(49, 1)
    for k in range(300):
        r = R.random(); btn = ["EDIT", "SEQ", "LFO", "FX", "ARP", "SEL", "HOME", "ENV"]
        if r < .4: l = [(0, R.choice(KEYS), R.choice([60, 90, 300]))]
        elif r < .6: l = [(0, R.choice(btn), 80)]
        elif r < .8: g = R.choice([40, 120, 400]); l = [(0, R.choice(btn), g + 150), (g, R.choice(KEYS), 90)]
        else: l = [(0, R.choice(["K1", "K2", "K3", "K4", "SELECT", "ALGO"]), R.choice([-3, -1, 1, 3]))]
        s.play(l, 600)
        if k % 20 == 19: mark("stats", stats=s.rack(61)); s.play([(0, "HOME", 80)], 200)
    s.rack(49, 0); s.run(3000); mark("end", stats=s.rack(61), state=s.state()); s.run(500)
    json.dump(M, open(os.path.join(out, "marks.json"), "w")); json.dump(s.log, open(os.path.join(out, "sim_log.json"), "w"), separators=(",", ":")); json.dump(trace.script_of(s.out, s.ev), open(os.path.join(out, "script.json"), "w"), separators=(",", ":"))
    print(len(M), "marks,", round(s.ms() / 60000, 1), "min")


main()
