#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The parabolas of firmware/src/dsp/curve_q.h (written to its standard output): a + b x + c x^2 for each cell, with the least greatest
error. x: for log2 the mantissa itself (1 .. 2), for 2^x where in the cell (0 .. 1), for tanh the size in sixteenths."""
import sys
import numpy as np
from scipy.optimize import linprog
TN = 112


def fit(f, a, b, zero=False):
    x = np.linspace(a, b, 401)
    y = f(x)
    m = (a + b) / 2 if not zero else 0.0              # (about the middle, or the solver has nothing to hold)
    h = (b - a) / 2
    t = (x - m) / h
    A = np.stack([np.ones_like(t), t, t * t], 1)[:, 1 if zero else 0:]
    s = max(1e-12, abs(y - np.polyval(np.polyfit(t, y, 2), t)).max())
    k = A.shape[1]
    base = np.linalg.lstsq(A, y, rcond=None)[0]
    r = (y - A @ base) / s
    one = np.ones((len(x), 1))
    q = linprog([0] * k + [1], A_ub=np.r_[np.c_[A, -one], np.c_[-A, -one]], b_ub=np.r_[r, -r],
                bounds=[(None, None)] * k + [(0, None)], method='highs')
    c = list(base + q.x[:k] * s)
    if zero:
        c = [0.0] + c
    c0, c1, c2 = c[0], c[1] / h, c[2] / h / h
    return [c0 - c1 * m + c2 * m * m, c1 - 2 * c2 * m, c2]


def num(v):
    s = '%.9g' % np.float32(v)
    return (s if '.' in s or 'e' in s else s + '.0') + 'f'


def put(name, n, rows, note):
    print('/* %s */\nfloat %s[%s][4] = {' % (note, name, n))
    print(',\n'.join('    { ' + ', '.join(num(v) for v in r) + ' }' for r in rows) + '\n};')


def check(name, u, y):
    print('%s: %.1f dB at worst' % (name, 20 * np.log10(abs(u - y).max())), file=sys.stderr)


F = np.float32
lg = [fit(np.log2, 1 + i / 16, 1 + (i + 1) / 16) for i in range(16)]
ex = [fit(lambda x, i=i: 2.0 ** ((i + x) / 16), 0, 1) for i in range(16)]
th = [fit(lambda x: np.tanh(x / 16), i, i + 1, i == 0) for i in range(TN)] + [[(1 + np.tanh(TN / 16)) / 2, 0, 0]]
print('/* SPDX-License-Identifier: GPL-3.0-only */\n/* Made by tools/curve_tables.py: the parabolas of curve.h (ce_lq, ce_xq, ce_tq) */')
put('ce_lq', '16', lg, 'log2 of 1 .. 2')
put('ce_xq', '16', ex, '2^x for each sixteenth')
put('ce_tq', 'CE_QN + 1', th, 'tanh for each sixteenth up to 7, then flat')
m = F(np.arange(1, 2, 1 / 65536)); c = F(lg)[((m - 1) * 16).astype(int)]
check('log2, in the gain', F(F(F(F(c[:, 2] * m) + c[:, 1]) * m) + c[:, 0]) * np.log(2), np.log2(m.astype(float)) * np.log(2))
x = F(np.arange(0, 1, 1 / 4096))
check('2^x', np.array([F(F(F(F(F(r[2]) * x) + F(r[1])) * x) + F(r[0])) / 2 ** ((i + x.astype(float)) / 16) for i, r in enumerate(ex)]), 1.0)
a = F(np.arange(0, 200, 1 / 512)); c = F(th)[np.minimum(a.astype(int), TN)]
check('tanh', F(F(F(F(c[:, 2] * a) + c[:, 1]) * a) + c[:, 0]), np.tanh(a.astype(float) / 16))
