"""Round 3, option B: NOVA. A CRT powers on; a phosphor scope plays a 303 line pulsing on the beat; the
trace curls into a ring and becomes a vector tunnel we fly down; at the drop the beam fragments race onto
the name's outline, flash, and the letters burn in, with a live scope line beneath."""
import sys
from fx3 import *
from common import finish, save_clip

T, SUB = 5.0, 6
N = int(T * FPS)
TAU = 0.09
BEAT = 0.5
T_DROP = 3.0
GREEN = PART[2].astype(np.float32)          # 303A green: it's a 303 line
WHITE = np.array([0.9, 0.92, 1.0], np.float32)
SILVER = np.array([0.80, 0.82, 0.86], np.float32)

mR, m1 = logo_masks()
word = np.maximum(mR, m1)
outline = np.concatenate([resample(p, 0.8) for p in contours(word)])
NL = len(outline)
chips = chip_masks()
rng = np.random.default_rng(11)

# glass: graticule + a soft reflection
glass = np.zeros((S, S, 3), np.float32) + np.array([0.005, 0.005, 0.006])
grid = np.zeros((S, S), np.float32)
for k in range(0, S + 1, 48):
    grid[:, min(k, S - 1)] = 1; grid[min(k, S - 1), :] = 1
grid[S // 2 - 1:S // 2 + 1, ::6] = 1.5; grid[::6, S // 2 - 1:S // 2 + 1] = 1.5
glass += blur(grid, 0.6)[..., None] * np.array([0.016, 0.016, 0.018])
glass += (np.exp(-(((xx - 150) / 220) ** 2 + ((yy - 90) / 120) ** 2)) * 0.02)[..., None] * np.array([0.9, 0.92, 1.0])


def wave_cycle(cut, q=5.0, n=400):
    """one period of a saw through a resonant 2-pole low-pass (settled), n samples"""
    lp = bp = 0.0
    out = np.empty(n * 4)
    for i in range(n * 4):
        x = (i / n) % 1.0 * 2 - 1
        hp = x - lp - bp / q
        bp += cut * hp
        lp += cut * bp
        out[i] = lp
    w = out[n * 3:]
    return (w - w.mean()) / (np.abs(w).max() + 1e-6)


CUTS = np.linspace(0.01, 0.30, 48)
TABLE = np.stack([wave_cycle(c) for c in CUTS])


def wave_at(cut):
    i = np.clip((cut - CUTS[0]) / (CUTS[-1] - CUTS[0]) * (len(CUTS) - 1), 0, len(CUTS) - 1)
    a = int(i); b = min(a + 1, len(CUTS) - 1); f = i - a
    return TABLE[a] * (1 - f) + TABLE[b] * f


def env(t):
    """filter envelope: a 303 note on every beat, the sweep opening over the intro"""
    ph = (t % BEAT) / BEAT
    base = 0.02 + 0.12 * smooth(t, 0.4, 2.8)
    return base + 0.14 * np.exp(-ph * 5)


def scope_pts(t, morph):
    """the trace: a line across the screen morphing into a ring"""
    w = wave_at(env(t))
    n = len(w)
    x = np.arange(n, dtype=np.float32)
    amp = 80 * smooth(t, 0.35, 0.55)
    cx, cy = 40 + x, C + 30 - w * amp
    th = x / n * 2 * np.pi + t * 1.2
    r = 120 - w * 34
    px, py = C + r * np.cos(th), C + r * np.sin(th)
    return cx * (1 - morph) + px * morph, cy * (1 - morph) + py * morph


rings = []           # (z, spawn_t)


def cam(t):
    return 70 * np.sin(1.3 * t) * smooth(t, 1.6, 2.2), 50 * np.cos(1.9 * t) * smooth(t, 1.6, 2.2)


P = np.zeros((S, S, 3), np.float32)
start_pts = None


def sp(px, py, w, col):
    for c in range(3):
        splat(P[..., c], px, py, w * col[c])


def ring_pts(z, ts, t):
    w = wave_at(env(ts))
    n = len(w)
    th = np.arange(n) / n * 2 * np.pi + ts * 1.2 + (t - ts) * 0.8
    r = (120 - w * 34) / z
    ox, oy = cam(ts); cx, cy = cam(t)
    return C + (ox - cx) / z * 0.9 + r * np.cos(th), C + (oy - cy) / z * 0.9 + r * np.sin(th)


def step(t, dt):
    global P, start_pts
    P *= np.exp(-dt / TAU)
    if 0.33 < t < 1.75:
        morph = smooth(t, 1.0, 1.55)
        px, py = scope_pts(t, morph)
        pts = resample(np.stack([px, py], 1), 0.8)
        sp(pts[:, 0], pts[:, 1], np.full(len(pts), 0.07 * smooth(t, 0.33, 0.5)), GREEN)
        sp(pts[-1:, 0], pts[-1:, 1], np.full(1, 1.5), GREEN)
    if 1.45 < t < T_DROP:
        # spawn rings, fly forward faster and faster
        v = 1.2 + 6.0 * smooth(t, 1.5, 2.9)
        if not rings or t - rings[-1][1] > 1 / 14:
            rings.append([1.0 if t < 1.6 else 3.2, t])
        for rg in rings:
            rg[0] -= v * dt * (0.25 if t < 1.7 else 1.0)
        rings[:] = [rg for rg in rings if rg[0] > 0.18]
        for z, ts in rings:
            col = PART[int(ts * 14 // 3) % 5] if ts > 1.6 else GREEN
            px, py = ring_pts(z, ts, t)
            pp = resample(np.stack([np.append(px, px[0]), np.append(py, py[0])], 1), 1.2)
            px, py = pp[:, 0], pp[:, 1]
            fade = np.clip((3.2 - z) / 1.0, 0, 1) * smooth(t, 1.45, 1.6)
            sp(px, py, np.full(len(px), 0.10 * fade * z ** 0.3), col)
    if T_DROP - 0.30 < t:
        if start_pts is None:
            # beam fragments: each outline point starts somewhere on the nearest rings
            src = np.concatenate([np.stack(ring_pts(z, ts, t), 1) for z, ts in rings[-6:]]) if rings else np.full((1, 2), C)
            start_pts = src[rng.integers(0, len(src), NL)]
        k = smooth(t, T_DROP - 0.30, T_DROP) ** 2
        if t < T_DROP + 0.05:
            pos = start_pts * (1 - k) + outline * k
            idx = rng.integers(0, NL, 1400)
            sp(pos[idx, 0], pos[idx, 1], np.full(1400, 0.35), WHITE)
        if t >= T_DROP:
            if t - dt < T_DROP:
                P[:] *= 0.25
            hot = 0.14 + 1.2 * np.exp(-(t - T_DROP) / 0.15)
            sp(outline[::2, 0], outline[::2, 1], np.full(len(outline[::2]), hot), WHITE)
    if t > 3.2:                        # a live little scope along the bottom
        w = wave_at(env(t))
        x = np.arange(len(w), dtype=np.float32)
        a = smooth(t, 3.2, 3.5)
        sp(40 + x, 410 - w * 22 * a, np.full(len(w), 0.05 * a), GREEN)


GFILL = None


def look(t, Pm):
    core = blur(Pm, 0.9)
    col = GREEN
    lum = core.max(-1, keepdims=True)
    img = glass + core * 2.2 + np.clip(lum - 0.6, 0, None) * 1.4
    # CRT power-on
    if t < 0.4:
        w = ease_out(t, 0.0, 0.16) * S * 0.6
        h = 1.5 + 30 * smooth(t, 0.16, 0.30) ** 2
        lum = np.exp(-((yy - C) / h) ** 2) * np.clip((w - np.abs(xx - C)) / 30, 0, 1)
        lum *= 3.0 * (1 - smooth(t, 0.28, 0.40))
        img += lum[..., None] * np.array([0.9, 0.95, 1.0])
    # tunnel glow: the far end burns
    if 1.5 < t < T_DROP:
        cx, cy = C, C
        g = np.exp(-((xx - cx) ** 2 + (yy - cy) ** 2) / (2 * 30 ** 2)) * 0.2 * smooth(t, 1.6, 2.4)
        img += g[..., None] * col
    # the letters burn in: a scanned fill rising up through them
    if t > T_DROP:
        rise = 400 - 330 * ease_out(t, T_DROP, T_DROP + 0.35)
        fill = word * np.clip((yy - rise) / 8, 0, 1)
        grad = 0.30 + 0.35 * np.clip((yy - 100) / 220, 0, 1)
        beat = np.exp(-((t - T_DROP) % BEAT) / 0.15)
        hotline = np.exp(-((yy - rise) / 4) ** 2) * 3.0 * (t < T_DROP + 0.4)
        img += (blur(fill, 0.7) * (grad * (0.9 + 0.25 * beat)) + word * hotline)[..., None] * SILVER
        img += (blur(word, 10) * 0.08)[..., None] * WHITE
        red1 = blur(m1 * np.clip((yy - rise) / 8, 0, 1), 0.7)
        img += (red1 * 0.9)[..., None] * (LED_RED * 1.2 - SILVER * 0.5)
        img += 1.4 * np.exp(-(t - T_DROP) / 0.005)
        img = shockring(img, t, T_DROP, (1.0, 0.8, 0.6), cy=200, gain=1.2)
    if t > 3.35:
        img = draw_chips(img, chips, t, 3.35)
    img = crt(img)
    # glitches on the beats after the drop
    for tg in (3.5, 4.0, 4.5):
        if tg <= t < tg + 0.07:
            r = np.random.default_rng(int(tg * 10))
            out = img.copy()
            for _ in range(5):
                y0 = r.integers(0, S - 40); hgt = r.integers(6, 40); sh = r.integers(-24, 24)
                out[y0:y0 + hgt] = np.roll(img[y0:y0 + hgt], sh, 1)
            img = chroma(out, 6)
    return img


if __name__ == '__main__':
    only = set(int(a) for a in sys.argv[1:])
    frames = []
    for f in range(N if not only else max(only) + 1):
        dt = 1 / (FPS * SUB)
        Pm = np.zeros_like(P)
        for s in range(SUB):
            t = (f + s / SUB) / FPS
            step(t, dt)
            Pm += P
        t = (f + 0.5) / FPS
        if only and f not in only:
            continue
        out = finish(look(t, Pm / SUB), f, grain=0.02, vignette=0.6, thr=0.6)
        frames.append(out)
        if only:
            Image.fromarray(out).save(f'/tmp/nova_{f:03d}.png')
        if f % 15 == 0:
            print('nova', f, flush=True)
    if not only:
        save_clip('nova', frames)
