"""Option 2, STEEL: a dark brushed-metal faceplate filling the screen, the name machined into it in
polished chrome. A light glides across, catching the bevels, then the 16 step LEDs ignite."""
import numpy as np
from common import *

T, SUB = 2.7, 3
N = int(T * FPS)
rng = np.random.default_rng(5)

word = ndimage.grey_dilation(text_mask('ReBorn-1', 116, S / 2, S / 2 - 30), size=(4, 4))   # chunkier, machined
sub = text_mask('RHYTHM   ·   BASS   ·   FX', 26, S / 2, S / 2 + 42, FONT_M, spacing=3)

# brushed streaks: noise smeared along x
streak = ndimage.gaussian_filter(rng.standard_normal((S, S)).astype(np.float32), (0.5, 40))
streak /= np.abs(streak).max()
fine = ndimage.gaussian_filter(rng.standard_normal((S, S)).astype(np.float32), (0.3, 6))
fine /= np.abs(fine).max()
brush = 0.65 * streak + 0.35 * fine

# the letters' height: a rounded bevel; the line below engraved
h = blur(word, 3.5) * 1.0 - blur(sub, 0.8) * 0.25
gy, gx = np.gradient(h)
k = 9.0
nx, ny, nz = -gx * k, -gy * k, np.ones_like(h)
nl = np.sqrt(nx ** 2 + ny ** 2 + nz ** 2)
nx, ny, nz = nx / nl, ny / nl, nz / nl
chrome = np.clip(blur(word, 0.8) * 1.3, 0, 1)          # where the surface is polished

# the LEDs: domes in the 808's colours
LEDC = [np.array(c, np.float32) for c in ((1.0, 0.18, 0.08), (1.0, 0.45, 0.06), (1.0, 0.78, 0.15), (1.0, 0.92, 0.75))]
led_y = S - 74
led_x = [52 + i * 25.1 + (i // 4) * 4 for i in range(16)]


def env(ny_, nz_):
    """what the chrome reflects: a dark studio with a warm strip above and a cool floor"""
    up = np.clip(-ny_, 0, 1)
    return (np.array([0.012, 0.012, 0.016]) + (up ** 1.5)[..., None] * np.array([1.1, 0.85, 0.6]) +
            np.clip(ny_, 0, 1)[..., None] * np.array([0.04, 0.07, 0.12]) + (nz_ > 0.995)[..., None] * 0.05)


frames = []
for f in range(N):
    acc = np.zeros((S, S, 3), np.float32)
    for s in range(SUB):
        t = (f + s / SUB) / FPS
        lx = -200 + 900 * smooth(t, 0.25, 1.85)                 # the sweeping light, above the plate
        ly, lz = -60.0, 260.0
        Lx, Ly, Lz = lx - xx, ly - yy, np.full_like(xx, lz)
        ll = np.sqrt(Lx ** 2 + Ly ** 2 + Lz ** 2)
        Lx, Ly, Lz = Lx / ll, Ly / ll, Lz / ll
        Hx, Hy, Hz = Lx, Ly, Lz + 1
        hl = np.sqrt(Hx ** 2 + Hy ** 2 + Hz ** 2)
        ndh = np.clip((nx * Hx + ny * Hy + nz * Hz) / hl, 0, 1)
        ndl = np.clip(nx * Lx + ny * Ly + nz * Lz, 0, 1)
        lit = smooth(t, 0.0, 0.5)
        # the plate: anodised dark grey, a vertical sheen that follows the light, broken up by the brushing
        sheen = np.exp(-((xx - lx) / 90) ** 2) * (0.55 + 0.45 * brush)
        plate = (np.array([0.035, 0.036, 0.040]) * (1 + 0.25 * brush)[..., None] +
                 sheen[..., None] * np.array([0.30, 0.31, 0.33]) * 0.6)
        # the chrome: environment + a hard highlight + a steady key light once the sweep has passed
        key = smooth(t, 1.5, 2.2)
        spec = ndh ** 80 * 6.0 + ndh ** 12 * 0.6
        metal = env(ny, nz) * (0.5 + 0.8 * key) + spec[..., None] * np.array([1.0, 0.97, 0.92])
        metal += (ndl * 0.25 * key)[..., None] * np.array([0.8, 0.82, 0.9])
        img = plate * (1 - chrome[..., None]) + metal * chrome[..., None]
        img += (blur(sub, 0.6) * 0.10 * key)[..., None] * np.array([0.9, 0.9, 1.0])   # the line below, lightly etched
        img *= lit
        # the step LEDs
        for i, x in enumerate(led_x):
            on = smooth(t, 1.75 + i * 0.035, 1.82 + i * 0.035)
            c = LEDC[i // 4]
            d2 = (xx[led_y - 14:led_y + 14, int(x) - 14:int(x) + 14] - x) ** 2 + (yy[led_y - 14:led_y + 14, int(x) - 14:int(x) + 14] - led_y) ** 2
            dome = np.clip(1 - d2 / 64.0, 0, 1)
            ring = np.exp(-((np.sqrt(d2) - 9.5) / 1.2) ** 2) * 0.12
            patch = img[led_y - 14:led_y + 14, int(x) - 14:int(x) + 14]
            body = c * (0.06 + 2.6 * on) * dome[..., None] ** 0.6
            glint = (np.exp(-(((xx[led_y - 14:led_y + 14, int(x) - 14:int(x) + 14] - x + 2.5) ** 2 +
                               (yy[led_y - 14:led_y + 14, int(x) - 14:int(x) + 14] - led_y + 3) ** 2) / 3.0)) * 0.6 * lit)
            patch[:] = patch * (1 - dome[..., None]) + body + glint[..., None] + ring[..., None] * lit
        acc += img
    frames.append(finish(acc / SUB, f, grain=0.014, vignette=0.45, thr=0.75))
    print('chrome', f, flush=True) if f % 10 == 0 else None
save_clip('chrome', frames)
