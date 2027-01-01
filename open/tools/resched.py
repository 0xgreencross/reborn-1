#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""After the compiler: the instructions of each straight stretch put in the best order for the AC79's core (pi32v2), the same
instructions on the same registers. A float sum takes two clocks, and a 16-bit load or store written beside it (#) none; what is
loaded can be used one instruction later, an address three. JieLi's compiler leaves much of that unused.

    resched.py FILE.s ...      each file is written again

Nothing moves over a label, a branch, a call, an if block, a rep loop or an instruction this file does not know, and no store
moves over a load or store that could meet it."""
import os, random, re, sys
from concurrent.futures import ProcessPoolExecutor

REG = re.compile(r'\br(\d+)\b')
TRIES = 60


def regs_of(s):
    return {int(x) for x in REG.findall(s)} | {int(x) for p in re.findall(r'\br(\d+)_r(\d+)\b', s) for x in p}


class Ins:
    __slots__ = ('text', 'd', 'u', 'ad', 'mem', 'cost', 'kind', 'a', 'b', 'bar', 'key')


FLT = re.compile(r'^r\d+ = r\d+ ([-+*/]) r\d+ \(f\)$')
ALU = [re.compile(x) for x in (
    r'^r\d+ = (-?\w+)$', r'^r\d+ = r\d+ (\+|-|&|\||\^|<<|>>|>>>) (r\d+|-?\w+)$', r'^r\d+ (\+|-|&|\||\^|<<|>>|>>>)= (r\d+|-?\w+)$',
    r'^r\d+ = [us]extra\(r\d+, p:\d+, l:\d+\)$', r'^r\d+ = [~-]r\d+$', r'^r\d+ = \w+ - r\d+$', r'^r\d+ = r\d+\.[bl]\d? \([us]\)$')]
MUL = [re.compile(x) for x in (r'^r\d+ = r\d+ \* (r\d+|-?\w+)$', r'^r\d+ \*= (r\d+|-?\w+)$', r'^r\d+ = [sfu](max|min)\(r\d+, (r\d+|-?\w+)\)$')]
CVT = re.compile(r'^r\d+ = (itof|utof|ftoi|ftou)\(r\d+\)( \(trunc\))?$')
INS = re.compile(r'^r\d+ <= insert\(r\d+, p:\d+, l:\d+\)$')
MEM = re.compile(r'^(?:(r\d+) = ([bh]?)\[([^\]]*)\]( \([us]\))?|([bh]?)\[([^\]]*)\] = (r\d+))$')
AD = re.compile(r'^(r\d+|sp)(?:\+(-?\w+))?$')
PIN = re.compile(r'^(r\d+)\+\+=(-?\w+)$')
IDX = re.compile(r'^(r\d+)\+(r\d+)(?:<<\d)?$')


def num(s):
    try:
        return int(s, 0)
    except ValueError:
        return None


def easy(v):
    v &= 0xffffffff
    return v < 32768 or v >= 0xffff8000 or any(v == (i << k) & 0xffffffff for k in range(24) for i in (v >> k,) if i < 256)


def parse(raw):
    """one line of the compiler's -> Ins; bar: it stays where it is"""
    s, _, note = raw.partition(';')
    s = re.sub(r'\s+', ' ', s.strip())
    par = s.endswith('#')
    s = s.rstrip('#').strip()
    n = Ins()
    n.text, n.d, n.u, n.ad, n.mem, n.a, n.b, n.bar, n.kind, n.cost, n.key = s, set(), set(), set(), None, False, False, False, 'alu', 8, None
    m = MEM.match(s)
    if m:
        load = m.group(1) is not None
        w = (m.group(2) if load else m.group(5)) or 'w'
        at = m.group(3) if load else m.group(6)
        v = m.group(1) if load else m.group(7)
        size = {'w': 4, 'h': 2, 'b': 1}[w]
        r = int(v[1:])
        a, p, x = AD.match(at), PIN.match(at), IDX.match(at)
        step, off, base = 0, 0, None
        if x and not (a and num(a.group(2) or '0') is not None):
            n.ad = {int(x.group(1)[1:]), int(x.group(2)[1:])}
        elif p:
            base, step = p.group(1), num(p.group(2))
            if step is None:
                n.bar = True
        elif a and num(a.group(2) or '0') is not None:
            base, off = a.group(1), num(a.group(2) or '0')
        else:
            n.bar = True
            base = None
        if base and base != 'sp':
            n.ad = {int(base[1:])}
        if load:
            n.d = {r}
        else:
            n.u = {r}
        if step:
            n.d = n.d | n.ad
            if load and r in n.ad:
                n.bar = True
        n.mem = (load, base, off, size, step, 'Folded' in note)
        n.kind = 'ld' if load else 'st'
        n.cost = 16 if load else 14
        sg = (m.group(4) or '').strip()
        lim = {'w': (-64, 60), 'h': (-32, 30), 'b': (-16, 15)}[w]
        if base == 'sp':
            n.b = w == 'w' and 0 <= off <= 252 and r < 8
        elif base:
            n.b = r < 8 and int(base[1:]) < 8 and (abs(step) == size if step else lim[0] <= off <= lim[1]) and sg != '(s)'
        n.key = par
        return n
    k = None
    if FLT.match(s):
        k, n.cost = 'f', 32 if ' / ' in s else 16
    elif CVT.match(s):
        k, n.cost = 'f', 16
    elif INS.match(s):
        k = 'alu'
    elif any(x.match(s) for x in MUL):
        k, n.cost = 'im', 16 if '*' in s else 8
    elif any(x.match(s) for x in ALU):
        k = 'alu'
        m = re.match(r'^r\d+ = (-?\w+)$', s)
        if m and not REG.fullmatch(m.group(1)):
            v = num(m.group(1))
            if v is None or not easy(v):
                n.cost = 12
                n.d = {int(s[1:s.index(' ')])}
                n.kind = k
                n.key = par
                return n                         # (a 48-bit constant or an address: no # after it)
    if not k:
        n.bar = True
        n.u = regs_of(s)
        n.key = par
        return n
    n.kind = k
    dst, op, rest = re.match(r'^r(\d+) (\S*=) ?(.*)$', s).groups()
    n.d = {int(dst)}
    n.u = regs_of(rest)
    if op != '=':
        n.u.add(int(dst))
    n.a = True
    n.key = par
    return n


def waits(T, pos, n):
    w = 0
    for r in n.ad | n.u:
        t = T.get(r)
        if t is None:
            continue
        k, p = t
        x = (1, 3) if k in ('ld', 'im') else (0, 2)
        w = max(w, x[1 if r in n.ad else 0] - (pos - p - 1))
    return 8 * w


def price(order, tail):
    """clocks x 8 of [(ins, paired with the one before)]"""
    T, pos, c, was = {}, 0, 0, 0
    old = T
    for n, second in order + ([(tail, False)] if tail else []):
        if second:
            c += max(n.cost, was) - was + waits(old, pos, n)
        else:
            pos += 1
            old = dict(T)
            c += n.cost + waits(T, pos, n)
            was = n.cost
        for r in n.d:
            T[r] = ('alu' if n.mem and r in n.ad and n.mem[4] else n.kind, pos)
        if second:
            for r in order[order.index((n, True)) - 1][0].d:
                pass
    return c


def meets(a, b):
    """may two accesses touch (at least one a store)?"""
    (la, ba, oa, sa, ia, fa), (lb, bb, ob, sb, ib, fb) = a.mem, b.mem
    if la and lb:
        return False
    if ba == 'sp' and bb == 'sp':
        return oa < ob + sb and ob < oa + sa
    if (fa and ba == 'sp') or (fb and bb == 'sp'):
        return False
    return not (a.key2[0] is not None and a.key2[0] == b.key2[0] and (a.key2[1] + sa <= b.key2[1] or b.key2[1] + sb <= a.key2[1]))


class Node(Ins):
    __slots__ = ('key2',)


def deps(L):
    """edges i -> j (i < j in the old order): 'hard' j after i; 'soft' j may also be beside i as its second (or, 'load', first)"""
    base = {}
    ver = [0]
    for n in L:
        n.key2 = (None, 0)
        if n.mem and n.mem[1] and n.mem[1] != 'sp':
            r = int(n.mem[1][1:])
            b, o = base.get(r, (('in', r), 0))
            n.key2 = (b, o + n.mem[2])
            if n.mem[4]:
                base[r] = (b, o + n.mem[4])
        for r in n.d:
            if n.mem and n.mem[4] and r in n.ad:
                continue
            m = re.match(r'^r(\d+) (?:\+= |= r(\d+) \+ )(-?\w+)$', n.text)
            if m and int(m.group(1)) == r and (m.group(2) is None or int(m.group(2)) == r) and num(m.group(3)) is not None:
                b, o = base.get(r, (('in', r), 0))
                base[r] = (b, o + num(m.group(3)))
            else:
                ver[0] += 1
                base[r] = (('v', ver[0]), 0)
    E = [[] for _ in L]
    for j, b in enumerate(L):
        ub = b.u | b.ad
        for i in range(j):
            a = L[i]
            hard = bool(a.d & ub) or bool(a.d & b.d) or bool(a.mem and b.mem and meets(a, b))
            soft = bool((a.u | a.ad) & b.d)
            if hard:
                E[j].append((i, 1))
            elif soft:
                E[j].append((i, 0))
    return E


def schedule(L, tail, rnd, first):
    N = len(L)
    E = deps(L)
    succ = [[] for _ in L]
    for j, e in enumerate(E):
        for i, h in e:
            succ[i].append((j, h))
    lat = {'ld': 24, 'im': 16, 'f': 16, 'alu': 8, 'st': 8}
    down = [0] * N
    for i in range(N - 1, -1, -1):
        n = L[i]
        best = n.cost
        for j, h in succ[i]:
            if h:
                x = 32 if n.kind in ('ld', 'im') and n.d & L[j].ad else 24 if n.d & L[j].ad else lat[n.kind]
                best = max(best, x + down[j])
            else:
                best = max(best, down[j])
        down[i] = best
    best, bc = None, None

    def run(noise):
        left = [0] * N
        for j in range(N):
            left[j] = len(E[j])
        ready = {i for i in range(N) if not left[i]}
        T, pos, out = {}, 0, []
        pr = [down[i] + (rnd.random() * noise if noise else 0) for i in range(N)]

        def take(i, second):
            for j, h in succ[i]:
                left[j] -= 1
                if not left[j]:
                    ready.add(j)
            out.append((L[i], second))

        while ready:
            pos += 1
            # wait of each, then the best by priority
            bi, bs = None, None
            for i in ready:
                w = waits(T, pos, L[i])
                n = L[i]
                sc = pr[i] - 3 * w
                if n.b:
                    sc -= 10                     # (better kept for a place beside another)
                if n.a and n.kind == 'f':
                    sc += 6
                if bs is None or sc > bs or (sc == bs and i < bi):
                    bi, bs = i, sc
            # one that only waits for a load or store to read what it writes: the two side by side
            ahead = None
            for j in ready:
                if L[j].b:
                    for i, h in succ[j]:
                        if not h and left[i] == 1 and L[i].a and not (L[j].d & (L[i].d)):
                            sc = pr[i] + 6 - 3 * max(waits(T, pos, L[i]), waits(T, pos, L[j]))
                            if sc >= bs and (ahead is None or sc > ahead[0]):
                                ahead = (sc, i, j)
            if ahead:
                _, i, j = ahead
                T = dict(T)
                for r in L[i].d:
                    T[r] = (L[i].kind, pos)
                for r in L[j].d:
                    T[r] = ('alu' if L[j].mem[4] and r in L[j].ad else 'ld', pos)
                ready.discard(j)
                for q, h in succ[j]:
                    left[q] -= 1
                    if not left[q]:
                        ready.add(q)
                ready.discard(i)
                take(i, False)
                out.append((L[j], True))
                continue
            i = bi
            n = L[i]
            ready.discard(i)
            before = T
            T = dict(T)
            # its second: a load or store that is ready now, or that only waited for this one to read its register
            if n.a:
                cand = [(j, waits(before, pos, L[j])) for j in ready if L[j].b]
                cand += [(j, waits(before, pos, L[j])) for j, h in succ[i] if not h and left[j] == 1 and L[j].b]
                cand = [(j, w) for j, w in cand if not (L[j].d & n.d)]
                # a second whose own readers include n's result written: B reads the old value, allowed only if B came first
                if cand:
                    j = max(cand, key=lambda c: (pr[c[0]] - 3 * c[1], -c[0]))[0]
                    if waits(before, pos, L[j]) <= 8 or pr[j] > pr[i]:
                        for r in n.d:
                            T[r] = (n.kind, pos)
                        for r in L[j].d:
                            T[r] = ('alu' if L[j].mem[4] and r in L[j].ad else 'ld', pos)
                        take(i, False)
                        ready.discard(j)
                        take(j, True)
                        continue
                # one that n itself waits behind (it reads what n writes) cannot be here: it is in E[i]
            for r in n.d:
                T[r] = ('alu' if n.mem and n.mem[4] and r in n.ad else n.kind, pos)
            take(i, False)
        return out

    for t in range(TRIES):
        o = run(0 if t == 0 else (8, 24, 60, 120)[t & 3])
        c = price(o, tail)
        if bc is None or c < bc:
            best, bc = o, c
    if first is not None and first <= bc:
        return None, first
    return best, bc


def show(o):
    r = []
    for k, (n, second) in enumerate(o):
        r.append('\t' + n.text + ('  #' if k + 1 < len(o) and o[k + 1][1] else '') + (' ; Folded' if n.mem and n.mem[5] else ''))
    return r


def readable(lines):
    """rep loops and if blocks as the compiler's own assembler takes them: it writes their ends as labels it can't read back"""
    out, ends = [], {}
    for l in lines:
        s = l.split(';')[0].strip()
        m = re.match(r'^rep (\.Ltmp\d+) (r\d+)$', s)
        if m:
            ends[m.group(1)] = '\t}'
            out.append('\trep %s {' % m.group(2))
            continue
        m = re.match(r'^(if[sf]? \(.*\)) (\.Ltmp\d+),(\.Ltmp\d+)$', s)
        if m:
            ends[m.group(2)], ends[m.group(3)] = '\t} else {', '\t}'
            out.append('\t%s {' % m.group(1))
            continue
        if s[:-1] in ends:
            out.append(ends[s[:-1]])
        elif s != 'dummy':
            out.append(l)
    r = []
    for l in out:                                 # (nothing between: no else)
        if l == '\t}' and r and r[-1] == '\t} else {':
            r.pop()
        r.append(l)
    return r


def reorder(name, want=()):
    lines = open(name).read().split('\n')
    out, i, fn, gain, before = [], 0, None, 0, 0
    rnd = random.Random(1)
    depth, glue = 0, False
    seq, raw = [], []

    def flush(tail):
        nonlocal seq, raw, gain, before
        if len(seq) >= 3 and (not want or fn in want):
            # the order as it stands, and as one after the other: B before A where A writes what B reads
            pairs, L, k = [], [], 0
            now = []
            while k < len(seq):
                n = seq[k]
                if n.key and k + 1 < len(seq):
                    m = seq[k + 1]
                    now += [(n, False), (m, True)]
                    if n.d & (m.u | m.ad):
                        if m.d & (n.u | n.ad | n.d):
                            out.extend(raw); seq, raw = [], []
                            return
                        L += [m, n]
                    else:
                        L += [n, m]
                    k += 2
                else:
                    now.append((n, False))
                    L.append(n)
                    k += 1
            c0 = price(now, tail)
            best, c = schedule(L, tail, rnd, c0)
            before += c0
            gain += c0 - c
            if best:
                raw = show(best)
        out.extend(raw)
        seq, raw = [], []

    asm = False
    for l in lines:
        s = l.split(';')[0].strip()
        if l.strip().startswith(';APP'):
            asm = True
        if l.strip().startswith(';NO_APP'):
            asm = False
        if not s:
            if seq:
                continue                          # (blank lines and notes inside a stretch)
            out.append(l)
            continue
        m = re.match(r'^(\S+):$', s)
        if m or s.startswith('.'):
            flush(None)
            out.append(l)
            if m and not s.startswith('.'):
                fn = m.group(1)
            continue
        if depth or s.endswith('{') and not s.startswith('[--sp]'):
            flush(None)
            out.append(l)
            if s.endswith('{') and not s.startswith('}'):
                depth += 1
            elif s == '}':
                depth -= 1
            continue
        if s == '}':
            flush(None)
            out.append(l)
            continue
        n = parse(l)
        n2 = Node()
        for a in Ins.__slots__:
            setattr(n2, a, getattr(n, a))
        if n.bar:
            br = re.match(r'^(ifs|iff|if) \((.*)\) goto', s)
            n2.cost = 8
            if seq and seq[-1].key:               # (a pair whose second this file does not know stays together)
                last = seq.pop(); lr = raw.pop()
                flush(None)
                out.append(lr)
            else:
                flush(n2 if br else None)
            out.append(l)
            glue = bool(n.key)                    # (its second goes with it)
            continue
        if glue:
            glue = False
            out.append(l)
            continue
        seq.append(n2)
        raw.append(l)
    flush(None)
    return '\n'.join(readable(out)), gain / max(1, before)


if __name__ == '__main__':
    with ProcessPoolExecutor() as pool:
        for name, (text, gain) in zip(sys.argv[1:], pool.map(reorder, sys.argv[1:])):
            open(name, 'w').write(text)
            print('  order %s: %.1f %% fewer clocks by count, each stretch once' % (os.path.basename(name), 100 * gain))
