# SPDX-License-Identifier: GPL-3.0-only
"""cmp.py A.wav B.wav: the largest difference between two 16-bit recordings (only what Python brings: GitHub's builders have no numpy)"""
import sys
from array import array

x, y = (array("h", open(f, "rb").read()[44:]) for f in sys.argv[1:3])
d = [abs(a - b) for a, b in zip(x, y)] if x != y else []
if not x or len(x) != len(y):
    print(len(x), len(y), "samples: not the same length")
else:
    print(len(x), len(y), "peak", max(map(abs, x)), "diff max", max(d, default=0), "count", sum(1 for v in d if v),
          "first", next((i for i, v in enumerate(d) if v), None))
