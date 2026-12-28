#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The guided bug test: plays every card's steps, in order, on the real firmware in the simulator, words them, and keeps the
screen after (or during) each one:  run.py OUT_DIR  -> guide.json, NN.png (a sheet of 240 x 240 screens for each section).

A step (cards_a.py):  SEQ  SEQ*2  b1  w1,w5  A+B (A held)  A+(B)+C (B tapped while A is held)  X~SECONDS (held so long)
  K1>3  K1<3 clicks   K1>> K1<< all the way   K1<> both ways and back   K*<> each of the page's knobs   K1=VALUE until it says so
  SELECT@PAGE until that page   SELECT:ROW until that row   ALGO=PART, in a list ALGO=VALUE   ROWS:A..B each row both ways
  INSERT an insert's own knobs, on both its pages   MODELROWS:C the rows of a send effect's model   LISTEN SECONDS"""
import ctypes, json, os, re, subprocess, sys
import numpy as np
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__)); OPEN = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)
import cards, cards_a, cards_b, cards_c
BTN = {"FX": 0, "SEL": 1, "ENV": 2, "LFO": 3, "EDIT": 4, "GLO": 5, "HOME": 6, "SAVE": 7, "ARP": 8, "SEQ": 9, "PLAY": 10, "REC": 11, "OCT-": 12, "OCT+": 13}
ENC = {"SELECT": 0, "ALGO": 1, "PRESETS": 2, "K1": 3, "K2": 4, "K3": 5, "K4": 6}
NAME = {"ALGO": "ALGORITHM", "K1": "KNOB 1", "K2": "KNOB 2", "K3": "KNOB 3", "K4": "KNOB 4"}
WHITE = [0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26]; BLACK = [1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25]


def build(so):
    src = "dsp/rbdrum dsp/drum909 dsp/drum808 dsp/bass303 dsp/rb303 dsp/fxbus dsp/master dsp/fxmem dsp/mixer dsp/fxslot dsp/fxins seq/sequencer seq/tb3po seq/arp seq/pattern seq/motion app/engine".split()
    subprocess.run(["clang", "-O2", "-ffp-contract=off", "-std=gnu99", "-w", "-shared", "-fPIC", "-DX0X_HOST", "-DX0X_WEB", "-I.", "-Ifirmware/src", "-Ifirmware/src/dsp", "-Ibuild/gen", "-o", so,
                    os.path.join(HERE, "sim.c")] + [f"firmware/src/{s}.c" for s in src] + ["-lm"], cwd=OPEN, check=True)


class Sim:
    def __init__(s, so):
        s.x = x = ctypes.CDLL(so)
        x.web_fb.restype = ctypes.POINTER(ctypes.c_uint16)
        x.web_out_l.restype = x.web_out_r.restype = ctypes.POINTER(ctypes.c_float)
        for f in ("t_state", "t_list", "t_ref"): getattr(x, f).restype = ctypes.c_char_p
        s.b = s.k = 0; s.frac = 0; s.peak = 0; s.touched = set()
        x.web_master(4096); x.web_boot(); s.run(300)
    def run(s, ms):
        s.frac += ms * 44.1
        while s.frac >= 1:
            n = min(1024, int(s.frac)); s.x.web_render(n); s.frac -= n
            s.peak = max(s.peak, float(np.abs(np.ctypeslib.as_array(s.x.web_out_l(), (n,))).max()))
    def set(s, c, on):
        if c in BTN: s.b = s.b | 1 << BTN[c] if on else s.b & ~(1 << BTN[c]); s.x.web_buttons(s.b)
        else:
            i = (WHITE if c[0] == "w" else BLACK)[int(c[1:]) - 1]; s.k = s.k | 1 << i if on else s.k & ~(1 << i); s.x.web_keys(s.k)
        s.run(60)
    def tap(s, c, ms=60): s.set(c, 1); s.run(max(0, ms - 60)); s.set(c, 0)
    def turn(s, e, n, gap=130):
        if e[0] == "K": s.touched.add(s.x.t_ref(int(e[1]) - 1).decode())
        if e == "ALGO": s.touched.add(s.x.t_ref(-1).decode())
        for _ in range(abs(n)): s.x.web_enc(ENC[e], 1 if n > 0 else -1); s.run(gap)
    def st(s): return json.loads(s.x.t_state().decode())
    def rows(s):
        out = []
        for l in s.x.t_list().decode().splitlines():
            m = re.match(r"(\d+) (.*) = (.*?)\s+\((\S+)\)$", l)
            if m: out.append((int(m[1]), m[2], m[3].strip(), m[4]))
        return out
    def frame(s):
        a = np.ctypeslib.as_array(s.x.web_fb(), (57600,)).byteswap(); r, g, b = a >> 11, a >> 5 & 63, a & 31
        return np.stack([r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2], 1).astype(np.uint8).reshape(240, 240, 3)


def nice(c):
    if c[0] in "wb" and c[1:].isdigit(): return ("white key " if c[0] == "w" else "black key ") + c[1:]
    return NAME.get(c, c)
def keys(cs):
    if len(cs) == 1: return nice(cs[0])
    if len({c[0] for c in cs}) == 1:
        n = [c[1:] for c in cs]; return ("white" if cs[0][0] == "w" else "black") + " keys " + ", ".join(n[:-1]) + " and " + n[-1]
    return ", ".join(nice(c) for c in cs[:-1]) + " and " + nice(cs[-1])
clicks = lambda n: "1 click" if n == 1 else f"{n} clicks"


class Player:
    def __init__(p, sim): p.s = sim; p.shot = None
    def value(p, e):
        st = p.s.st()
        if e == "ALGO": return st["row"][2].strip() if st["row"] else st["part"]
        if e == "SELECT" and st["iface"] in (5, 6) and st["view"] == st["home"]: return None
        return st["knobs"][int(e[1]) - 1][1].strip() if e[0] == "K" else None
    def label(p, e):
        st = p.s.st(); i = int(e[1]) - 1
        n = "" if st["view"] == st["live_"] or p.s.k and st["view"] in (st["seq_"],) else st["knobs"][i][0]
        return f"{nice(e)} ({n.upper()})" if n else nice(e)
    def sweep(p, e):
        s = p.s; was = p.value(e)
        s.turn(e, 9, 45); p.snap(); s.turn(e, -16, 45)
        for d in (1, -1):                               # back to the value it had, slowly
            for _ in range(140):
                if was is None or p.value(e) == was: return
                s.turn(e, d, 130)
        raise SystemExit(f"{e}: can't get back to {was}, at {p.value(e)}")
    def snap(p): p.shot = p.s.frame()
    def to(p, e, want, gap=130):
        """turn e until it says want; the way it went"""
        s = p.s; ok = lambda: (p.value(e) or "").upper().startswith(want.upper()) if not want.lstrip("-").isdigit() else (p.value(e) or "").split(" ")[0] == want
        start = p.value(e)
        for d in (1, -1):
            for n in range(260):
                if ok(): return d, n
                a = p.value(e); s.turn(e, d, gap)
                if p.value(e) == a and n > 3:
                    s.turn(e, d, gap)
                    if p.value(e) == a: break
            else: pass
        raise SystemExit(f"{e} never says {want} (from {start}, now {p.value(e)}; {s.st()['title']})")
    def row(p, want):
        s = p.s; rs = s.rows(); hit = [r for r in rs if r[1].upper() == want.upper()]
        if not hit: raise SystemExit(f"no row {want} in {[r[1] for r in rs]}")
        d = 1 if hit[0][0] > s.st()["row"][0] else -1
        while s.st()["row"][0] != hit[0][0]: s.turn("SELECT", d, 60)
        return d
    # one turn, played; its words and the controls to light
    def turnstep(p, t, held=False):
        s = p.s
        m = re.match(r"(SELECT|ALGO|PRESETS|K[1-4*]|MASTER)(<>|>>|<<|>\d+|<\d+|=.+|@.+|:.+)$", t)
        if not m: return None
        e, a = m[1], m[2]
        if e == "MASTER": return "turn MASTER both ways, then back to a comfortable level", ["MASTER"]
        if e == "K*":
            ks = [f"K{i+1}" for i, k in enumerate(s.st()["knobs"]) if k[0]]
            names = [p.label(k) for k in ks]; pics = []
            for k in ks: p.sweep(k); pics.append(p.shot)
            p.shot = pics[0]
            if len(ks) == 1: return f"turn {names[0]} both ways, then back to about where it was", ks
            return "one at a time, turn " + ", ".join(names[:-1]) + " and " + names[-1] + " both ways, then back to about where they were", ks
        n = nice(e) if e[0] != "K" else p.label(e)
        if a == "<>":
            if e == "SELECT": s.turn(e, 9, 60); p.snap(); s.turn(e, -9, 60)
            else: p.sweep(e)
            return f"turn {n} both ways" + (", then back to about where it was" if not held else ""), [e]
        if a in (">>", "<<"):
            s.turn(e, 60 if a == ">>" else -60, 20); return f"turn {n} all the way to the {'right' if a == '>>' else 'left'}", [e]
        if a[0] in "<>":
            k = int(a[1:]); s.turn(e, k if a[0] == ">" else -k); return f"turn {n} by {clicks(k) if k < 4 else 'about ' + clicks(k)} to the {'right' if a[0] == '>' else 'left'}", [e]
        want = a[1:]
        if a[0] == "@":
            cur = s.st()["page"]
            for d in (1, -1):
                k = 0
                for _ in range(16):
                    if s.st()["title"].startswith(want): break
                    s.turn(e, d); k += 1
                if s.st()["title"].startswith(want): break
            else: raise SystemExit(f"no page {want}, at {s.st()['title']}")
            k = s.st()["page"] - cur
            if k == 0: return None if False else ("check that the screen is on " + want, [e])
            return f"turn SELECT {clicks(abs(k))} to the {'right' if k > 0 else 'left'}, to the page {want}", [e]
        if a[0] == ":":
            d = p.row(want); return f"turn SELECT to the {'right' if d > 0 else 'left'} until {want.upper()} is lit", [e]
        if e == "SELECT" and s.st()["bpm"] and s.b & 1 << BTN["HOME"]:
            while abs(s.st()["bpm"] - float(want)) > .4: s.turn(e, 1 if s.st()["bpm"] < float(want) else -1, 200)
            return f"turn SELECT until the tempo is {want}", [e]
        if e == "SELECT":                                 # STAGE's filter
            for d in (1, -1):
                for _ in range(200):
                    if filt(s).startswith(want): break
                    s.turn(e, d, 130)
                if filt(s).startswith(want): break
            else: raise SystemExit("filter: " + filt(s))
            n = 0
            while filt(s).startswith(want) and n < 40: s.turn(e, d, 130); n += 1      # to the middle of the open stretch
            for _ in range((n + 1) // 2): s.turn(e, -d, 130)
            return "turn SELECT back until the yellow line is flat", [e]
        isp = e == "ALGO" and not s.st()["row"]
        before = p.value(e); d, k = p.to(e, want)
        if k == 0: return f"make sure {'the part is' if isp else n + ' is at'} {want.upper()}", [e]
        full = p.value(e).upper()
        w = f"turn {n} {clicks(k)} to the {'right' if d > 0 else 'left'}, to {want.upper()}" if isp or k < 4 else f"turn {n} to the {'right' if d > 0 else 'left'} until it says {full}"
        if k < 4 and not isp: w = f"turn {n} to the {'right' if d > 0 else 'left'} until it says {full}"
        return w, [e]
    def rowsweep(p, a, b):
        s = p.s; rs = s.rows(); i0 = next(i for i, r in enumerate(rs) if r[1].upper() == a.upper()); i1 = next(i for i, r in enumerate(rs) if r[1].upper() == b.upper() and i >= i0)
        p.row(a); pics = []
        for i in range(i0, i1 + 1):
            while s.st()["row"][0] != rs[i][0]: s.turn("SELECT", 1, 60)
            assert s.st()["row"][1] == rs[i][1], (s.st()["row"], rs[i])
            p.sweep("ALGO"); pics.append(p.shot)
        p.shot = pics[0]
        return [r[1].upper() for r in rs[i0:i1 + 1]]
    def step(p, t):
        """-> dict(say, lit, hold, rows?, img)"""
        s = p.s; p.shot = None; o = {}
        if isinstance(t, dict): return {"say": t["note"], "lit": [x for x in t["lit"].split(",") if x], "note": 1}
        if t.startswith("LISTEN"):
            n = float(t.split()[1]); s.run(n * 1000); p.snap(); return {"say": ("Look and listen" if n < 2 else "Listen" if s.st()["playing"] else "Wait") + f" for {'a moment' if n < 2 else 'about %d seconds' % round(n)}", "lit": [], "listen": 1, "shot": p.shot}
        if t.startswith("ROWS:"):
            a, b = t[5:].split(".."); r = p.rowsweep(a, b)
            return {"say": f"For each row from {r[0]} to {r[-1]}: turn ALGORITHM both ways and back to its old value, then turn SELECT 1 click to the right", "lit": ["ALGO", "SELECT"], "rows": r, "shot": p.shot}
        if t.startswith("MODELROWS:"):
            c = t[-1] + " "; rs = [r[1] for r in s.rows()]; i = rs.index(c + "LEVEL"); r = p.rowsweep(rs[i], rs[i + 4])
            return {"say": "For each of the next five rows: turn SELECT 1 click to the right, then turn ALGORITHM both ways and back", "lit": ["SELECT", "ALGO"], "rows": r, "shot": p.shot}
        if t == "INSERT":
            ks = [k for k in ("K2", "K3", "K4") if s.st()["knobs"][int(k[1]) - 1][0]]; r = [s.st()["knobs"][int(k[1]) - 1][0] for k in ks]; ti = s.st()["title"]
            for k in ks: p.sweep(k)
            shot = p.shot; s.turn("SELECT", 1); say = "One at a time, turn " + ", ".join(nice(k) for k in ks[:-1]) + " and " + nice(ks[-1]) + " both ways, then back"
            if s.st()["title"] == ti:
                k2 = [f"K{i+1}" for i, k in enumerate(s.st()["knobs"]) if k[0]]; r += [s.st()["knobs"][int(k[1]) - 1][0] for k in k2]
                for k in k2: p.sweep(k)
                say += ". Turn SELECT 1 click to the right and do the same with " + " and ".join(nice(k) for k in k2) + ", then SELECT 1 click back"
            s.turn("SELECT", -1); assert s.st()["title"] == ti, (ti, s.st()["title"])
            return {"say": say, "lit": ks + ["SELECT"], "rows": [x.replace("I1 ", "") for x in r], "shot": shot}
        # a chord, or a single action
        rep = re.match(r"(.+)\*(\d+)$", t) if not t.startswith("K*") else None
        n = 1
        if rep and not rep[1].endswith("K"): t, n = rep[1], int(rep[2])
        parts = re.split(r"(?<!OCT)\+(?=[A-Zwb(])", t); lit = []; hold = []; words = []; secs = 0
        s.run(350)
        for i, q in enumerate(parts):
            last = i == len(parts) - 1
            if q[0] == "(":
                c = q[1:-1]; s.tap(c); lit.append(c); words.append("press " + nice(c)); continue
            tw = p.turnstep(q, bool(hold))
            if tw: words.append(tw[0]); lit += tw[1]; s.run(120); p.shot = p.shot if p.shot is not None and ("<>" in q) else s.frame(); continue
            m = re.match(r"(.+?)~([\d.]+)$", q)
            if m: q, secs = m[1], float(m[2])
            cs = q.split(",")
            nextis = parts[i + 1] if not last else ""
            for c in cs: lit.append(c) if c not in lit else None
            if not last:                                                # held for what follows
                s.set(q, 1); hold.append(q)
                s.run(250 if q in ("SAVE", "w5") else 100)
                if secs: s.run(secs * 1000 * .5)
                continue
            if secs:
                for c in cs: s.set(c, 1)
                s.run(secs * 1000); p.snap()
                for c in cs: s.set(c, 0)
                words.append(("hold " if True else "") + keys(cs) + " for " + ("a moment" if secs < 1 else "about %s seconds" % (round(secs) if secs >= 1.6 else "one and a half") ))
                if secs == 1 or 1 <= secs < 1.4: words[-1] = "hold " + keys(cs) + " for a good second"
            elif n > 1:
                for _ in range(n):
                    s.tap(q, 70); s.run(420 if q == "SEQ" else 90 if q[0] in "wb" else 200)
                words.append(f"press {nice(q)} " + ("twice" + (" quickly" if q[0] in "wb" else "") if n == 2 else f"{n} times" + (", in a steady rhythm" if q == "SEQ" else "")))
            else:
                for c in cs:
                    s.set(c, 1)
                    if hold: s.run(120); p.snap()
                    s.set(c, 0)
                    if len(cs) > 1: s.run(150)
                words.append("press " + keys(cs))
        if hold and secs and parts[-1] and "~" not in parts[-1]: s.run(secs * 500); p.snap()
        if hold and p.shot is None: p.snap()
        during = p.shot is not None and (hold or secs)
        for h in reversed(hold): s.set(h, 0)
        s.run(250)
        if during and len(hold) == 1 and hold[0] in ("SEL", "ENV", "SAVE", "HOME", "LFO", "GLO") and parts[-1] not in ("SAVE", "FX") and not any(ch in parts[-1] for ch in "<>=~"): p.snap()
        if p.shot is None: p.snap()
        if hold:
            h = [nice(x) for x in hold]; w = " and ".join(words)
            if secs and "~" not in parts[-1]: w += f", for about {round(secs)} seconds"
            say = f"Hold {' and '.join(h)}" + (", then " if len(words) > 1 or len(h) > 1 else " and ") + w
            # what is pressed while the first is held keeps its place in the sentence
            if any(q[0] == "(" for q in parts): say = say
        else: say = " and ".join(words)
        say = say[0].upper() + say[1:]
        return {"say": say, "lit": list(dict.fromkeys(x for x in lit)), "hold": hold, "shot": p.shot}


def filt(s):
    s.x.t_filter.restype = ctypes.c_char_p; return s.x.t_filter().decode()


def main():
    out = sys.argv[1]; os.makedirs(out, exist_ok=True); so = os.path.join(out, "sim.so"); build(so)
    sim = Sim(so); p = Player(sim); guide = []; log = open(os.path.join(out, "log.txt"), "w"); every = set()
    for si, sec in enumerate(cards.SECTIONS):
        shots = []; cs = []
        def keep(f):
            if shots and (shots[-1] == f).all(): return len(shots) - 1
            shots.append(f); return len(shots) - 1
        for c in sec["cards"]:
            if c["pre"]: p.step(c["pre"]); sim.run(1200)
            sim.run(1100); st = sim.st(); start = keep(sim.frame())
            o = {"id": c["id"], "title": c["title"], "expect": c["expect"], "warn": c["warn"], "start": start,
                 "at": [st["view"], st["part"], st["title"], st["ov"], st["playing"], st["iface"]], "steps": []}
            log.write(f"\n== {c['id']}: {c['title']}  [{st['view']} {st['part']} {st['title']} play {st['playing']} rec {st['rec']} mute {st['mute']} solo {st['solo']}]\n")
            for t in c["steps"]:
                try: d = p.step(t)
                except (SystemExit, AssertionError, StopIteration, ValueError, KeyError, IndexError) as e: print("FAIL", c["id"], t, repr(e)); raise SystemExit(1)
                shot = d.pop("shot", None)
                if shot is not None: d["img"] = keep(shot)
                q = sim.st(); every |= {(r[3], c['id'], r[1]) for r in sim.rows()}
                log.write(f"   {str(t)[:60]:28} {d['say'][:150]}   -> {q['view']} {q['part']} {q['title']}{q['page']} ov{q['ov']} p{q['playing']} r{q['rec']} m{q['mute']} s{q['solo']} {q['ppat']} {q['row'] or q['knobs'][:2]}\n")
                o["steps"].append(d)
            cs.append(o)
        n = len(shots); cols = 6
        sheet = Image.new("RGB", (cols * 240, -(-n // cols) * 240))
        for i, f in enumerate(shots): sheet.paste(Image.fromarray(f), (i % cols * 240, i // cols * 240))
        sheet.quantize(256, dither=0).save(os.path.join(out, f"{si:02d}.png")) if len(sheet.getcolors(1 << 24) or []) <= 256 else sheet.save(os.path.join(out, f"{si:02d}.png"))
        guide.append({"name": sec["name"], "colour": sec["colour"], "sheet": f"{si:02d}.png", "n": n, "cards": cs})
        print(sec["name"], len(cs), "cards", n, "screens", flush=True)
    json.dump(guide, open(os.path.join(out, "guide.json"), "w"), separators=(",", ":"))
    print(sum(len(s["cards"]) for s in guide), "cards; peak", round(sim.peak, 2)); json.dump(sorted(sim.touched), open(os.path.join(out, "touched.json"), "w")); json.dump(sorted({k: (n, i) for k, i, n in every}.items()), open(os.path.join(out, "listed.json"), "w"))


if __name__ == "__main__": main()
