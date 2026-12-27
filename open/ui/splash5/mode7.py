"""B: Mode 7. Step-pad floor in perspective, logo drops and bounces on the beat."""
import numpy as np
from PIL import Image
from px import *

LOGO = text_mask('REBORN-1', scale=3, gap=1)
LB = letter_boxes('REBORN-1', scale=3, gap=1)
lh, lw = LOGO.shape

def logo_fill(shine):
    f = band_fill(lh, lw, CHROME_B, shine)
    x0 = LB[6][0] - 1
    f[:, x0:] = band_fill(lh, lw - x0, LED_B, None if shine is None else shine - x0)
    return f

# floor texture: 5x5 tiles of 32px step pads, part colours, 2 brightness states
T = 32
def pad_tile(c, lit):
    c = np.array(c, float)
    base = c if lit else c * 0.42
    t = np.zeros((T, T, 3)); t[:] = (22, 24, 28)
    t[3:T - 3, 3:T - 3] = base
    t[3, 3:T - 3] = np.minimum(base + 70, 255); t[3:T - 3, 3] = np.minimum(base + 40, 255)
    t[T - 4, 3:T - 3] = base * 0.55; t[3:T - 3, T - 4] = base * 0.7
    if lit:
        t[6:9, 6:T - 6] = np.minimum(base + 110, 255)   # LED window glint
    t[0, :] = (44, 46, 52); t[:, 0] = (44, 46, 52)
    return t

N = 5
TEX = [np.zeros((N * T, N * T, 3)) for _ in range(2)]
for ty in range(N):
    for tx in range(N):
        for lit in (0, 1):
            TEX[lit][ty * T:(ty + 1) * T, tx * T:(tx + 1) * T] = pad_tile(PARTS[(tx + 2 * ty) % 5], lit)
