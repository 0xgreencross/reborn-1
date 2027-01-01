# SPDX-License-Identifier: GPL-3.0-only
"""onename.py FILE.s ...: twins.py gives a shared function a second name at the same place; pi2c.py knows one name a function"""
import re
import sys
T = {f: open(f).read() for f in sys.argv[1:]}
glob = {n for t in T.values() for n in re.findall(r"^\t\.globl\t(\w+)", t, re.M) if not n.startswith("one_")}
for f in T:
    for one, n in re.findall(r"^(one_\w+):\n(\w+):", T[f], re.M):
        if n in glob:                                   # (known elsewhere: its own name stays)
            T[f] = T[f].replace(f"\t.globl\t{one}\n{one}:\n", "")
            T = {g: re.sub(rf"\b{one}\b", n, t) for g, t in T.items()}
        else:
            T[f] = re.sub(rf"(?<![\w.]){n}\b", one, T[f].replace(f"{one}:\n{n}:", f"{one}:"))
for f, t in T.items():
    open(f, "w").write(t)
