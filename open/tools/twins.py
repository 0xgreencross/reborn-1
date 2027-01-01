#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""One copy instead of several: the same small function (fastmath.h's, pi32_*.h's) made in several units is one function to the caller.

  twins.py HOT.json OUT_DIR UNIT.s ...      (UNIT.s stays; OUT_DIR/UNIT.s has the shared calls)

This linker can't fold equal functions, so it is done in the assembler's text: functions whose instructions are the same to the
letter (labels' numbers aside, the calls in them going to functions that are the same too) are one family. One of a family gets a
second, global name, and every plain call to any of them goes there. The rest nobody calls any more: the linker's --gc-sections
drops them. Nothing in any function changes but where its calls go. An address that is taken stays as it was.
HOT.json (null: only make the text readable to the assembler): {unit: [functions kept in RAM]}: such a one is preferred, but not by x0x (safe mode runs without them). x0x's own there,
and what lies in other sections (.ram_text, .c1_text: runs while the flash is off), are left as they are."""
import hashlib
import json
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from resched import readable  # noqa: E402

HEAD = re.compile(r"^\t\.section\t(\.text\.[\w.]+),.*$", re.M)
CALL = re.compile(r"^(.*?\bcall )([A-Za-z_]\w*)(\s*(?:;.*|#.*)?)$", re.M)


def functions(text):
    """name -> its text, for what has a section of its own"""
    out, marks = {}, [m for m in re.finditer(r"^\t\.(?:section\t.*|text|data|bss)$", text, re.M)]
    for i, m in enumerate(marks):
        h = HEAD.match(m.group(0))
        if not h:
            continue
        name = h.group(1)[6:]
        part = text[m.end():marks[i + 1].start() if i + 1 < len(marks) else len(text)]
        a, z = re.search(rf"^{re.escape(name)}:.*$", part, re.M), re.search(rf"^\t\.size\t{re.escape(name)},", part, re.M)
        if a and z and len(re.findall(r"^[A-Za-z_]\w*:", part[a.start():z.start()], re.M)) == 1:
            out[name] = part[a.end():z.start()]
    return out


def constants(text):
    """name -> a word for what it holds, for what is constant and named in this unit only"""
    out, part = {}, re.split(r"^(\t\.(?:section\t.*|text|data|bss))$", text, flags=re.M)
    for head, t in zip(part[1::2], part[2::2]):
        if not re.match(r"\t\.section\t\.rodata", head):
            continue
        for m in re.finditer(r"^((?:\.L)?[\w.$]+):[^\n]*\n(.*?)^\t\.size\t", t, re.M | re.S):
            what = re.sub(r"[ \t]*;.*$", "", m[2], flags=re.M)
            if not re.search(r"^\t\.(?:long|short|word|quad)\t.*[A-Za-z_.]\w*[A-Za-z_]", what, re.M):     # (addresses in it: no)
                out[m[1]] = "=" + hashlib.sha256(what.encode()).hexdigest()
    return out


def plain(body, unit, local, const):
    """the text without what only numbers it; a name of the unit's own (functions, variables) says which unit it's from, a
    constant of its own what it holds"""
    body = re.sub(r"[ \t]*;.*$", "", body, flags=re.M)
    seen = {}
    for x in re.findall(r"^(\.\w+):", body, re.M):
        seen[x] = f"@{len(seen)}"
    body = re.sub(r"\.\w+", lambda m: seen.get(m.group(0), m.group(0)), body)
    body = re.sub(r"\.L[\w.$]+", lambda m: seen.get(m.group(0)) or const.get(m.group(0)) or f"{unit}!{m.group(0)}", body)
    return re.sub(r"(?<![\w.!@=])[A-Za-z_]\w*", lambda m: m.group(0) if m.group(0) not in local else const.get(m.group(0)) or f"{unit}!{m.group(0)}", body)


# what the assembler reads as something else than a name
REGISTER = re.compile(r"^(?:r\d+|sr\d+|pc|sp|ssp|usp|rets|ret[iexs]|psr|icfg|cnum|macc[lh]|rep|if[sf]?|else|goto|call|cli|sti|idle|nop|dummy)$", re.I)


def main():
    hot, out, files = json.loads(Path(sys.argv[1]).read_text()), Path(sys.argv[2]), [Path(x) for x in sys.argv[3:]]
    text = {f.stem: "\n".join(readable(f.read_text().split("\n"))) for f in files}
    for u, t in text.items():
        bad = {n for n in re.findall(r"^([A-Za-z_]\w*):", t, re.M) + re.findall(r"^\t\.(?:local|lcomm|comm|type|globl)\t(\w+)", t, re.M) if REGISTER.match(n)}
        if bad:
            sys.exit(f"twins.py: {u} has names the assembler takes for registers or instructions: {sorted(bad)}")
    body, glob = {}, {}
    for u, t in text.items() if hot is not None else ():
        glob[u] = set(re.findall(r"^\t\.(?:globl|global|weak)\t(\w+)", t, re.M))
        names = set(re.findall(r"^([A-Za-z_]\w*):", t, re.M)) | set(re.findall(r"^\t\.(?:local|lcomm)\t(\w+)", t, re.M))
        const = constants(t)
        for f, b in functions(t).items():
            if u == "x0x" and f in hot.get(u, []):     # (runs while the flash is off: its calls and its place stay)
                continue
            body[u, f] = plain(b, u, names - glob[u], const)
    # families, from the finest to what holds: two are the same when their texts are, calls to the same family counting as the same
    kin = {k: k for k in body}
    while True:
        def key(k):
            return re.sub(r"\bcall (\w+)!(\w+)", lambda m: "call " + "%".join(kin.get((m[1], m[2]), (m[1], m[2]))), body[k])
        first, new = {}, {}
        for k in body:
            new[k] = first.setdefault(key(k), k)
        if new == kin:
            break
        kin = new
    fam = {}
    for k, r in kin.items():
        fam.setdefault(r, []).append(k)
    fam = {r: m for r, m in fam.items() if len(m) > 1}
    goes, label = {}, {}
    for r, m in fam.items():
        warm = [k for k in m if k[1] in hot.get(k[0], [])]
        cold = [k for k in m if k not in warm]
        for k in m:
            to = (warm[0] if warm and k[0] != "x0x" else k if not cold or k[0] == "x0x" and warm else cold[0])
            goes[k] = to
            label[to] = "one_" + to[1]
    if len(set(label.values())) != len(label):
        n = {}
        for k in label:
            n[label[k]] = n.get(label[k], 0) + 1
            label[k] += f"_{n[label[k]]}" if n[label[k]] > 1 else ""
    out.mkdir(parents=True, exist_ok=True)
    calls = 0
    for u, t in text.items():
        def turn(m):
            nonlocal calls
            to = goes.get((u, m[2]))
            if not to or to == (u, m[2]):
                return m[0]
            calls += 1
            return m[1] + label[to] + m[3]
        for f, b in functions(t).items():
            if (u, f) in body:
                assert t.count(b) == 1, (u, f)
                t = t.replace(b, CALL.sub(turn, b))
        for (v, f), l in label.items():
            if v == u:
                t, n = re.subn(rf"^{re.escape(f)}:", f"\t.globl\t{l}\n{l}:\n{f}:", t, flags=re.M)
                assert n == 1, (u, f)
        (out / f"{u}.s").write_text(t)
    (out / "kept.txt").write_text("".join(f"{k[0]}:{k[1]} {v[0]}:{v[1]}\n" for k, v in sorted(goes.items())))
    print(f"twins: {len(fam)} families, {calls} calls to one copy: " + ", ".join(sorted(f"{m[0][1]} {len(m)}" for m in fam.values())))


main()
