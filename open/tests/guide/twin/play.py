#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Plays the guided bug test's script (trace.py) on a real FM-1 over USB, at the script's own times, and writes down everything it
answers; records its 10 USB channels meanwhile (rec.py). The panel is worked with the rack protocol's PANEL command.
    twin/play.py SCRIPT.json OUT_DIR [--port "X0X FM-1"] [--from MS] [--until MS] [--no-audio]
    twin/play.py SCRIPT.json OUT_DIR --sim SIM.so [--store BACKUP.x0b]   the same on the simulator, without waiting: a rehearsal
Writes OUT_DIR/log.jsonl: ["seg", script ms, time.monotonic] at each start, [script ms, [message bytes]] for each answer, ["end", ...]"""
import argparse, json, os, subprocess, sys, threading, time
HERE = os.path.dirname(os.path.abspath(__file__)); HEAD = [0x7D, 0x46, 0x4C]; READER = [0x7D, 0x53, 0x52, 1]


class Device:
    def __init__(s, a, log): s.a, s.log, s.rec, s.seg = a, log, None, 0; s.lock = threading.Lock(); s.i = None
    def write(s, e):
        with s.lock: s.log.write(json.dumps(e, separators=(",", ":")) + "\n"); s.log.flush()
    def heard(s, m):
        t = round((time.monotonic() - s.t0) * 1000)
        s.last = time.monotonic(); s.write([t, list(m.data) if m.type == "sysex" else ["midi", *m.bytes()]])
        if m.type == "sysex" and list(m.data[:4]) == HEAD + [40]: s.hello = 1
    def port(s, secs):
        import mido
        end = time.monotonic() + secs
        while time.monotonic() < end:
            n = [p for p in mido.get_input_names() if s.a.port.lower() in p.lower() or "reborn-1" in p.lower()]
            if n and [p for p in mido.get_output_names() if p == n[0]]: return n[0]
            time.sleep(.25)
        raise SystemExit("the FM-1 is not on USB")
    def start(s, t):
        """(again) connected: its answer to HELLO, the recorder, then the clock starts at script time t"""
        import mido
        n = s.port(60); s.t0 = time.monotonic() - t / 1000; s.hello = 0; s.i = mido.open_input(n, callback=s.heard); s.o = mido.open_output(n); end = time.monotonic() + 30
        while not s.hello:
            if time.monotonic() > end: raise SystemExit("the FM-1 does not answer")
            s.send(HEAD + [40, 1]); time.sleep(.5)
        if not s.a.no_audio:
            f = os.path.join(s.a.out, f"seg{s.seg}"); s.rec = subprocess.Popen([sys.executable, os.path.join(HERE, "rec.py"), f], stdout=subprocess.PIPE, text=True); w = s.rec.stdout.readline()
            if "STARTED" not in w: raise SystemExit("no recording: " + w)
            for _ in range(5): time.sleep(.5); s.send(READER)
        s.seg += 1; s.send(READER); time.sleep(.5); s.t0 = time.monotonic() - t / 1000; s.write(["seg", t, time.monotonic()])
    def stop(s):
        s.write(["end", round((time.monotonic() - s.t0) * 1000), time.monotonic()])
        if s.rec: open(os.path.join(s.a.out, f"seg{s.seg - 1}.stop"), "w").close(); s.rec.wait(30); s.rec = None
        s.i.close(); s.o.close()
    def send(s, b):
        import mido
        s.o.send(mido.Message.from_bytes(b[1:]) if b[0] == "midi" else mido.Message("sysex", data=b))
    def until(s, t):
        d = s.t0 + t / 1000 - time.monotonic()
        if d > 0: time.sleep(d)
        if time.monotonic() - s.last > 20: raise SystemExit("the FM-1 stopped answering at " + str(t))
    def restart(s, t): s.send(HEAD + [62, 127, 82]); time.sleep(.3); s.stop(); time.sleep(5); s.start(t + 3500); return 3500


class Sim:
    def __init__(s, a, log):
        sys.path.insert(0, HERE); import trace; s.log = log; s.x = trace.Twin(a.sim, trace.objs_of(a.store) if a.store else None); s.n = 0
    def start(s, t): s.log.write(json.dumps(["seg", t, 0]) + "\n")
    def stop(s): s.flush(); import numpy as np; np.save(os.path.join(os.path.dirname(s.log.name), "env.npy"), np.array(s.x.env, "float32"))
    def flush(s):
        x = s.x.x; s.x.hear(); b = bytes(x.web_rack_buf()[:x.web_rack_len()]); x.web_rack_clear(); s.x.log += [[s.x.ms(), list(f[:-1])] for f in b.split(b"\xf0")[1:]]
        for e in s.x.log[s.n:]: s.log.write(json.dumps(e, separators=(",", ":")) + "\n")
        s.n = len(s.x.log)
    def until(s, t):
        d = t - s.x.t / 44.1; s.x.beat = s.x.t
        if d > 0: s.x.run(d)
        s.flush()
    def send(s, b):
        if b[0] == "midi": s.x.x.t_midi(*(b[1:] + [0, 0])[:3])
        elif b[1] == 0x53: s.x.sysex(b)
        else: s.x.rack(*b[3:], ms=0); s.x.x.web_rack_clear()
    def restart(s, t): s.x.restart(); return 3500


def main():
    p = argparse.ArgumentParser(); p.add_argument("script"); p.add_argument("out"); p.add_argument("--port", default="X0X FM-1"); p.add_argument("--sim"); p.add_argument("--store")
    p.add_argument("--from", type=int, default=0, dest="first"); p.add_argument("--until", type=int, default=1 << 60); p.add_argument("--no-audio", action="store_true"); a = p.parse_args()
    os.makedirs(a.out, exist_ok=True); ev = [e for e in json.load(open(a.script)) if a.first <= e[0] < a.until]
    with open(os.path.join(a.out, "log.jsonl"), "w") as log:
        d = (Sim if a.sim else Device)(a, log); d.last = time.monotonic(); d.start(max(0, ev[0][0] - 500)); skip = 0; prev = 0; said = 0
        try:
            for t, b in ev:
                if t < skip: continue                               # (the time a restart takes: the reader's own HELLO in it)
                d.until(t)
                if b == "restart": skip = t + d.restart(t); d.last = time.monotonic(); continue
                if not a.sim and (g := prev + .005 - time.monotonic()) > 0: time.sleep(g)     # one message a turn of its main loop
                d.send(b); prev = time.monotonic()
                if t - said > 60000: said = t; print(round(t / 60000, 1), "min", flush=True)
            d.until(ev[-1][0] + 2000)
        finally: d.stop()
    print("DONE", flush=True)


if __name__ == "__main__": main()
