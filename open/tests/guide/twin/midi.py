#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Every MIDI controller number and note on every channel: which setting it moves, against the manual's table.   twin/midi.py SIM.so"""
import sys
import press
CH = {10: "909", 11: "808", 2: "303A", 3: "303B", 1: "MIX"}


def main():
    s = press.Hands(sys.argv[1]); s.boot(0, 0, "PART"); s.run(1000); a = s.snap(); size = {g: len(a[g]) for g in a}
    for ch in range(1, 17):
        got = {}
        for cc in range(128):
            def go():
                out = []
                for v in (0, 127, 40):
                    s.x.t_midi(0xB0 | ch - 1, cc, v); s.run(250); out.append(s.snap())
                return out
            r = press.forked(go); ch_ = sorted({(g, i) for q in r for g in q for i, (x, y) in enumerate(zip(a[g], q[g])) if x != y}); last = {(g, i): r[-1][g][i] for g, i in ch_}
            if ch_: got[cc] = " ".join(f"{g}{i}={last[(g, i)]}" for g, i in ch_)
        print("channel", ch, CH.get(ch, "-"), len(got), "CCs", got, flush=True)
    s.x.web_out_l
    for ch in range(1, 17):
        on = []
        for n in range(128):
            def go():
                s.run(200); s.peak = 0; s.x.t_midi(0x90 | ch - 1, n, 110); s.run(120); p = s.peak; s.x.t_midi(0x80 | ch - 1, n, 0); s.run(1500); s.peak = 0; s.run(100); return p, s.peak, [g for g, v in s.snap().items() if v != a[g]]
            p, q, d = press.forked(go)
            if p > .003 or d: on.append((n, round(p, 2), round(q, 3), *d))
        if on: print("channel", ch, CH.get(ch, "-"), "notes", len(on), [o[0] for o in on] if len(on) < 40 else f"{on[0][0]}..{on[-1][0]}", "still sounding 1.5 s later:", [o[0] for o in on if o[2] > .003], "changed:", [o for o in on if len(o) > 3][:5])


main()
