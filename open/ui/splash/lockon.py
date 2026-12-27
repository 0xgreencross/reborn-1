"""Round 3, option C: LOCK-ON. Your two favourites joined: the phosphor scope plays the 303 line, the trace
collapses and its fragments lock onto the name's outline, then on the beat the screen flashes and the
name turns to solid chrome over copper bars and stars; the red -1 slams on the next beat."""
import sys
import nova as nv
import impact as im
from fx3 import *
from common import finish, save_clip

T, SUB = 5.0, 6
N = int(T * FPS)
T_HIT = im.T_HIT        # 2.0
outline = np.concatenate([resample(p, 0.8) for p in contours(im.mR)])
NL = len(outline)
rng = np.random.default_rng(4)
P = np.zeros((S, S), np.float32)
start = None


def step(t, dt):
    global P, start
    P *= np.exp(-dt / nv.TAU)
    if 0.33 < t < 1.62:
        morph = smooth(t, 0.95, 1.35)
        px, py = nv.scope_pts(t, morph)
        shrink = 1 - 0.97 * smooth(t, 1.35, 1.6) ** 2           # the ring collapses to a point
        px = C + (px - C) * shrink; py = C + (py - C) * shrink
        pts = resample(np.stack([px, py], 1), 0.8)
        splat(P, pts[:, 0], pts[:, 1], np.full(len(pts), 0.07 * smooth(t, 0.33, 0.5) * (1 + 3 * smooth(t, 1.4, 1.6))))
        splat(P, pts[-1:, 0], pts[-1:, 1], np.full(1, 1.5))
    if 1.6 <= t < T_HIT:
        if start is None:
            a = rng.uniform(0, 2 * np.pi, NL); r = rng.uniform(0, 6, NL)
            start = np.stack([C + r * np.cos(a), C + r * np.sin(a)], 1)
        k = smooth(t, 1.6, 1.9)
        # each fragment spirals out to its place on the outline
        sw = (1 - k) * 2.2
        rel = outline - C
        ca, sa = np.cos(sw), np.sin(sw)
        tgt = np.stack([C + rel[:, 0] * ca - rel[:, 1] * sa, C + rel[:, 0] * sa + rel[:, 1] * ca], 1)
        pos = start * (1 - k) + tgt * k
        idx = rng.integers(0, NL, 1600)
        splat(P, pos[idx, 0], pos[idx, 1], np.full(1600, 0.30))
        if t > 1.85:
            splat(P, outline[::2, 0], outline[::2, 1], np.full(len(outline[::2]), 0.10 + 0.5 * smooth(t, 1.85, T_HIT)))


def look_scope(t, Pm):
    core = blur(Pm, 0.9)
    img = nv.glass + core[..., None] * nv.GREEN * 2.2 + np.clip(core - 0.6, 0, None)[..., None] * 1.4
    if t < 0.4:
        w = ease_out(t, 0.0, 0.16) * S * 0.6
        h = 1.5 + 30 * smooth(t, 0.16, 0.30) ** 2
        lum = np.exp(-((yy - C) / h) ** 2) * np.clip((w - np.abs(xx - C)) / 30, 0, 1)
        img += (lum * 3.0 * (1 - smooth(t, 0.28, 0.40)))[..., None] * np.array([0.8, 1.0, 0.9])
    if 1.45 < t < 1.75:                              # the collapsed point blazes
        I = np.sin(np.pi * smooth(t, 1.45, 1.75)) * 1.5
        flare(img, C, C, I, hue=(0.4, 1.0, 0.6))
    return crt(img)


if __name__ == '__main__':
    only = set(int(a) for a in sys.argv[1:])
    frames = []
    for f in range(N if not only else max(only) + 1):
        dt = 1 / (FPS * SUB)
        t0 = f / FPS
        Pm = np.zeros_like(P)
        for s in range(SUB):
            step(t0 + s * dt, dt)
            Pm += P
        Pm /= SUB
        if t0 >= T_HIT:
            n = im.sub_count(t0)
            acc = np.zeros((S, S, 3), np.float32)
            for si in range(n):
                t = t0 + si / (n * FPS)
                im.stars.step(im.speed(t) / n)
                if only and f not in only:
                    continue
                acc += im.frame(t, si)
            img = acc / n
            # the green afterimage of the outline dies away on the chrome
            img += (blur(Pm, 0.9) * 1.5)[..., None] * nv.GREEN * np.exp(-(t0 - T_HIT) / 0.15)
            thr, vig, gr = 0.85, 0.45, 0.012
        else:
            if only and f not in only:
                continue
            img = look_scope(t0 + 0.5 / FPS, Pm)
            thr, vig, gr = 0.6, 0.6, 0.02
        if only and f not in only:
            continue
        out = finish(img, f, grain=gr, vignette=vig, thr=thr)
        frames.append(out)
        if only:
            Image.fromarray(out).save(f'/tmp/lock_{f:03d}.png')
        if f % 15 == 0:
            print('lockon', f, flush=True)
    if not only:
        save_clip('lockon', frames)
