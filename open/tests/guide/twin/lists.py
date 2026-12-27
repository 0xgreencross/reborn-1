#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Every row of every list (SEL on a page, GLO): one click up and down moves that setting alone and shows it; all the way down and up it stops
at the ends instead of coming round; and SAVE + a pattern key copies the pattern there and touches nothing else.   twin/lists.py SIM.so IFACE"""
import sys
import press


def diff(a, b): return [(g, i, x, y) for g in a if g not in press.NAV for i, (x, y) in enumerate(zip(a[g], b[g])) if x != y]


def main():
    so, iface = sys.argv[1], int(sys.argv[2]); n = 0; seen = set()
    for part in range(4):
        for view in ("EDIT", "SEQ", "FX", "LFO", "GLO"):
            if part and view == "GLO": continue
            s = press.Hands(so); s.boot(iface, 0, "HOME"); s.turn("ALGO", part, 150); s.tap(view); s.run(400)
            if iface == 3: s.tap("HOME") if view != "GLO" else 0; s.run(400)
            if view != "GLO": s.tap("SEL"); s.run(400)
            st = s.st(); rows = s.rows()
            if not rows: print("no list", part, view, st["title"], st["ov"]); continue
            for no, name, val, ref in rows:
                key = (ref, view)
                if key in seen or ref.startswith("5."): continue
                seen.add(key)
                def one():
                    cur = s.st()["row"][0]; at = [r[0] for r in rows]; s.turn("SELECT", at.index(no) - at.index(cur), 80) if no != cur else 0; r = s.st()["row"]
                    if not r or r[0] != no: return "can't reach", r
                    a = s.snap(); out = []
                    for d in (1, -1): s.turn("ALGO", d, 150); s.run(300); v = s.st()["row"]; out.append((v and v[2], diff(a, s.snap()))); s.turn("ALGO", -d, 150); s.run(300)
                    ends = []
                    for d in (1, -1):
                        s.turn("ALGO", 150 * d, 12); s.run(300); x = s.st()["row"]; s.turn("ALGO", 3 * d, 150); y = s.st()["row"]; ends.append((x and x[2], y and y[2]))
                    return out, ends
                try: r = press.forked(one)
                except EOFError: print("CRASH", part, view, name); continue
                n += 1
                if r[0] == "can't reach": print("CAN'T REACH", part, view, no, name, r[1]); continue
                (u, d), ends = r
                if not u[1] and not d[1] and u[0] == d[0]: print("NOTHING MOVES", part, view, name, val, u[0])
                for w in (u, d):
                    if len({g for g, *_ in w[1]}) > 1 or len(w[1]) > 4: print("MORE", part, view, name, val, "->", w[0], w[1][:6])
                for x, y in ends:
                    if x != y: print("NO STOP", part, view, name, x, y)
    print(iface, "rows", n)
    for part, page in (("909", "HOME"), ("909", "SEQ")):
        s = press.Hands(so); s.boot(iface, 0, "SEQ"); [s.tap(k) for k in ("w1", "w4", "w7")]; s.run(1500)
        if page == "HOME": s.tap("HOME"); s.run(400)
        a = s.snap(); size = len(a["patterns"]) // 32
        for up in (0, 1):
            for k in range(16):
                def cp():
                    s.raw("SAVE", 1, 200)
                    if up: s.tap("OCT+"); s.run(100)
                    s.tap(f"w{k + 1}"); s.raw("SAVE", 0, 600); return s.snap(), s.st()["title"]
                b, t = press.forked(cp); at = up * 16 + k; w = [q for q in diff(a, b) if not (q[0] == "patterns" and q[1] // size == at)]
                ok = b["patterns"][at * size:(at + 1) * size] == a["patterns"][:size]
                if w or not ok: print("COPY", page, "to", at + 1, "same" if ok else "NOT COPIED", w[:4])


main()
