"""Round 4, INFINITE ZOOM. A rotozoomer: we start deep inside the chrome of one letter and pull out,
spinning, through the whole logo into an endless wall of rack panels, each one tinted a part colour;
then dive back in, the spin unwinding, and land dead-centre on the real panel on the beat."""
import sys
from fx3 import *
from common import finish, save_clip

T = 5.0
N = int(T * FPS)
T_HIT, T_HIT2 = 2.0, 2.5
mR, m1 = logo_masks()
LR = Chrome(mR, depth=14); L1 = Chrome(m1, red=True, depth=16)
chips = chip_masks()


def panel():
    """a rack panel: anthracite gradient, bevelled edges, four screws"""
    img = np.zeros((S, S, 3), np.float32)
    g = 0.030 - 0.016 * yy / S
    img += g[..., None] * np.array([1.0, 1.0, 1.12])
    e = 5
    img[:e] += 0.05; img[:, :e] += 0.03; img[-e:] *= 0.3; img[:, -e:] *= 0.4
    for sx, sy in ((22, 22), (S - 22, 22), (22, S - 22), (S - 22, S - 22)):
        d2 = (xx - sx) ** 2 + (yy - sy) ** 2
        disc = np.clip(1 - d2 / 64.0, 0, 1) ** 0.5
        img = img * (1 - disc[..., None]) + disc[..., None] * (0.10 + 0.25 * np.clip(-(yy - sy) / 8, 0, 1))[..., None]
        slot = (np.abs((xx - sx) + (yy - sy)) < 1.3) & (d2 < 40)
        img[slot] = 0.01
    return img


PANEL = panel()


def logo_on(img, gx=-999.0, glow=0.0):
    for L in (LR, L1):
        rgb, a = L.layers(gx)
        img = img * (1 - a[..., None]) + rgb
    img += (glow * m1)[..., None] * LED_RED * 2.0
    return img


TEX = logo_on(PANEL.copy())
MIPS = [TEX] + [blur(TEX, s) for s in (1.0, 2.0, 4.0, 8.0)]
TINT = [np.array([1, 1, 1.0])] + [0.25 + 0.75 * c / c.max() for c in PART]


def roto(z, ang, cx=C, cy=C):
    """sample the tiled texture: zoom z (screen px per texture px), rotation ang"""
    lvl = int(np.clip(np.log2(max(1e-3, 1 / z)) + 0.5, 0, len(MIPS) - 1)) if z < 1 else 0
    tex = MIPS[lvl]
    ca, sa = np.cos(ang), np.sin(ang)
    X, Y = (xx - C) / z, (yy - C) / z
    u = X * ca + Y * sa + cx
    v = -X * sa + Y * ca + cy
    ti = np.floor(u / S).astype(int); tj = np.floor(v / S).astype(int)
    out = np.stack([ndimage.map_coordinates(tex[..., i], [v % S, u % S], order=1, mode='grid-wrap') for i in range(3)], -1)
    k = (ti * 3 + tj * 2) % 6
    centre = (ti == 0) & (tj == 0)
    tint = np.zeros((S, S, 3), np.float32)
    for i in range(6):
        tint += (k == i)[..., None] * TINT[i]
    tint = np.where(centre[..., None], 1.0, tint)
    return out * tint


def path(t):
    """log-zoom: from 28x inside the O, out to a wall of panels (0.09x), back in to 1x at the hit"""
    if t >= T_HIT:
        return 1.0, 0.0, C, C
    a = np.log(28.0); b = np.log(0.09); c = 0.0
    if t < 1.15:
        x = smooth(t, 0.0, 1.15)
        lz = a + (b - a) * x
    else:
        x = np.clip((t - 1.15) / (T_HIT - 1.15), 0, 1)
        e = 1 - (1 - x) ** 1.5
        lz = b + (c - b) * e
    z = np.exp(lz)
    ang = 2.6 * (1 - smooth(t, 0.0, T_HIT) ** 0.8) ** 1.3 * np.sin(1.0) + 0.0
    ang = (1 - np.clip(t / T_HIT, 0, 1)) ** 1.5 * 5.5
    # the camera starts centred on the O of REBORN and drifts to the panel centre as it pulls back
    ox, oy = 296.0, 150.0
    k = smooth(t, 0.0, 0.9)
    return z, ang, ox + (C - ox) * k, oy + (C - oy) * k


def frame(t):
    z, ang, cx, cy = path(t)
    if t < T_HIT:
        img = roto(z, ang, cx, cy)
        # speed lines of light at the fastest moments
        img *= 0.85 + 0.3 * smooth(t, 0.8, 1.15) * (1 - smooth(t, 1.15, 1.5))
    else:
        gx = -150 + 900 * smooth(t, 2.6, 3.4) if 2.55 < t < 3.45 else (-150 + 900 * smooth(t, 4.15, 4.85) if 4.1 < t < 4.9 else -999)
        glow = smooth(t, T_HIT2, T_HIT2 + 0.04) * (0.4 + 0.6 * np.exp(-max(0, t - T_HIT2) / 0.3))
        img = logo_on(PANEL.copy(), gx, glow)
        # the wall of panels around us falls away: a brief zoom-burst echo
        if t > 3.0:
            img = draw_chips(img, chips, t, 3.0)
        img = leds(img, t, 3.0, 412, dt=0.028, lit=1.0)
        for t0, t1, pw in ((2.6, 3.4, 1.0), (4.15, 4.85, 0.6)):
            if t0 < t < t1:
                g = -150 + 900 * smooth(t, t0, t1)
                px = g - (106 - C) * 0.45
                if 50 < px < 440:
                    flare(img, px, 106, 1.1 * pw * np.sin(np.pi * (t - t0) / (t1 - t0)), hue=(1.0, 0.8, 0.6))
        img += 1.6 * np.exp(-(t - T_HIT) / 0.011)
        img = shockring(img, t, T_HIT, (1.0, 0.8, 0.6), cy=200)
        if t >= T_HIT2:
            img += 0.7 * np.exp(-(t - T_HIT2) / 0.011) * np.array([1.0, 0.3, 0.2])
            img = shockring(img, t, T_HIT2, (1.0, 0.25, 0.12), cx=380, cy=252, gain=0.6)
        img = shake(img, t, T_HIT, 14) if t < T_HIT2 else shake(img, t, T_HIT2, 8)
        img = chroma(img, 6 * np.exp(-(t - T_HIT) / 0.08))
    return img


def nsub(t):
    return 4 if t < T_HIT else 1


if __name__ == '__main__':
    only = [int(a) for a in sys.argv[1:]]
    frames = []
    for f in (only or range(N)):
        t0 = f / FPS
        n = nsub(t0)
        acc = sum(frame(t0 + i / (n * FPS)) for i in range(n)) / n
        out = finish(acc, f, grain=0.012, vignette=0.4, thr=0.9)
        frames.append(out)
        if only:
            Image.fromarray(out).save(f'/tmp/zoom_{f:03d}.png')
        if f % 15 == 0:
            print('zoom', f, flush=True)
    if not only:
        save_clip('zoom', frames)