COLS = (np.arange(N * T) // T)

HZ = 118
SKY = [((10, 10, 22), 30), ((16, 14, 34), 22), ((26, 18, 48), 18), ((40, 22, 60), 14),
       ((64, 28, 72), 10), ((96, 36, 80), 8), ((140, 52, 84), 6), ((196, 84, 80), 4), ((255, 150, 40), 3)]
sky = bands(SKY, HZ)
rng = np.random.default_rng(7)
# mountain silhouette (pixel, stepped)
mx = np.cumsum(rng.integers(-2, 3, W)); mx = mx - mx.min()
mount = (HZ - 4 - (mx / mx.max() * 18).astype(int) - (np.sin(np.arange(W) / 13) * 5).astype(int))
STARS = (rng.integers(0, W, 50), rng.integers(0, 80, 50), rng.integers(0, 3, 50))

f = 120.0
ys = np.arange(HZ + 1, H)
xs = np.arange(W) - W / 2

frames = []
for i in range(NFR):
    t = i / FPS
    img = np.zeros((H, W, 3), float)
    img[:HZ] = sky[:, None, :]
    sx, sy, sk = STARS
    tw = ((i // 3 + np.arange(50)) % 7 != 0)
    img[sy[tw], sx[tw]] = np.array([(80, 80, 120), (160, 160, 200), (240, 240, 255)])[sk[tw]]
    for x in range(W):
        img[mount[x]:HZ, x] = (30, 22, 44)
        img[mount[x], x] = (70, 44, 90)
    # camera
    speed = 60 + 240 * ease_out(np.clip((t - 2.0) / 0.4, 0, 1))
    ang = 0.35 * np.sin(t * 0.9) + t * 0.25
    camz = 40 * t + 160 * max(0, t - 2.0) ** 1.2
    camh = 40.0
    z = camh * f / (ys - HZ)                   # depth per row
    ca, sa = np.cos(ang), np.sin(ang)
    wx = xs[None, :] * z[:, None] / f
    wz = z[:, None] * np.ones((1, W))
    u = (wx * ca - wz * sa + 10) % (N * T)
    v = (wx * sa + wz * ca + camz * 3) % (N * T)
    ui = u.astype(int); vi = v.astype(int)
    beat = t * 2
    litc = int(beat) % 5 if t >= 2.0 else -1
    fl = TEX[0][vi, ui]
    if litc >= 0:
        tile = (COLS[ui] + 2 * COLS[vi]) % 5
        on = tile == litc
        fl[on] = TEX[1][vi, ui][on]
    # banded fog toward horizon colour
    fog = np.clip(1 - (ys - HZ) / 70, 0, 1)[:, None] * np.ones((1, W))
    fog = np.floor(fog * 4 + bayer(len(ys), W, 0, i)) / 4
    fl = fl * (1 - fog[..., None]) + np.array((96, 36, 80)) * fog[..., None]
    img[HZ + 1:] = fl
    img[HZ] = (255, 190, 110)
    # logo drop: falls from above on beat 2 (1.0 s), lands beat 4 (2.0 s), bounces, lands beat 5 (2.5 s)
    rest = 88
    if t < 1.0:
        ly = None
    elif t < 2.0:
        k = (t - 1.0) / 1.0
        ly = -80 + (rest + 80) * k * k
    elif t < 2.5:
        k = (t - 2.0) / 0.5
        ly = rest - 4 * 26 * k * (1 - k)
    else:
        k = min((t - 2.5) / 0.25, 1)
        ly = rest - 4 * 4 * k * (1 - k)
    shine = ((t - 2.6) % 1.0) * (lw + 120) - 60 if t > 2.6 else None
    if ly is not None:
        sqx, sqy = 1.0, 1.0
        for hit in (2.0, 2.5):
            d = t - hit
            if 0 <= d < 0.24:
                a = (0.24 - d) / 0.24 * (1 if hit == 2.0 else 0.5)
                sqx, sqy = 1 + 0.12 * a, 1 - 0.28 * a
        if 1.0 <= t < 2.0:
            sqy = 1 + 0.15 * (t - 1.0)  # stretch while falling
            sqx = 1 - 0.04 * (t - 1.0)
        rgb, al, p = logo_art(LOGO, logo_fill(shine), outline=(0, 0, 0), shadow=None, ow=1)
        hh, ww = al.shape
        nw, nh = max(1, int(round(ww * sqx))), max(1, int(round(hh * sqy)))
        yi = (np.arange(nh) * hh / nh).astype(int); xi = (np.arange(nw) * ww / nw).astype(int)
        R = rgb[yi][:, xi]; A = al[yi][:, xi]
        # floor shadow
        ground = rest + lh + 10
        sh = np.clip(1 - (ground - (ly + lh)) / 160, 0.15, 1)
        swd = int(lw * (0.35 + 0.55 * sh) * sqx); shh = max(1, int(2 + 3 * sh))
        yy, xx = np.ogrid[-shh:shh + 1, -swd // 2:swd // 2 + 1]
        ell = (xx / (swd / 2 + 0.1)) ** 2 + (yy / (shh + 0.1)) ** 2 <= 1
        ell &= bayer(*ell.shape) < 0.35 + 0.65 * sh
        blit(img, ell, (8, 6, 14), ground - shh, W // 2 - swd // 2)
        blit(img, A, R, int(round(ly + lh - (nh - p))) - p, W // 2 - nw // 2)
    if 2.0 <= t < 2.04:
        img[HZ + 1:] = np.minimum(img[HZ + 1:] + 120, 255)
    # subtitle typed on 16ths after beat 5
    if t >= 2.75:
        n = int((t - 2.75) / 0.0625) + 1
        s = 'GROOVEBOX'[:min(n, 9)]
        m = text_mask(s, TMB, crop=False)
        full = text_mask('GROOVEBOX', TMB, crop=False).shape[1]
        x0 = (W - full) // 2
        blit(img, shift(np.pad(m, 1), 1, 1) | np.pad(m, 1), (0, 0, 0), 8, x0 - 1)
        blit(img, m, (255, 236, 200), 9, x0)
    frames.append(img)
print(save(frames, 'B_mode7'))
