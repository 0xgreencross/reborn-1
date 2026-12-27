"""Round 4, SPIN. A real 3D extruded chrome logo (stacked slices, true perspective) spins in out of the
dark toward the camera, light blasting through its gaps as god rays, and lands face-on on a black
mirror floor on the beat. The -1 lights up red on the next beat; a glint rakes across."""
import sys
from fx3 import *
from common import finish, save_clip

T = 5.0
N = int(T * FPS)
T_HIT, T_HIT2 = 2.0, 2.5
CY = 196.0                      # logo centre
FLOOR = 338.0
DEPTH, NSL = 40.0, 34
DCAM = 900.0
REST_TH, REST_PH = -0.30, 0.16

mR, m1 = logo_masks()
LR = Chrome(mR, depth=1); L1 = Chrome(m1, red=True, depth=1)
mall = np.maximum(mR, m1)
chips = chip_masks(y=380)
rng = np.random.default_rng(8)


def face_rgb(L, voff, glint, gx):
    nx, ny, nz = L.n
    col = envmap(L.v + voff, L.red)
    Lv = np.array([-0.45, -0.6, 0.66]); Lv /= np.linalg.norm(Lv)
    H = Lv + np.array([0, 0, 1.0]); H /= np.linalg.norm(H)
    ndh = np.clip(nx * H[0] + ny * H[1] + nz * H[2], 0, 1)
    col = col * (1 + glint) + (ndh ** 60 * 2.2)[..., None]
    if gx > -900:
        band = np.exp(-((xx - gx + (yy - C) * 0.45) / 26) ** 2)
        col = col + (band * (0.6 + 9 * (1 - nz) ** 1.2))[..., None] * np.array([1.0, 0.98, 0.92])
    return col


def homog(th, ph, z0, zoff, s=1.0):
    """3x3 map from mask pixels (X,Y) to screen, for the slice at depth z0"""
    cy_, sy_ = np.cos(th), np.sin(th)
    cx_, sx_ = np.cos(ph), np.sin(ph)
    Ry = np.array([[cy_, 0, sy_], [0, 1, 0], [-sy_, 0, cy_]])
    Rx = np.array([[1, 0, 0], [0, cx_, -sx_], [0, sx_, cx_]])
    R = Rx @ Ry
    t = np.array([0, 0, DCAM + zoff])
    M = np.stack([R[:, 0] * s, R[:, 1] * s, R[:, 2] * z0 + t], 1)
    K = np.array([[DCAM, 0, C], [0, DCAM, CY], [0, 0, 1]])
    A = np.array([[1, 0, -C], [0, 1, -CY], [0, 0, 1]])
    return K @ M @ A, (R[2, 2] * z0 + t[2])


def warp(ch, H):
    Hi = np.linalg.inv(H)
    Hi = Hi / Hi[2, 2]
    im = Image.fromarray(ch.astype(np.float32), mode='F')
    return np.asarray(im.transform((S, S), Image.PERSPECTIVE, tuple(Hi.flatten()[:8]), resample=Image.BILINEAR), np.float32)


