"""Round 3, option A: IMPACT. Hyperspace starfield, copper bars, the chrome name slams in on the beat,
the red -1 hits on the next one, a glint with a lens flare, then the 16 step LEDs chase in."""
import sys
from fx3 import *
from common import finish, save_clip

T = 5.0
N = int(T * FPS)
BEAT = 0.5
T_HIT, T_HIT2 = 2.0, 2.5

mR, m1 = logo_masks()
LR = Chrome(mR, depth=14)
L1 = Chrome(m1, red=True, depth=16)
chips = chip_masks()
stars = Stars(1100)
BG = np.zeros((S, S, 3), np.float32) + (np.array([0.004, 0.004, 0.005]) +
      np.clip(1 - np.abs(yy - C) / C, 0, 1)[..., None] ** 2 * np.array([0.016, 0.016, 0.019]))


def speed(t):
    if t < T_HIT:
        return 0.004 + 0.07 * smooth(t, 0.2, 1.9) ** 2
    return 0.0025 + 0.03 * np.exp(-(t - T_HIT) / 0.12)


def fly(t, t_hit, dur):
    """z from far to 1, accelerating, a tiny overshoot after the hit"""
    if t >= t_hit:
        a = np.exp(-(t - t_hit) / 0.08)
        return 1.0 + 0.06 * a * np.cos((t - t_hit) * 40), 0.0
    x = np.clip((t - (t_hit - dur)) / dur, 0, 1)
    z = 1.0 + 30 * (1 - x) ** 2.2
    return 1 / z, -0.6 * (1 - x) ** 2


def frame(t, sub_i):
    img = BG.copy()
    hit = smooth(t, T_HIT - 0.02, T_HIT + 0.02)
    # copper: a faint shimmer during the warp, full once the name lands, a beat pulse after that
    pulse = sum(np.exp(-max(0.0, t - (T_HIT + k * BEAT)) / 0.12) * (t >= T_HIT + k * BEAT) for k in range(7))
    cg = 0.05 * smooth(t, 0.4, 1.8) + hit * (0.16 + 0.10 * pulse)
    img += copper(t * 1.1, cg, h=16, amp=200, steps=7)
    stars.draw(img, speed(t) * 2.2, 7.0 + 5.0 * smooth(t, 0.5, 1.9))
    # a point of light far away grows before the slam
    if t < T_HIT:
        I = 0.15 + 2.0 * smooth(t, 0.8, T_HIT - 0.05) ** 3
        flare(img, C, 186, I, hue=(1.0, 0.55, 0.3))
    # the name
    s, ang = fly(t, T_HIT, 0.45)
    if s > 0.04:
        gx = -150 + 900 * smooth(t, 2.6, 3.4) if t > 2.55 else (-150 + 700 * smooth(t, 4.2, 4.7) if False else -999)
        if 4.15 < t < 4.9:
            gx = -150 + 900 * smooth(t, 4.15, 4.85)
        rgb, a = LR.layers(gx, gpow=1.0 if t < 4 else 0.6, base=1.0 + 1.5 * np.exp(-max(0, t - T_HIT) / 0.06) * (t >= T_HIT))
        if s != 1.0 or ang != 0.0:
            rgb = affine(rgb, s, ang, C, 186); a = affine(a, s, ang, C, 186)
        img = img * (1 - a[..., None]) + rgb
    s2, ang2 = fly(t, T_HIT2, 0.30)
    if s2 > 0.04 and t > T_HIT2 - 0.30:
        gx = -150 + 900 * smooth(t, 2.6, 3.4) if 2.55 < t < 3.6 else -999
        if 4.15 < t < 4.9:
            gx = -150 + 900 * smooth(t, 4.15, 4.85)
        rgb, a = L1.layers(gx, base=1.0 + 1.5 * np.exp(-max(0, t - T_HIT2) / 0.06) * (t >= T_HIT2))
        if s2 != 1.0 or ang2 != 0.0:
            rgb = affine(rgb, s2, -ang2 * 0.6, 380, 252); a = affine(a, s2, -ang2 * 0.6, 380, 252)
        img = img * (1 - a[..., None]) + rgb
    # the line below wipes on like a raster split, with a hot leading edge
    if t > 3.0:
        img = draw_chips(img, chips, t, 3.0)
    img = leds(img, t, 3.0, 412, dt=0.028, lit=smooth(t, T_HIT, T_HIT + 0.2) * 1.0)
    # glint flares on the top edge of the letters
    for t0, t1, pw in ((2.6, 3.4, 1.0), (4.15, 4.85, 0.6)):
        if t0 < t < t1:
            gx = -150 + 900 * smooth(t, t0, t1)
            px = gx - (106 - C) * 0.45
            if 50 < px < 440:
                flare(img, px, 106, 1.2 * pw * np.sin(np.pi * (t - t0) / (t1 - t0)))
    # impacts: flash, ring, shake, colour split
    for th, g, col in ((T_HIT, 1.0, (1.0, 0.75, 0.5)), (T_HIT2, 0.6, (1.0, 0.25, 0.12))):
        if t >= th:
            img += 1.6 * g * np.exp(-(t - th) / 0.011)
            img = shockring(img, t, th, col, cx=C if th == T_HIT else 380, cy=186 if th == T_HIT else 252, gain=g)
    img = shake(img, t, T_HIT, 16) if t < T_HIT2 else shake(img, t, T_HIT2, 9)
    k = 8 * np.exp(-max(0, t - T_HIT) / 0.08) * (t >= T_HIT) + 5 * np.exp(-max(0, t - T_HIT2) / 0.08) * (t >= T_HIT2)
    return chroma(img, k)


def sub_count(t):
    return 4 if (T_HIT - 0.5 < t < T_HIT + 0.08 or T_HIT2 - 0.32 < t < T_HIT2 + 0.06) else (2 if t < T_HIT else 1)


if __name__ == '__main__':
    only = [int(a) for a in sys.argv[1:]]
    frames = []
    for f in (only or range(N)):
        t0 = f / FPS
        n = sub_count(t0)
        acc = np.zeros((S, S, 3), np.float32)
        for si in range(n):
            t = t0 + si / (n * FPS)
            stars.step(speed(t) / n)
            acc += frame(t, si)
        out = finish(acc / n, f, grain=0.012, vignette=0.45, thr=0.85)
        if only:
            Image.fromarray(out).save(f'/tmp/impact_{f:03d}.png')
        frames.append(out)
        if f % 15 == 0:
            print('impact', f, flush=True)
    if not only:
        save_clip('impact', frames)
