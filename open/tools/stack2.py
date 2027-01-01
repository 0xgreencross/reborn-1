#!/usr/bin/env python3
"""How deep the second core's stack can go in a build: every path from its main loop, counted in the
finished code (after the compiler and tools/resched.py), not in the source.

    stack2.py LISTING [--src firmware] [--min BYTES] [--paths]        (build.py runs it on every build)

Each function's depth is followed along its jumps, so what a call adds is counted from the depth at that
call, and a function's last jump into another one from where its own frame is already gone. Calls through a
pointer that aren't X0X_RAM_CALL's are named in POINTERS, and one that isn't there is an error. The listing has
to be objdump's with -mcpu=r3: without it the float instructions are misread, and what follows them too.
Exits 1 when less than --min (300) of the 2560 bytes above the guard are left."""
import re
import sys
from pathlib import Path

SIZE, GUARD = 2816, 256                 # FM1_C1_STACK_WORDS, and what must never be touched
ROOT = "fm1_c1_main"
POINTERS = {"half_run": ("plate_ticks", "spring_ticks", "fdn_half")}    # besides X0X_RAM_CALL's f_ram, which names f
sys.setrecursionlimit(10000)


def regs(t):
    n = 0
    for x in t.split(","):
        m = re.match(r"\s*r(\d+)\s*-\s*r(\d+)\s*$", x)
        n += abs(int(m[1]) - int(m[2])) + 1 if m else 1
    return 4 * n


def load(lines):
    funcs, order, cur = {}, [], None
    for l in lines:
        m = re.match(r"^([A-Za-z_][\w.$]*):\s*$", l)
        if m:
            cur = (m[1], [])
            order.append(cur)
            continue
        m = re.match(r"^\s*([0-9a-f]{6,8}):\s+((?:[0-9a-f]{2} )+)\s*\t(.*)$", l)
        if m and cur:
            cur[1].append((int(m[1], 16), re.sub(r"\s*#.*$", "", m[3]).strip()))
    for n, ins in order:                # two files can each have a static function of the same name
        k = 1
        while ins and n in funcs:
            k += 1
            n = f"{n.split('@')[0]}@{k}"
        if ins:
            funcs[n] = ins
    return funcs