def render_logo(th, ph, zoff, t, glint, gx, red_glow):
    """returns rgb (premultiplied) and alpha of the 3D logo"""
    rgb = np.zeros((S, S, 3), np.float32); al = np.zeros((S, S), np.float32)
    zs = np.linspace(-DEPTH / 2, DEPTH / 2, NSL)
    order = []
    for z0 in zs:
        H, depth = homog(th, ph, z0, zoff)
        order.append((depth, z0, H))
    order.sort(key=lambda o: -o[0])                     # far first
    light = 0.35 + 0.65 * abs(np.sin(th + 0.6))
    for depth, z0, H in order:
        f = (z0 + DEPTH / 2) / DEPTH                     # 0 front .. 1 back
        if z0 == zs[0] or z0 == zs[-1]:
            continue
        aR = warp(mR, H); a1 = warp(m1, H)
        cs = np.array([0.11, 0.115, 0.13]) * light * (1.25 - 0.8 * f)
        cr = np.array([0.42, 0.04, 0.012]) * light * (1.25 - 0.8 * f)
        a = np.clip(aR + a1, 0, 1)
        rgb = rgb * (1 - a[..., None]) + aR[..., None] * cs + a1[..., None] * cr
        al = np.maximum(al, a)
    # front and back faces, drawn in depth order with the slices (faces last: they cap the stack)
    voff = np.sin(th) * 0.5 + th * 0.08
    caps = []
    for z0, back in ((zs[0], False), (zs[-1], True)):
        H, depth = homog(th, ph, z0, zoff)
        caps.append((depth, z0, H, back))
    caps.sort(key=lambda o: -o[0])
    for depth, z0, H, back in caps[1:]:                  # only the nearer cap shows
        fR = face_rgb(LR, voff, glint, gx) * (0.45 if back else 1.0)
        f1 = face_rgb(L1, voff, glint, gx) * (0.45 if back else 1.0) + (red_glow * m1)[..., None] * LED_RED * 2.5
        tex = fR * mR[..., None] + f1 * m1[..., None]
        a = warp(mall, H)
        texw = np.stack([warp(tex[..., i], H) for i in range(3)], -1)
        rgb = rgb * (1 - a[..., None]) + texw
        al = np.maximum(al, a)
    return rgb, al


