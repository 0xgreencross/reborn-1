"""Round 4, PHOENIX. The classic demo fire. Flames climb the screen on the beat, gather into the name,
which blazes white-hot; on the hit fiery wings burst out, then the letters cool from white through
orange to polished silver while embers drift up. The -1 ignites on the next beat in LED red."""
import sys
from fx3 import *
from common import finish, save_clip

T = 5.0
N = int(T * FPS)
BEAT = 0.5
T_HIT, T_HIT2 = 2.0, 2.5
G = 240
rng = np.random.default_rng(21)

mR, m1 = logo_masks()
LR = Chrome(mR, depth=14)
L1 = Chrome(m1, red=True, depth=16)
chips = chip_masks()
word = np.maximum(mR, m1)
gR = mR.reshape(G, 2, G, 2).mean((1, 3)); g1 = m1.reshape(G, 2, G, 2).mean((1, 3))
# how deep inside the letters each pixel is (edges cool first)
inR = np.clip(ndimage.distance_transform_edt(mR > 0.5) / 9.0, 0, 1)
in1 = np.clip(ndimage.distance_transform_edt(m1 > 0.5) / 12.0, 0, 1)

KEYS = [(0.0, (0, 0, 0)), (0.22, (0.35, 0.012, 0.006)), (0.42, (1.0, 0.065, 0.02)), (0.6, (1.5, 0.35, 0.03)),
        (0.78, (1.9, 0.95, 0.18)), (1.0, (2.4, 2.1, 1.5))]
_kx = np.array([k[0] for k in KEYS]); _kc = np.array([k[1] for k in KEYS])


def pal(v):
    v = np.clip(v, 0, 1)
    return np.stack([np.interp(v, _kx, _kc[:, i]) for i in range(3)], -1)


F = np.zeros((G + 2, G + 2), np.float32)


def wings(t):
    """heat along two wing curves that sweep out and up after the hit"""
    if not (T_HIT <= t < T_HIT + 0.7):
        return None
    k = ease_out(t, T_HIT, T_HIT + 0.35)
    pts = []
    for feather in range(5):
        s = np.linspace(0, k, 120)
        ang = s * 1.9
        for side in (-1, 1):
            x = 120 + side * (18 + 105 * s + feather * 6 * s)
            y = 92 - 70 * np.sin(ang) + feather * 11 * s ** 1.5
            pts.append(np.stack([x, y], 1))
    return np.concatenate(pts), (1 - smooth(t, T_HIT + 0.3, T_HIT + 0.7))


CMH = (G + 2) * 3
CM = ndimage.gaussian_filter(rng.uniform(0, 1, (CMH, G + 2)), (4, 3), mode='wrap')
CM = ((CM - CM.min()) / (CM.max() - CM.min())) ** 2
_step = [0]


def step_fire(t):
    """Hugo Elias style fire: average the neighbours, subtract a cooling map that scrolls with the flames"""
    global F
    _step[0] += 1
    H = G + 2
    beat = np.exp(-(t % BEAT) / 0.12)
    width = 125 * ease_out(t, 0.0, 0.5)
    xs = np.arange(H) - H / 2
    amt = (1 - 0.92 * smooth(t, 1.3, 2.1)) * (1 - smooth(t, 3.0, 4.0) * 0.7 * 0 )
    src = (rng.uniform(0, 1, H) > 0.45 - 0.15 * beat).astype(np.float32)
    src = ndimage.uniform_filter1d(src, 3) * 1.15 * (np.abs(xs) < width) * amt
    if t > 2.1:
        src = np.maximum(src, (rng.uniform(0, 1, H) > 0.8) * 0.5 * (1 - smooth(t, 3.0, 4.5)))   # embers bed
    F[H - 2:] = src
    lr = smooth(t, 1.2, 1.8) * (1 - smooth(t, T_HIT + 0.05, 2.9))
    l1 = smooth(t, T_HIT2 - 0.05, T_HIT2) * (1 - smooth(t, T_HIT2 + 0.05, 3.3))
    if lr > 0 or l1 > 0:
        inj = (gR * lr + g1 * l1) * 0.8 * (rng.uniform(0, 1, (G, G)) > 0.3)
        F[1:G + 1, 1:G + 1] = np.maximum(F[1:G + 1, 1:G + 1], inj)
    w = wings(t)
    if w is not None:
        p, a = w
        ix = np.clip(p[:, 0].astype(int), 0, G - 1) + 1; iy = np.clip(p[:, 1].astype(int), 0, G - 1) + 1
        for d in (-1, 0, 1):
            F[np.clip(iy + d, 0, H - 1), ix] = np.maximum(F[np.clip(iy + d, 0, H - 1), ix], a * 1.1)
    new = (np.roll(F, 1, 1) + np.roll(F, -1, 1) + np.roll(F, -1, 0) + np.roll(F, 1, 0)) / 4
    rows = (np.arange(H) + _step[0]) % CMH
    cool = (0.001 + 0.016 * CM[rows]) * (1 + 1.2 * smooth(t, 2.2, 3.4)) * (0.5 + 0.5 * smooth(t, 1.1, 1.7))
    F[:H - 2] = np.clip(np.roll(new, -1, 0)[:H - 2] - cool[:H - 2], 0, 1.2)


