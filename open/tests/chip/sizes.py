"""sizes.py TREE TOOLCHAIN: the effects' memory of the PC build bigger by what its mixer takes more (64-bit pointers)"""
import re, subprocess, sys
t, tc = sys.argv[1:]
e = t + "/firmware/src/app/engine.c"
s = open(e).read()
f = t + "/firmware/src/app/size_.c"
open(f, "w").write(s + "\nchar szq[sizeof(mixer_mem_t)];\n")
I = ["-w", *("-I%s/%s" % (t, d) for d in ("firmware/src/app", "firmware/src", "firmware/src/dsp", "firmware/src/seq", "gen"))]
def sz(c):
    o = subprocess.run(c + I + ["-S", "-o", "-", f], capture_output=True, text=True)
    m = re.search(r"\.comm\s+szq,(\d+)|\.size\s+szq, (\d+)", o.stdout)
    if not m:
        raise SystemExit(o.stderr[:800])
    return int(m.group(1) or m.group(2)) + 7 & ~7
d = sz(["cc", "-DX0X_HOST", "-std=c99", "-D_DEFAULT_SOURCE"]) - sz([tc + "/pi32v2/bin/clang", "-target", "pi32v2", "-fno-builtin", "-I" + sys.path[0] + "/inc"])
n = s.replace("#define FX_AREA_BYTES (88200u * 2u)", "#define FX_AREA_BYTES (88200u * 2u + %du)" % d)
assert n != s
open(e, "w").write(n)