# floor: glossy black with a faint perspective grid in the part colours
def floor_layer():
    img = np.zeros((S, S, 3), np.float32)
    below = yy > FLOOR
    d = np.clip(yy - FLOOR, 1e-3, None)
    zf = 2200.0 / d                                   # depth of each floor row
    gxw = (xx - C) * zf / 900
    lines_z = np.exp(-(((zf + 0) % 60) / 60 - 0.5) ** 2 * 0) * 0
    gz = np.abs(((zf * 0.05) % 1) - 0.5) < 0.04 * (d / 120 + 0.2)
    gxl = np.abs(((gxw * 0.04) % 1) - 0.5) < 0.02 * (d / 120 + 0.3)
    fade = np.clip((yy - FLOOR) / 140, 0, 1) * below
    grid = (gz | gxl) * fade
    col = np.zeros((S, S, 3), np.float32)
    band = (((gxw * 0.04) // 1).astype(int)) % 5
    for i, c in enumerate(PART):
        col += (band == i)[..., None] * c
    img += grid[..., None] * col * 0.10
    img += (below * np.exp(-(yy - FLOOR) / 40))[..., None] * np.array([0.02, 0.02, 0.024])
    return img


FLOOR_IMG = floor_layer()
BG = np.zeros((S, S, 3), np.float32) + np.array([0.003, 0.003, 0.004])


def godrays(occ_light, cx, cy, gain):
    acc = np.zeros((S, S), np.float32)
    for k in range(16):
        s = 1 + k * 0.14
        acc += affine(occ_light, s, 0.0, cx, cy) * (1 - k / 17)
    return acc * gain / 3


def motion(t):
    if t >= T_HIT:
        a = np.exp(-(t - T_HIT) / 0.12)
        th = REST_TH + 0.10 * np.sin((t - T_HIT) * 1.1) * (1 - a) - 0.08 * a * np.cos((t - T_HIT) * 30)
        return th, REST_PH, -30 * a * np.cos((t - T_HIT) * 25)
    x = np.clip((t - 0.25) / (T_HIT - 0.25), 0, 1)
    e = 1 - (1 - x) ** 1.7
    th = REST_TH + (1 - e) * 4 * np.pi
    ph = REST_PH + (1 - e) * 0.5
    zoff = 6000 * (1 - e) ** 2.2
    return th, ph, zoff


def frame(t):
    img = BG + FLOOR_IMG * smooth(t, 0.2, 1.2)
    th, ph, zoff = motion(t)
    glint = 1.5 * np.exp(-((np.cos(th) - 1) / 0.002) ** 2 * 0) * 0
    gx = -150 + 900 * smooth(t, 2.6, 3.4) if 2.55 < t < 3.45 else (-150 + 900 * smooth(t, 4.15, 4.85) if 4.1 < t < 4.9 else -999)
    red_glow = smooth(t, T_HIT2, T_HIT2 + 0.05) * (0.6 + 0.4 * np.exp(-max(0, t - T_HIT2) / 0.3))
    rgb, al = render_logo(th, ph, zoff, t, 0.0, gx, red_glow)
    # the light behind: its rays cut by the logo
    LI = (0.4 + 1.6 * smooth(t, 0.1, 0.6)) * (1 - 0.55 * smooth(t, T_HIT + 0.1, 3.0)) + 1.2 * np.exp(-max(0, t - T_HIT2) / 0.25) * (t >= T_HIT2)
    src = np.exp(-((xx - C) ** 2 + (yy - CY) ** 2) / (2 * 16 ** 2))
    occ = src * (1 - al)
    rays = godrays(occ[::2, ::2].repeat(2, 0).repeat(2, 1), C, CY, LI)
    img += (src * LI * 1.2 * (1 - al))[..., None] * np.array([1.0, 0.8, 0.6]) + rays[..., None] * np.array([1.0, 0.72, 0.45])
    # mirror floor: the logo flipped about the floor line, fading away
    refl_rgb = rgb[::-1]; refl_a = al[::-1]
    sh = int(2 * FLOOR - S)
    refl_rgb = np.roll(refl_rgb, sh, 0); refl_a = np.roll(refl_a, sh, 0)
    fade = (np.clip(1 - (yy - FLOOR) / 110, 0, 1) * (yy > FLOOR))
    img = img * (1 - (refl_a * fade * 0.6)[..., None]) + blur(refl_rgb, 1.2) * (fade * 0.32)[..., None]
    img = img * (1 - al[..., None]) + rgb
    if t > 3.0:
        img = draw_chips(img, chips, t, 3.0)
    img = leds(img, t, 3.0, 428, dt=0.028, lit=smooth(t, T_HIT, T_HIT + 0.3))
    for t0, t1, pw in ((2.6, 3.4, 1.0), (4.15, 4.85, 0.6)):
        if t0 < t < t1:
            g = -150 + 900 * smooth(t, t0, t1)
            px = g - (86 - C) * 0.45
            if 50 < px < 440:
                flare(img, px, 86, 1.1 * pw * np.sin(np.pi * (t - t0) / (t1 - t0)), hue=(1.0, 0.8, 0.6))
    if t >= T_HIT:
        img += 1.6 * np.exp(-(t - T_HIT) / 0.011)
        # the shock runs out across the floor as an ellipse
        r = (t - T_HIT) * 1100
        dd = np.sqrt(((xx - C) / 1.0) ** 2 + ((yy - FLOOR) * 4.0) ** 2)
        ring = np.exp(-((dd - r) / (4 + 20 * (t - T_HIT))) ** 2) * np.exp(-(t - T_HIT) / 0.3) * (yy > FLOOR - 4)
        img += ring[..., None] * np.array([1.0, 0.75, 0.5]) * 1.4
    if t >= T_HIT2:
        img += 0.6 * np.exp(-(t - T_HIT2) / 0.011) * np.array([1.0, 0.3, 0.2])
    img = shake(img, t, T_HIT, 14)
    k = 6 * np.exp(-max(0, t - T_HIT) / 0.08) * (t >= T_HIT)
    return chroma(img, k)


def nsub(t):
    return 3 if 0.3 < t < T_HIT + 0.05 else 1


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
            Image.fromarray(out).save(f'/tmp/spin_{f:03d}.png')
        if f % 15 == 0:
            print('spin', f, flush=True)
    if not only:
        save_clip('spin', frames)