# embers: particles that rise and wander
NE = 500
ex = rng.uniform(0, S, NE); ey = rng.uniform(S, S * 2, NE); evx = np.zeros(NE); evy = -rng.uniform(60, 220, NE)
elife = rng.uniform(0, 1, NE)


def step_embers(t, dt):
    global ex, ey, evx, evy
    evx += rng.normal(0, 400, NE) * dt
    evx *= 0.96
    ex += evx * dt; ey += evy * dt
    dead = ey < -20
    born = smooth(t, 0.1, 0.5)
    ex[dead] = rng.uniform(0, S, dead.sum()); ey[dead] = S + rng.uniform(0, 60, dead.sum())


BG = np.zeros((S, S, 3), np.float32) + np.array([0.004, 0.004, 0.005])


def frame(t):
    img = BG.copy()
    fire = F[1:G + 1, 1:G + 1]
    fire = np.repeat(np.repeat(fire, 2, 0), 2, 1)
    fire = blur(fire, 1.0)
    img += pal(fire ** 1.2 * 1.05)
    # embers
    eb = np.zeros((S, S), np.float32)
    on = smooth(t, 0.1, 0.4)
    splat(eb, ex, ey, np.full(NE, 0.9 * on) * (0.4 + 0.6 * elife))
    splat(eb, ex - evx * 0.012, ey - evy * 0.012, np.full(NE, 0.5 * on) * elife)
    img += blur(eb, 0.7)[..., None] * np.array([2.0, 0.7, 0.12])
    # the name: emissive heat that cools into chrome, edges first
    if t > 1.3:
        heat = smooth(t, 1.3, 1.95)
        if t > T_HIT:
            cool = smooth(t, T_HIT + 0.15, 3.5)
            temp = np.clip(1.0 - cool * 1.6 + inR * 0.6 * (1 - cool), 0, 1)
        else:
            temp = heat * (0.55 + 0.45 * inR)
        chrome_k = np.clip(1 - temp * 2.2, 0, 1) * (t > T_HIT)
        gx = -150 + 900 * smooth(t, 3.9, 4.6) if 3.85 < t < 4.7 else -999
        rgb, a = LR.layers(gx)
        glow = pal(temp * 0.86) * 0.8 * mR[..., None]
        img = img * (1 - (a * chrome_k)[..., None]) + rgb * chrome_k[..., None] + glow * (1 - 0.6 * chrome_k[..., None])
    if t > T_HIT2 - 0.04:
        cool = smooth(t, T_HIT2 + 0.15, 3.8)
        temp = np.clip(1.0 - cool * 1.4 + in1 * 0.5 * (1 - cool), 0, 1)
        chrome_k = np.clip(1 - temp * 2.0, 0, 1)
        gx = -150 + 900 * smooth(t, 3.9, 4.6) if 3.85 < t < 4.7 else -999
        rgb, a = L1.layers(gx)
        hot = (np.clip(temp, 0, 1) ** 0.7)[..., None] * (LED_RED * 2.5 + np.clip(temp - 0.6, 0, 1)[..., None] * 3)
        img = img * (1 - (a * chrome_k)[..., None]) + rgb * chrome_k[..., None] + hot * m1[..., None]
    for t0, t1 in ((3.9, 4.6),):
        if t0 < t < t1:
            gx = -150 + 900 * smooth(t, t0, t1)
            px = gx - (106 - C) * 0.45
            if 50 < px < 440:
                flare(img, px, 106, 1.0 * np.sin(np.pi * (t - t0) / (t1 - t0)), hue=(1.0, 0.6, 0.3))
    if t > 3.35:
        img = draw_chips(img, chips, t, 3.35)
    img = leds(img, t, 3.35, 412, dt=0.028, lit=smooth(t, T_HIT, T_HIT + 0.3))
    for th, g in ((T_HIT, 1.0), (T_HIT2, 0.55)):
        if t >= th:
            img += 1.6 * g * np.exp(-(t - th) / 0.011) * np.array([1.0, 0.85, 0.7])
            img = shockring(img, t, th, (1.0, 0.45, 0.1), cx=C if th == T_HIT else 380, cy=170 if th == T_HIT else 252, gain=g)
    img = shake(img, t, T_HIT, 14) if t < T_HIT2 else shake(img, t, T_HIT2, 8)
    k = 6 * np.exp(-max(0, t - T_HIT) / 0.08) * (t >= T_HIT)
    return chroma(img, k)


if __name__ == '__main__':
    only = set(int(a) for a in sys.argv[1:])
    frames = []
    for f in range(N if not only else max(only) + 1):
        t = f / FPS
        for s in range(4):
            step_fire(t + s / (4 * FPS))
        step_embers(t, 1 / FPS)
        if only and f not in only:
            continue
        out = finish(frame(t), f, grain=0.014, vignette=0.4, thr=1.1)
        frames.append(out)
        if only:
            Image.fromarray(out).save(f'/tmp/phx_{f:03d}.png')
        if f % 15 == 0:
            print('phoenix', f, flush=True)
    if not only:
        save_clip('phoenix', frames)
