"""Round 4, SHATTER. Searchlights in the five part colours sweep a dark stage. Hundreds of chrome shards
tumble in from all around, glinting as they turn, and slam together into REBORN on the beat with a burst
of sparks; the red -1 assembles and hits on the next beat."""
import sys
from PIL import ImageDraw
from fx3 import *
from common import finish, save_clip

T = 5.0
N = int(T * FPS)
T_HIT, T_HIT2 = 2.0, 2.5
rng = np.random.default_rng(31)
mR, m1 = logo_masks()
LR = Chrome(mR, depth=14); L1 = Chrome(m1, red=True, depth=16)
chips = chip_masks()


def logo_layers(gx=-999.0, which=(True, True)):
    rgb = np.zeros((S, S, 3), np.float32); al = np.zeros((S, S), np.float32)
    for L, on in zip((LR, L1), which):
        if not on:
            continue
        c, a = L.layers(gx)
        rgb = rgb * (1 - a[..., None]) + c
        al = np.maximum(al, a)
    return rgb, al


RGB0, AL0 = logo_layers()
_, ALR = logo_layers(which=(True, False))
_, AL1 = logo_layers(which=(False, True))

# triangulate the logo's area
CELL = 15
tris = []
ys, xs = np.where(AL0 > 0.03)
for gy in range(ys.min() // CELL * CELL, ys.max() + CELL, CELL):
    for gx in range(xs.min() // CELL * CELL, xs.max() + CELL, CELL):
        jit = lambda: rng.uniform(-3, 3, 2)
        p00 = np.array([gx, gy], float); p10 = p00 + [CELL, 0]; p01 = p00 + [0, CELL]; p11 = p00 + [CELL, CELL]
        for tri in ((p00, p10, p11), (p00, p11, p01)) if rng.random() < 0.5 else ((p00, p10, p01), (p10, p11, p01)):
            tri = np.array(tri)
            c = tri.mean(0)
            x0, y0 = int(np.clip(c[0], 0, S - 1)), int(np.clip(c[1], 0, S - 1))
            box = AL0[max(0, int(tri[:, 1].min())):int(tri[:, 1].max()) + 1, max(0, int(tri[:, 0].min())):int(tri[:, 0].max()) + 1]
            if box.size and box.max() > 0.1:
                red = AL1[y0, x0] > ALR[y0, x0]
                col = RGB0[max(0, int(tri[:, 1].min())):int(tri[:, 1].max()) + 1, max(0, int(tri[:, 0].min())):int(tri[:, 0].max()) + 1].reshape(-1, 3).mean(0)
                tris.append(dict(v=tri, c=c, red=red, col=col))
NT = len(tris)
for tr in tris:
    a = rng.uniform(0, 2 * np.pi)
    dist = rng.uniform(380, 900)
    tr['off'] = np.array([np.cos(a) * dist, np.sin(a) * dist * 0.8, rng.uniform(-450, 1800)])
    ax = rng.normal(0, 1, 3); tr['axis'] = ax / np.linalg.norm(ax)
    tr['spin'] = rng.uniform(4, 12) * rng.choice([-1, 1])
    th = T_HIT2 if tr['red'] else T_HIT
    tr['ta'] = th - 0.22 * rng.random() ** 3
    tr['dur'] = rng.uniform(0.9, 1.4) if not tr['red'] else rng.uniform(0.5, 0.8)


def rot(axis, ang):
    x, y, z = axis
    c, s = np.cos(ang), np.sin(ang)
    return np.array([[c + x * x * (1 - c), x * y * (1 - c) - z * s, x * z * (1 - c) + y * s],
                     [y * x * (1 - c) + z * s, c + y * y * (1 - c), y * z * (1 - c) - x * s],
                     [z * x * (1 - c) - y * s, z * y * (1 - c) + x * s, c + z * z * (1 - c)]])


LV = np.array([-0.4, -0.7, 0.6]); LV /= np.linalg.norm(LV)
HV = LV + np.array([0, 0, 1.0]); HV /= np.linalg.norm(HV)


def shards(t):
    """draw flying shards; return rgb, alpha of the flying ones and a mask of the landed area"""
    ims = [Image.new('F', (S, S), 0) for _ in range(3)]
    am = Image.new('F', (S, S), 0)
    landed = Image.new('F', (S, S), 0)
    dl = ImageDraw.Draw(landed)
    ds = [ImageDraw.Draw(i) for i in ims]; da = ImageDraw.Draw(am)
    fly = []
    for tr in tris:
        p = (t - (tr['ta'] - tr['dur'])) / tr['dur']
        if p >= 0.8:
            dl.polygon([tuple(q) for q in tr['v']], fill=float(min(1.0, (p - 0.8) / 0.2)))
            if p >= 1:
                continue
        if p <= 0:
            continue
        e = 1 - (1 - p) ** 3
        R = rot(tr['axis'], tr['spin'] * (1 - e))
        rel = np.c_[tr['v'] - tr['c'], np.zeros(3)]
        P3 = rel @ R.T
        cen = np.r_[tr['c'], 0.0] + tr['off'] * (1 - e) ** 1.4
        z = cen[2] + P3[:, 2]
        sc = 900.0 / np.maximum(300.0, 900.0 + z)
        X = C + (cen[0] - C + P3[:, 0]) * sc
        Y = C + (cen[1] - C + P3[:, 1]) * sc
        n = R @ np.array([0, 0, 1.0])
        if n[2] < 0:
            n = -n
        spec = max(0.0, float(n @ HV)) ** 40
        dif = 0.35 + 0.65 * max(0.0, float(n @ LV))
        col = tr['col'] * dif * 1.2 + spec * 4.0
        fly.append((float(cen[2]), X, Y, col, min(1.0, p * 4) * (1 - np.clip((p - 0.8) / 0.2, 0, 1))))
    fly.sort(key=lambda f: -f[0])
    for z, X, Y, col, op in fly:
        poly = list(zip(X.tolist(), Y.tolist()))
        for d, cc in zip(ds, col):
            d.polygon(poly, fill=float(cc * op))
        da.polygon(poly, fill=float(op))
    rgb = np.stack([np.asarray(i, np.float32) for i in ims], -1)
    return rgb, np.asarray(am, np.float32), blur(np.asarray(landed, np.float32), 0.6)


def searchlights(t):
    img = np.zeros((S, S, 3), np.float32)
    calm = smooth(t, T_HIT, T_HIT + 0.6)
    for i, c in enumerate(PART):
        ox = 40 + i * 100.0
        oy = S + 30
        a = -np.pi / 2 + (0.55 * np.sin(1.6 * t + i * 1.3)) * (1 - 0.6 * calm) + (ox - C) / 900 * calm * -1.0
        dx, dy = np.cos(a), np.sin(a)
        rx, ry = xx - ox, yy - oy
        along = rx * dx + ry * dy
        perp = np.abs(-rx * dy + ry * dx)
        w = 4 + along * 0.065
        beam = np.exp(-(perp / w) ** 2) * (along > 0) * np.exp(-along / 700)
        img += beam[..., None] * c * 0.16
    return img * smooth(t, 0.0, 0.5)


HAZE = blur(np.random.default_rng(2).uniform(0, 1, (S, S)).astype(np.float32), 18)
HAZE = 0.7 + 0.6 * (HAZE - HAZE.min()) / (HAZE.max() - HAZE.min())
BG = np.zeros((S, S, 3), np.float32) + np.array([0.004, 0.004, 0.005])

# sparks from the outline at the hit
NSP = 700
edge_pts = np.argwhere((AL0 > 0.3) & (ndimage.grey_erosion(AL0, size=(3, 3)) < 0.3))
sel = edge_pts[rng.integers(0, len(edge_pts), NSP)]
sp_y0, sp_x0 = sel[:, 0].astype(float), sel[:, 1].astype(float)
ang = rng.uniform(0, 2 * np.pi, NSP); spd = rng.uniform(150, 650, NSP)
sp_vx, sp_vy = np.cos(ang) * spd, np.sin(ang) * spd - 120


def sparks(img, t):
    if not (T_HIT <= t < T_HIT + 1.2):
        return img
    dt = t - T_HIT
    x = sp_x0 + sp_vx * dt * np.exp(-dt * 1.5); y = sp_y0 + sp_vy * dt * np.exp(-dt * 1.5) + 260 * dt * dt
    b = np.zeros((S, S), np.float32)
    w = np.exp(-dt / 0.35) * 1.6
    for k in range(4):
        tt = dt - k * 0.008
        xk = sp_x0 + sp_vx * tt * np.exp(-tt * 1.5); yk = sp_y0 + sp_vy * tt * np.exp(-tt * 1.5) + 260 * tt * tt
        splat(b, xk, yk, np.full(NSP, w * (1 - k / 4)))
    img += blur(b, 0.6)[..., None] * np.array([1.6, 1.1, 0.6])
    return img


def frame(t):
    img = BG + searchlights(t) * HAZE[..., None]
    gx = -150 + 900 * smooth(t, 2.6, 3.4) if 2.55 < t < 3.45 else (-150 + 900 * smooth(t, 4.15, 4.85) if 4.1 < t < 4.9 else -999)
    if t < T_HIT2 + 0.01:
        frgb, fa, land = shards(t)
        base_rgb, base_a = (RGB0, AL0) if gx < -900 else logo_layers(gx)
        la = land * base_a
        img = img * (1 - la[..., None]) + base_rgb * land[..., None]
        img = img * (1 - fa[..., None]) + frgb
    else:
        base_rgb, base_a = logo_layers(gx)
        img = img * (1 - base_a[..., None]) + base_rgb
    img = sparks(img, t)
    if t > 3.0:
        img = draw_chips(img, chips, t, 3.0)
    img = leds(img, t, 3.0, 412, dt=0.028, lit=smooth(t, T_HIT, T_HIT + 0.3))
    for t0, t1, pw in ((2.6, 3.4, 1.0), (4.15, 4.85, 0.6)):
        if t0 < t < t1:
            g = -150 + 900 * smooth(t, t0, t1)
            px = g - (106 - C) * 0.45
            if 50 < px < 440:
                flare(img, px, 106, 1.1 * pw * np.sin(np.pi * (t - t0) / (t1 - t0)), hue=(1.0, 0.8, 0.6))
    for th, g, cx, cy, col in ((T_HIT, 1.0, C, 170, (1.0, 0.8, 0.6)), (T_HIT2, 0.6, 380, 252, (1.0, 0.25, 0.12))):
        if t >= th:
            img += 1.6 * g * np.exp(-(t - th) / 0.011) * np.array(col)
            img = shockring(img, t, th, col, cx=cx, cy=cy, gain=g)
    img = shake(img, t, T_HIT, 14) if t < T_HIT2 else shake(img, t, T_HIT2, 8)
    k = 6 * np.exp(-max(0, t - T_HIT) / 0.08) * (t >= T_HIT) + 4 * np.exp(-max(0, t - T_HIT2) / 0.08) * (t >= T_HIT2)
    return chroma(img, k)


def nsub(t):
    return 3 if 0.5 < t < T_HIT2 + 0.02 else 1


if __name__ == '__main__':
    only = [int(a) for a in sys.argv[1:]]
    print('triangles', NT)
    frames = []
    for f in (only or range(N)):
        t0 = f / FPS
        n = nsub(t0)
        acc = sum(frame(t0 + i / (n * FPS)) for i in range(n)) / n
        out = finish(acc, f, grain=0.012, vignette=0.4, thr=0.9)
        frames.append(out)
        if only:
            Image.fromarray(out).save(f'/tmp/sh_{f:03d}.png')
        if f % 15 == 0:
            print('shatter', f, flush=True)
    if not only:
        save_clip('shatter', frames)
