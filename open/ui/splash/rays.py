"""Option 4, LIGHT: the name is cut through a black plate. A light rises behind it and its beams pour
through the letters into a hazy room, dust drifting in them; then the light settles and the
letters' edges catch it."""
import numpy as np
from common import *

T, SUB = 2.7, 3
N = int(T * FPS)
H = S // 2                                   # the beams are worked out at half size

word = ndimage.grey_dilation(text_mask('ReBorn-1', 116, S / 2, S / 2 - 16), size=(3, 3))
sub = text_mask('303   ·   808   ·   909', 26, S / 2, S / 2 + 58, FONT_M, spacing=3)
ap = word[::2, ::2]                          # the aperture: where light gets through
hy, hx = np.mgrid[0:H, 0:H].astype(np.float32)
rng = np.random.default_rng(3)
dust = np.c_[rng.uniform(0, S, 260), rng.uniform(0, S, 260), rng.uniform(0.3, 1.0, 260), rng.uniform(0, 6.28, 260)]
gy, gx = np.gradient(blur(word, 1.6))
rim = np.sqrt(gx ** 2 + gy ** 2)
rim /= rim.max()


def rays(lx, ly, length, glow):
    """light through the aperture, smeared away from the light at (lx, ly) (half-size coordinates)"""
    src = ap * glow + np.exp(-((hx - lx) ** 2 + (hy - ly) ** 2) / 900.0) * 0.25 * glow
    acc = np.zeros_like(src)
    n = 28
    for i in range(n):
        sc = 1.0 - length * i / n                  # sample toward the light: beams stream outward
        cx = lx + (hx - lx) * sc
        cy = ly + (hy - ly) * sc
        acc += ndimage.map_coordinates(src, [cy, cx], order=1, mode='constant') * (1 - i / n) ** 1.2
    return acc / n * 1.25


frames = []
for f in range(N):
    acc = np.zeros((S, S, 3), np.float32)
    for s in range(SUB):
        t = (f + s / SUB) / FPS
        rise = ease_out(t, 0.1, 1.7)
        lx = H / 2 - 40 + 40 * rise                 # from low left to the middle, behind the plate
        ly = H * 0.95 - (H * 0.95 - H / 2 + 6) * rise
        glow = smooth(t, 0.0, 0.6) * (1.0 + 0.5 * np.exp(-((t - 1.75) / 0.12) ** 2)) * (1 - 0.35 * smooth(t, 1.9, 2.5))
        length = 0.5 - 0.4 * smooth(t, 1.6, 2.4)
        r = rays(lx, ly, length, glow)
        beam = np.repeat(np.repeat(r, 2, 0), 2, 1)
        warm = np.array([1.0, 0.78, 0.5]) * (1 - 0.3 * smooth(t, 1.6, 2.4)) + np.array([0.25, 0.3, 0.5]) * smooth(t, 1.6, 2.4)
        img = np.zeros((S, S, 3), np.float32) + np.array([0.006, 0.006, 0.009])
        img += beam[..., None] * warm
        # dust in the beams
        d = dust.copy()
        d[:, 0] += np.sin(t * 0.7 + d[:, 3]) * 10
        d[:, 1] -= t * 12 * d[:, 2]
        b = np.zeros((S, S), np.float32)
        lit = beam[np.clip(d[:, 1].astype(int), 0, S - 1), np.clip(d[:, 0].astype(int), 0, S - 1)]
        splat(b, d[:, 0], d[:, 1], lit * d[:, 2] * 2.5)
        img += blur(b, 0.9)[..., None] * warm
        # the plate in front: the letters are holes, their cut edges catch the light
        hole = word[..., None]
        edge = (rim * smooth(t, 1.4, 2.2) * 1.6)[..., None] * np.array([1.0, 0.92, 0.8])
        inside = hole * (np.array([1.0, 0.86, 0.62]) * glow * (0.35 + 0.3 * smooth(t, 1.6, 2.4)))
        img = img * (1 - 0.0 * hole) + inside + edge
        img += (sub * 0.6 * smooth(t, 2.0, 2.5))[..., None] * np.array([0.9, 0.85, 0.8])
        acc += img
    frames.append(finish(acc / SUB, f, grain=0.02, vignette=0.55, thr=0.95))
    print('rays', f, flush=True) if f % 10 == 0 else None
save_clip('rays', frames)
