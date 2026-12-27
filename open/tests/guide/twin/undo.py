#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Undo, redo, SAVE and a restart after random work.   twin/undo.py SIM.so FIRST_SEED SEEDS
Each round: 12 random actions on random pages, then UNDO until it says there is nothing: the patterns, sounds and song must be those at
the start; REDO to the end: those before undoing. Then SAVE, off and on: everything saved must come back."""
import ctypes, os, random, sys
import press
KEEP = ("patterns", "sounds", "song")


class Life(press.Hands):
    def combo(s, a, b): s.raw(a, 1, 500); s.raw(b, 1, 90); s.raw(b, 0, 60); s.raw(a, 0, 300)
    def said(s):
        s.x.web_said_buf.restype = ctypes.POINTER(ctypes.c_uint8); n = s.x.web_said_len(); b = bytes(s.x.web_said_buf()[:n]); s.x.web_said_clear()
        return [f[5:-1].decode("ascii", "replace") if f[-1] == 0xF7 else f[5:].decode("ascii", "replace") for f in b.split(b"\xf0")[1:]]


def act(s, R):
    r = R.random()
    if r < .25: s.tap(R.choice(["EDIT", "SEQ", "FX", "LFO"])); return "page"
    if r < .35: s.turn("ALGO", R.choice([-2, -1, 1, 2]), 120); return "part"
    if r < .42: s.turn("SELECT", R.choice([-1, 1]), 120); return "knob page"
    if r < .7: k = R.choice(press.KEYS); s.tap(k, R.choice([60, 200])); return k
    if r < .95: k, n = "K%d" % R.randint(1, 4), R.choice([-9, -2, 1, 5]); s.turn(k, n, R.choice([25, 90])); return f"{k}*{n}"
    a, b = R.choice(["LFO", "ENV", "SAVE", "SEQ", "EDIT"]), R.choice(press.KEYS); s.combo(a, b); return f"{a}+{b}"


def round_(so, seed):
    R = random.Random(seed); s = Life(so); iface = R.choice([0, 0, 5, 5, 1, 2, 3, 4]); s.boot(iface, R.random() < .3, R.choice(list(press.PAGES)[:11])); s.run(1500)
    play = bool(s.st()["playing"]); a = s.snap(); done = []
    for _ in range(12): done.append(act(s, R)); s.run(R.choice([100, 1200]))
    s.run(1500); b = s.snap(); out = []; s.said()
    if s.st()["ov"]: return []
    n = 0
    for n in range(40):
        s.combo("HOME", "REC"); w = s.said()
        if any("NOTHING" in x for x in w): break
    u = s.snap(); out += [f"UNDO {n}: {g} not as at the start, bytes {[i for i, (x, y) in enumerate(zip(a[g], u[g])) if x != y][:12]}" for g in KEEP if u[g] != a[g]]
    for n in range(40):
        s.combo("HOME", "PLAY"); w = s.said()
        if any("NOTHING" in x for x in w): break
    u = s.snap(); out += [f"REDO {n}: {g} not as before, bytes {[i for i, (x, y) in enumerate(zip(b[g], u[g])) if x != y][:12]}" for g in KEEP if u[g] != b[g]]
    if s.st()["playing"]: s.tap("PLAY"); s.run(800)
    s.tap("SAVE"); s.run(4000); c = s.snap(); said = s.said()
    x = s.x; so2 = f"{so}.{os.getpid()}"; import shutil; shutil.copy(so, so2); y = ctypes.CDLL(so2); os.unlink(so2); x.web_nobj.restype = ctypes.c_uint32
    for z in (x, y): z.web_store.restype = ctypes.POINTER(ctypes.c_uint8)
    for o in range(x.web_nobj()):
        k = x.web_store_len(o)
        if k >= 0: ctypes.memmove(y.web_store(o), x.web_store(o), k)
        y.web_store_set_len(o, k)
    for f in ("t_state", "t_list", "t_ref", "t_group"): getattr(y, f).restype = ctypes.c_char_p
    y.web_out_l.restype = y.web_out_r.restype = ctypes.POINTER(ctypes.c_float)
    s.x = y; s.b = s.k = 0; y.web_master(4096); y.web_boot(); s.run(3000); d = s.snap()
    out += [f"RESTART: {g} differs, bytes {[(i, x, y) for i, (x, y) in enumerate(zip(c[g], d[g])) if x != y][:8]}" for g in ("patterns", "sounds", "song", "settings", "part mutes", "drum mutes", "solo", "tempo") if c[g] != d[g]]
    return [f"seed {seed} interface {iface} {'playing' if play else 'stopped'}: {o}   {done if 'RESTART' not in o else said[-3:]}" for o in out]


if __name__ == "__main__":
    for seed in range(int(sys.argv[2]), int(sys.argv[2]) + int(sys.argv[3])):
        for l in press.forked(lambda: round_(sys.argv[1], seed)): print(l, flush=True)
    print("rounds", sys.argv[3])
