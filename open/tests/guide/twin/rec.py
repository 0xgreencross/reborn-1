# SPDX-License-Identifier: GPL-3.0-only
"""rec.py FILE  the FM-1's 10 USB channels as int16 to FILE.raw, the computer's clock at every callback to FILE_marks.npy, until FILE.stop exists"""
import os, queue, sys, threading, time
import numpy as np, sounddevice as sd
f = sys.argv[1]; dev = next(k for k, d in enumerate(sd.query_devices()) if "ReBorn-1" in d["name"] and d["max_input_channels"] == 10); q = queue.Queue(); marks = []; bad = []; pos = 0
if os.path.exists(f + ".stop"): os.remove(f + ".stop")


def cb(d, n, t, s):
    global pos
    if s: bad.append((pos, str(s)))
    q.put(bytes(d)); pos += n; marks.append((pos, time.monotonic()))


def write():
    with open(f + ".raw", "wb") as o:
        while (b := q.get()) is not None: o.write(b)


th = threading.Thread(target=write); th.start()
with sd.InputStream(device=dev, channels=10, samplerate=44100, dtype="int16", blocksize=0, latency="high", callback=cb):
    while not marks: time.sleep(.001)
    print("STARTED", time.monotonic(), flush=True)
    while not os.path.exists(f + ".stop"): time.sleep(.05)
q.put(None); th.join(); np.save(f + "_marks.npy", np.array(marks)); print("DONE", pos, "xruns", bad or 0, flush=True); os.remove(f + ".stop")
