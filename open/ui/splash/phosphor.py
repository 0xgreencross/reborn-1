"""Option 1, PHOSPHOR: a vector scope with real phosphor persistence. The beam warms up, draws a 303
saw whose resonant filter sweeps open, then writes the ReBorn-1 outline and holds it glowing."""
import numpy as np
from common import *

T, SUB = 2.7, 6
N = int(T * FPS)
TAU = 0.10                                 # phosphor decay, s
GREEN = np.array([0.25, 1.0, 0.45], np.float32)

word = text_mask('ReBorn-1', 118, S / 2, S / 2 - 30)
paths = [resample(p, 0.6) for p in contours(word)]
outline = np.concatenate(paths)
L = len(outline)
sub = text_mask('303  ·  808  ·  909', 30, S / 2, S / 2 + 62, FONT_M, spacing=4)

# the glass: graticule, a faint curved reflection
glass = np.zeros((S, S, 3), np.float32) + np.array([0.004, 0.010, 0.007])
grid = np.zeros((S, S), np.float32)
for k in range(0, S + 1, 48):
    grid[:, min(k, S - 1)] = 1; grid[min(k, S - 1), :] = 1
grid[S // 2 - 1:S // 2 + 1, ::6] = 1.5; grid[::6, S // 2 - 1:S // 2 + 1] = 1.5
glass += blur(grid, 0.6)[..., None] * np.array([0.010, 0.030, 0.018])
refl = np.exp(-(((xx - 150) / 220) ** 2 + ((yy - 90) / 120) ** 2)) * 0.018
glass += refl[..., None] * np.array([0.7, 1.0, 0.85])


def wave(cut, phase):
    """a saw through a resonant 2-pole low-pass, one sweep of the screen (400 px)"""
    q = 5.0
    lp = bp = 0.0
    out = np.empty(1400)
    for n in range(1400):
        x = ((n + phase) / 70.0) % 1.0 * 2 - 1
        hp = x - lp - bp / q
        bp += cut * hp
        lp += cut * bp
        out[n] = lp
    return out[1000:1400]


P = np.zeros((S, S), np.float32)
frames = []
beam_x = 0.0
for f in range(N):
    acc = np.zeros((S, S, 3), np.float32)
    for s in range(SUB):
        t = (f + s / SUB) / FPS
        dt = 1.0 / (FPS * SUB)
        P *= np.exp(-dt / TAU)
        if t < 0.45:                                       # warm-up: a dot gathering brightness
            k = smooth(t, 0.05, 0.4)
            jit = (1 - k) * 3
            a = np.random.default_rng(f * 10 + s).normal(0, 1, (40, 2)) * jit
            splat(P, S / 2 + a[:, 0], S / 2 + a[:, 1], np.full(40, 0.5 * k))
        elif t < 1.55:                                     # the saw, filter opening, swept across
            sw = smooth(t, 0.45, 1.45)
            cut = 0.015 + 0.22 * sw * sw
            amp = 70 * smooth(t, 0.45, 0.6) * (1 - 0.6 * smooth(t, 1.35, 1.55))
            w = wave(cut, 0)                             # a triggered scope: the trace stands still
            x0 = beam_x
            beam_x = (beam_x + dt / 0.075 * 400) % 400
            xs_all = np.arange(int(x0), int(x0 + dt / 0.075 * 400) + 1)
            for part in (xs_all[xs_all < 400], xs_all[xs_all >= 400] - 400):   # no retrace line
                if len(part) < 2:
                    continue
                px = 40 + part.astype(np.float32)
                py = S / 2 + 40 - np.clip(w[part], -2, 2) * amp
                seg = resample(np.stack([px, py], 1), 0.7)   # dense, so fast edges stay lit
                splat(P, seg[:, 0], seg[:, 1], np.full(len(seg), 0.55))
                splat(P, seg[-1:, 0], seg[-1:, 1], np.full(1, 6.0))   # the beam's hot head
        else:                                              # the outline, written, then refreshed
            k0 = ease_out(t - dt, 1.55, 2.25)
            k1 = ease_out(t, 1.55, 2.25)
            a, b = int(L * k0), max(int(L * k0) + 1, int(L * k1))
            if b > a:
                splat(P, outline[a:b, 0], outline[a:b, 1], np.full(b - a, 0.9))
                splat(P, outline[b - 1:b, 0], outline[b - 1:b, 1], np.full(1, 8.0))
            if t > 2.0:                                    # the vector display redraws it: steady glow
                splat(P, outline[::3, 0], outline[::3, 1], np.full(len(outline[::3]), 0.10 * smooth(t, 2.0, 2.3)))
        core = blur(P, 0.9)
        img = glass + core[..., None] * GREEN * 2.2 + np.clip(core - 0.6, 0, None)[..., None] * 1.4
        if t > 2.05:                                       # the letters fill in faintly, the line below
            img += (blur(word, 1.0) * 0.22 * smooth(t, 2.05, 2.5))[..., None] * GREEN
            img += (sub * 0.55 * smooth(t, 2.2, 2.6))[..., None] * GREEN
        acc += img
    frames.append(finish(acc / SUB, f, grain=0.02, vignette=0.6, thr=0.6))
    print('phosphor', f, flush=True) if f % 10 == 0 else None
save_clip('phosphor', frames)