class Count:
    def __init__(self, lines):
        self.f = load(lines)
        self.at = {}
        for n, ins in self.f.items():
            self.at.setdefault(ins[0][0], n)
        self.memo, self.bad = {}, []

    def callees(self, n):
        """[(depth at the call, callee)], own deepest"""
        code = self.f[n]
        ptr = list(POINTERS.get(n.split("@")[0], ()))
        for _, t in code:
            ptr += re.findall(r"<([a-z]\w+)_ram : ", t)
        ptr = [x for x in self.f if x.split("@")[0] in ptr] if all(p in self.f for p in ptr) else []
        idx = {a: k for k, (a, _) in enumerate(code)}
        depth, body = {}, 0
        out, own = [], 0
        work = [(0, 0)]
        while True:
            while work:
                k, d = work.pop()
                while k < len(code):
                    if k in depth and depth[k] >= d:
                        break
                    depth[k] = d
                    t = code[k][1]
                    m = re.search(r"\bsp \+= (-?\d+)", t)
                    if m:
                        d -= int(m[1])
                    m = re.search(r"\[--sp\] = \{(.*)\}", t)
                    if m:
                        d += regs(m[1])
                    elif "[--sp] = " in t:
                        d += 4
                    m = re.search(r"\{(.*)\} = \[sp\+\+\]", t)
                    back = "pc = [sp++]" in t or (m and re.search(r"\bpc\b", m[1]))
                    if m and not back:
                        d -= regs(m[1])
                    elif "= [sp++]" in t and not back:
                        d -= 4
                    own = max(own, d)
                    body = max(body, d)
                    if d > 4096 or d < 0:
                        self.bad.append(f"{n}: the depth can't be followed at {code[k][0]:x}")
                        return out, own
                    cond = bool(re.search(r"\bifs? \(", t))
                    if re.search(r"\bcall r\d+", t) or re.search(r"\bgoto r\d+", t):
                        if not ptr:
                            self.bad.append(f"{n}: a call through a pointer at {code[k][0]:x}: {t}")
                        out += [(d, x) for x in ptr]
                        if "goto r" in t and not cond:
                            break
                    elif re.search(r"\bcall\b", t):
                        m = re.search(r": ([0-9a-f]+) >", t)
                        r = re.search(r"\bcall (-?\d+)\s*$", t)
                        to = self.at.get(int(m[1], 16) if m else code[k + 1][0] + int(r[1]) if r and k + 1 < len(code) else -1)
                        if to is None:
                            self.bad.append(f"{n}: a call to no function's start at {code[k][0]:x}: {t}")
                        else:
                            out.append((d, to))
                    elif re.search(r"\bgoto\b", t):
                        m = re.search(r": ([0-9a-f]+) >", t)
                        if not m:
                            m = re.search(r"goto (-?\d+)", t)
                            a = code[k + 1][0] + int(m[1]) if m and k + 1 < len(code) else None
                        else:
                            a = int(m[1], 16)
                        if a in idx:
                            work.append((idx[a], d))
                        elif a in self.at:
                            out.append((d, self.at[a]))
                        else:
                            self.bad.append(f"{n}: a jump to no known place at {code[k][0]:x}: {t}")
                        if not cond:
                            break
                    elif (back or re.search(r"\brts\b", t)) and not cond:
                        break
                    elif re.search(r"\btb[bh]\b", t):
                        break
                    k += 1
            left = next((k for k in range(len(code)) if k not in depth), None)
            if left is None:
                return out, own
            work = [(left, body)]       # behind a jump table: the whole frame, the worst it can be

    def deep(self, n, seen=()):
        if n in self.memo:
            return self.memo[n]
        if n in seen:
            self.bad.append(f"{n} calls itself")
            return 0, []
        if n not in self.f:
            self.bad.append(f"{n} isn't in the build")
            return 0, []
        calls, own = self.callees(n)
        best = (own, [(n, own)])
        for d, c in calls:
            x, p = self.deep(c, seen + (n,))
            if d + x > best[0]:
                best = (d + x, [(n, d)] + p)
        self.memo[n] = best
        return best


def jobs(src):
    """what the source hands to the second core"""
    text = "".join(p.read_text(errors="replace") for p in sorted(Path(src).rglob("*.[ch]")))
    return sorted(set(re.findall(r"\b(?:plat_cpu2_run|UA_SHARE)\((\w+),", text)) - {"fn"})


def check(listing, src, least=300):
    """(errors, note, the counter)"""
    c = Count(listing.splitlines())
    if "<unknown instruction>" in listing:
        c.bad.append("the listing misreads the float instructions (objdump without -mcpu=r3)")
    POINTERS[ROOT] = jobs(src)
    top, path = c.deep(ROOT)
    free = SIZE - GUARD - top
    way = " > ".join(f"{n} {d}" for n, d in path)
    bad = [f"second core's stack: {b}" for b in sorted(set(c.bad))]
    if free < least:
        bad.append(f"second core's stack: only {free} B free above the guard, {least} needed ({way})")
    return bad, f"second core's stack: {top} B at its deepest, {free} B free above the guard ({way})", c


def main():
    a = sys.argv[1:]
    least = int(a[a.index("--min") + 1]) if "--min" in a else 300
    src = a[a.index("--src") + 1] if "--src" in a else Path(__file__).resolve().parent.parent / "firmware"
    bad, note, c = check(Path(a[0]).read_text(errors="replace"), src, least)
    print("".join(f"  FAIL {b}\n" for b in bad) + f"       {note}")
    if "--paths" in a:
        for n in sorted(c.memo, key=lambda n: -c.memo[n][0]):
            print(f"{c.memo[n][0]:6} {n}: " + " > ".join(f"{x} {d}" for x, d in c.memo[n][1]))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
