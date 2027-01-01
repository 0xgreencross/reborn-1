#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Proves what tools/resched.py did: every straight stretch of BEFORE.s and AFTER.s is worked out with letters for numbers, and
must leave the same in every register, store the same at the same addresses, and read memory in the same state.

    resched_check.py BEFORE.s AFTER.s"""
import re, sys

STEP = re.compile(r'\[(r\d+)\+\+=(-?\w+)\]')
WORD = {'': 4, 'b': 1, 'h': 2, 'd': 8}


def stretches(name):
    """[(what stands between, [[(instruction, spill?), its second...]...])]"""
    out, cur, pend = [], [], None
    ends = {}
    for l in open(name):
        s, _, note = l.partition(';')
        s = re.sub(r'\s+', ' ', s.strip())
        if not s or s == 'dummy':
            continue
        m = re.match(r'^rep (\.Ltmp\d+) (r\d+)$', s)
        if m:
            ends[m.group(1)] = '}'
            s = 'rep %s {' % m.group(2)
        m = re.match(r'^(if[sf]? \(.*\)) (\.Ltmp\d+),(\.Ltmp\d+)$', s)
        if m:
            ends[m.group(2)], ends[m.group(3)] = '} else {', '}'
            s = m.group(1) + ' {'
        if s[:-1] in ends:
            s = ends[s[:-1]]
        if s == '}' and not cur and out and out[-1][0] == '} else {':
            out[-1] = ('}', out[-1][1])
            continue
        if s.endswith(':') or s.startswith('.') or s.startswith('}') or re.match(r'^(if|ifs|iff|goto|call|rep|rts|tb[bh])\b', s) or re.match(r'^\{.*pc.*\} = ', s):
            if pend:
                raise SystemExit('a pair is torn: ' + s)
            out.append((s, cur))
            cur = []
            continue
        par = s.endswith('#')
        s = s.rstrip('#').strip()
        if pend:
            cur.append((pend, (s, 'Folded' in note)))
            pend = None
            if par:
                raise SystemExit('three in one: ' + s)
        elif par:
            pend = (s, 'Folded' in note)
        else:
            cur.append(((s, 'Folded' in note),))
    return out + [('', cur)]


def const(x):
    try:
        return int(x, 0)
    except ValueError:
        return None


class State:
    def __init__(self):
        self.r, self.stores, self.log = {}, [], []

    def reg(self, n):
        return self.r.get(n, ('s', 0, 0) if n == 'sp' else ('r', n, 0))

    def moved(self, t, k):
        return (t[0], t[1], t[2] + k)

    def address(self, a):
        """(term with an offset of its own, step)"""
        m = re.match(r'^(r\d+|sp)(?:\+(-?\w+))?$', a)
        if m and const(m.group(2) or '0') is not None:
            return self.moved(self.reg(m.group(1)), const(m.group(2) or '0')), None
        m = re.match(r'^(r\d+)\+\+=(-?\w+)$', a)
        if m and const(m.group(2)) is not None:
            return self.reg(m.group(1)), (m.group(1), const(m.group(2)))
        return (('x', self.named(a), 0)), None

    def named(self, s):
        return re.sub(r'\b(?:r\d+|sp)\b', lambda m: '<%d>' % ident(self.reg(m.group(0))), s)

    def seen(self, at, size, spill):
        """the stores before that this access could meet"""
        r = []
        for a, z, v, sp in self.stores:
            if a[:2] == at[:2] and (a[2] + z <= at[2] or at[2] + size <= a[2]):
                continue
            if (spill or sp) and a[:2] != at[:2] and 's' in (a[0], at[0]):
                continue
            r.append((a, z, v))
        return ident(tuple(sorted(r, key=repr)))

    def do(self, group):
        """one instruction, or a pair: both read what was there before"""
        new, stores = {}, []
        for s, spill in reversed(group):               # (the first one's result stays where both write)
            m = re.match(r'^(?:(\S+) = )?([bhd]?)\[([^\]]+)\](?: \((.)\))?(?: = (\S+))?$', s)
            if m and (m.group(1) is None) != (m.group(5) is None):
                at, step = self.address(m.group(3))
                size = WORD[m.group(2)]
                if m.group(1):
                    v = ('ld', at, m.group(2), m.group(4), self.seen(at, size, spill))
                    self.log.append(('ld', at, size, v[4]))
                    for k, d in enumerate(m.group(1).split('_') if '_' in m.group(1) else [m.group(1)]):
                        new[d] = ('v', ident((v, k)), 0)
                else:
                    stores.append((at, size, self.named(m.group(5)), spill))
                if step:
                    new[step[0]] = self.moved(self.reg(step[0]), step[1])
                continue
            m = re.match(r'^(r\d+|sp) (?:= \1 \+|\+=) (-?\w+)$', s)
            if m and const(m.group(2)) is not None:
                new[m.group(1)] = self.moved(self.reg(m.group(1)), const(m.group(2)))
                continue
            m = re.match(r'^(r\d+) = (-?\w+)$', s)
            if m and const(m.group(2)) is not None:
                new[m.group(1)] = ('c', const(m.group(2)) & 0xffffffff, 0)
                continue
            # any other: its text with the values that go in; everything it names on the left is new
            left = re.split(r' (?:<=|[^\s=]*=) ', s, maxsplit=1)[0]
            t = self.named(s)
            if '[' in s or '(ssat)' in s or not re.match(r'^r\d+(_r\d+)?$', left):
                self.log.append(('all', t, ident(tuple(sorted(self.stores, key=repr)))))
                self.stores.append((('all', t, 0), 0, '', False))
            t = re.sub(r'^r\d+', '', t)
            for d in re.findall(r'r\d+|sp', left):
                new[d] = ('v', ident((t, d if '_' in left or '{' in left else '')), 0)
            if re.search(r'\+\+|--', s):
                new['sp'] = ('s', ident((t, 'sp')), 0)
        self.r.update(new)
        for at, size, v, spill in stores:
            self.log.append(('st', at, size, v, self.seen(at, size, spill)))
            self.stores.append((at, size, v, spill))

    def end(self):
        return {k: v for k, v in self.r.items() if v not in (('r', k, 0), ('s', 0, 0))}, sorted(map(repr, self.log))


IDS = {}


def ident(x):
    return IDS.setdefault(x, len(IDS))


def main():
    a, b = stretches(sys.argv[1]), stretches(sys.argv[2])
    if [x[0] for x in a] != [x[0] for x in b]:
        raise SystemExit('labels and branches differ')
    n = 0
    for (what, p), (_, q) in zip(a, b):
        if p == q:
            continue
        n += 1
        s, t = State(), State()
        for g in p:
            s.do(g)
        for g in q:
            t.do(g)
        if s.end() != t.end():
            print('before ' + what)
            for x, y in ((p, 'BEFORE'), (q, 'AFTER')):
                print(y + '\n  ' + '\n  '.join(' # '.join(i[0] for i in g) for g in x))
            for x, y in ((s, t), (t, s)):
                print('only here:', [i for i in x.end()[0].items() if i not in y.end()[0].items()][:3], [i for i in x.end()[1] if i not in y.end()[1]][:3])
            raise SystemExit('not the same')
    print('  order proved: %d of %d stretches in another order, each the same' % (n, len(a)))


main()
