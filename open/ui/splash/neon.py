"""Option 3, NEON: in a dark room a spark draws the name as a neon tube, orange (909) to cyan (303),
throwing sparks. The sign flickers on, hums, and is mirrored on a glossy floor."""
import numpy as np
from common import *

T, SUB = 2.7, 4
N = int(T * FPS)
FLOOR = S / 2 + 64

word = text_mask('ReBorn-1', 112, S / 2, S / 2 - 18)
paths = [resample(p, 0.7) for p in contours(word)]
outline = np.concatenate(paths)
L = len(outline)
# colour along the sign, by x: 909 orange, through a warm pink, to 303 cyan
u = np.clip((outline[:, 0] - 70) / 340, 0, 1)
C0, C1, C2 = np.array([1.0, 0.42, 0.06]), np.array([1.0, 0.16, 0.45]), np.array([0.15, 0.75, 1.0])
col = np.where(u[:, None] < 0.5, C0 + (C1 - C0) * (u[:, None] * 2), C1 + (C2 - C1) * ((u[:, None] - 0.5) * 2))
rng = np.random.default_rng(11)
sparks = []                                     # [x, y, vx, vy, life]
wall = (np.array([0.010, 0.008, 0.012]) * (1 - 0.4 * (yy / S))[..., None]).astype(np.float32)
flick = [1, 1, 0, 1, 0, 0, 1, 1, 1, 0, 1, 1, 1, 1]     # the tube catching, 1/60 s each


def sign(n_lit, power):
    """the tube up to n_lit points, as light: white core, coloured glow"""
    buf = np.zeros((S, S, 3), np.float32)
    if n_lit < 2:
        return buf
    p, c = outline[:n_lit], col[:n_lit]
    for ch in range(3):
        b = np.zeros((S, S), np.float32)
        splat(b, p[:, 0], p[:, 1], c[:, ch] * 0.6)
        buf[..., ch] = b
    core = blur(buf, 0.9)
    lum = core.max(-1, keepdims=True)
    return (core * 2.4 + np.clip(lum - 0.5, 0, None) * 1.2 + blur(core[::2, ::2], 5).repeat(2, 0).repeat(2, 1) * 1.6) * power


frames = []
for f in range(N):
    acc = np.zeros((S, S, 3), np.float32)
    for s in range(SUB):
        t = (f + s / SUB) / FPS
        dt = 1 / (FPS * SUB)
        k = ease_out(t, 0.15, 1.55) if t < 1.55 else 1.0
        n = int(L * k)
        power = 1.0
        if 1.6 <= t < 1.6 + len(flick) / 60:
            power = 0.25 + 0.75 * flick[int((t - 1.6) * 60)]
        elif t >= 1.6 + len(flick) / 60:
            power = 1.08 + 0.03 * np.sin(t * 120)
        drawing = t < 1.55
        if drawing and n > 1:
            power = 0.75
        img = wall.copy()
        light = sign(n, power)
        # the room catches the sign's light: a wide soft spill on the wall
        spill = blur(light[::4, ::4], 18).repeat(4, 0).repeat(4, 1) * 0.9
        img += spill + light
        # the spark at the drawing head, and sparks thrown off it
        if drawing and 1 < n < L:
            hx, hy = outline[n - 1]
            head = np.exp(-((xx - hx) ** 2 + (yy - hy) ** 2) / 6.0)[..., None] * 9.0
            img += head * np.array([1.0, 0.95, 0.85])
            for _ in range(2):
                a = rng.uniform(0, 2 * np.pi)
                sparks.append([hx, hy, np.cos(a) * rng.uniform(60, 220), np.sin(a) * rng.uniform(60, 200) - 80, rng.uniform(0.25, 0.6)])
        live = []
        for sp in sparks:
            sp[0] += sp[2] * dt; sp[1] += sp[3] * dt; sp[3] += 900 * dt; sp[4] -= dt
            if sp[4] > 0 and sp[1] < FLOOR:
                live.append(sp)
        sparks = live
        if sparks:
            b = np.zeros((S, S), np.float32)
            a = np.array(sparks)
            splat(b, a[:, 0], a[:, 1], np.clip(a[:, 4], 0, 1) * 3.0)
            img += blur(b, 0.8)[..., None] * np.array([1.0, 0.7, 0.35]) * 2.0
        # the glossy floor: the room mirrored, dimmer, softly blurred and rippled
        fl = int(FLOOR)
        h = S - fl
        src = img[fl - h:fl][::-1]
        ripple = (np.sin(np.arange(h) * 0.9 + t * 8) * 1.2 * (np.arange(h) / h)).astype(int)
        refl = np.stack([np.roll(src[i], ripple[i], 0) for i in range(h)])
        refl = blur(refl, 1.5) * (0.42 * (1 - np.arange(h) / h) ** 1.5)[:, None, None]
        img[fl:] = img[fl:] * 0.6 + refl
        img[fl - 1:fl + 1] += 0.01
        acc += img
    frames.append(finish(acc / SUB, f, grain=0.018, vignette=0.5, thr=0.8))
    print('neon', f, flush=True) if f % 10 == 0 else None
save_clip('neon', frames)
