"""Round 3 building blocks: 90s demo-style effects in HDR at 2x (480), finished by common.finish()."""
import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy import ndimage
from common import S, OUT, FPS, FONT_M, xx, yy, blur, bloom, filmic, smooth, ease_out, splat, contours, resample

BLACK_I = 'open/assets/fonts/BarlowSemiCondensed-Bold.ttf'   # the UI's own font
SEMI = 'open/assets/fonts/BarlowSemiCondensed-SemiBold.ttf'
C = S / 2


def mask_text(txt, size, cx, cy, font=BLACK_I, spacing=0):
    im = Image.new('L', (S, S), 0)
    d = ImageDraw.Draw(im)
    f = ImageFont.truetype(font, size)
    if spacing:
        w = sum(d.textlength(c, font=f) for c in txt) + spacing * (len(txt) - 1)
        x = cx - w / 2
        for c in txt:
            d.text((x, cy), c, font=f, fill=255, anchor='lm')
            x += d.textlength(c, font=f) + spacing
    else:
        d.text((cx, cy), txt, font=f, fill=255, anchor='mm')
    return np.asarray(im, np.float32) / 255.0


# ---------------------------------------------------------------- chrome logo (Amiga sky/ground chrome)
# silver, like the 303 faceplates of the rack UI: cool grey sky, white horizon, anthracite ground
SKY_TOP = np.array([0.16, 0.17, 0.20]); SKY_LOW = np.array([1.05, 1.08, 1.14]); HOR = np.array([3.0, 3.0, 3.0])
GND_HI = np.array([0.025, 0.025, 0.03]); GND_LOW = np.array([0.62, 0.62, 0.66])
RSKY_TOP = np.array([0.30, 0.012, 0.004]); RSKY_LOW = np.array([1.6, 0.36, 0.18])
RGND_HI = np.array([0.06, 0.004, 0.002]); RGND_LOW = np.array([1.4, 0.12, 0.04])


def envmap(v, red=False):
    """v<0 sky (top), a white-hot horizon at 0, then the dark ground lightening downwards"""
    st, sl, gh, gl = (RSKY_TOP, RSKY_LOW, RGND_HI, RGND_LOW) if red else (SKY_TOP, SKY_LOW, GND_HI, GND_LOW)
    a = np.clip(-v / 0.55, 0, 1)[..., None]
    sky = sl * (1 - a) ** 1 + st * a
    sky = sl + (st - sl) * a ** 0.7
    b = np.clip(v / 0.5, 0, 1)[..., None]
    gnd = gh + (gl - gh) * b ** 1.3
    hor = np.exp(-(v / 0.018) ** 2)[..., None] * HOR
    return np.where((v < 0)[..., None], sky, gnd) + hor


class Chrome:
    """A bevelled, extruded chrome word. layers() gives (rgb, alpha) for a light glint at gx (render px)."""

    def __init__(self, m, red=False, bevel=7.0, depth=14, ext=(0.9, 1.25), k=5.0):
        self.red = red
        B = m > 0.5
        d = ndimage.distance_transform_edt(B)
        h = np.sqrt(np.clip(d / bevel, 0, 1))
        h = blur(h, 0.8)
        gy, gx = np.gradient(h)
        nx, ny, nz = -gx * bevel * k / 4, -gy * bevel * k / 4, np.ones_like(h)
        nl = np.sqrt(nx ** 2 + ny ** 2 + nz ** 2)
        self.n = (nx / nl, ny / nl, nz / nl)
        rows = np.where(B.any(1))[0]
        top, bot = rows.min(), rows.max()
        u = (yy - top) / (bot - top)
        self.v = (u - 0.52) * 1.05 + self.n[1] * 0.75 + (xx - C) / S * 0.10
        self.face = np.clip(blur(m, 0.6), 0, 1)
        # extrusion, back to front, plus a black keyline round everything
        acc = np.zeros((S, S, 3), np.float32)
        cov = np.zeros((S, S), np.float32)
        side_far = np.array([0.0, 0.0, 0.0]) if not red else np.array([0.01, 0.0, 0.0])
        side_near = np.array([0.09, 0.095, 0.11]) if not red else np.array([0.32, 0.03, 0.01])
        for i in range(depth, 0, -1):
            sh = ndimage.shift(m, (ext[1] * i, ext[0] * i), order=1)
            f = 1 - i / depth
            col = side_far + (side_near - side_far) * f ** 1.5
            # a lit top edge on each slice gives the side its ridges
            acc = acc * (1 - sh[..., None]) + sh[..., None] * col
            cov = np.maximum(cov, sh)
        allm = np.maximum(cov, m)
        key = ndimage.grey_dilation(allm, size=(5, 5))
        key = blur(key, 0.7)
        self.key = key
        self.side = acc
        self.cov = cov
        rimm = np.clip(key - allm, 0, 1)
        self.rim = rimm

    def layers(self, gx=-999.0, gpow=1.0, base=1.0):
        nx, ny, nz = self.n
        col = envmap(self.v, self.red) * base
        # fixed key light up-left: hard highlights on the bevels
        L = np.array([-0.45, -0.6, 0.66]); L /= np.linalg.norm(L)
        H = L + np.array([0, 0, 1.0]); H /= np.linalg.norm(H)
        ndh = np.clip(nx * H[0] + ny * H[1] + nz * H[2], 0, 1)
        col = col + (ndh ** 60 * 2.2)[..., None]
        # the travelling glint: a diagonal band of light that blazes on the bevel edges
        if gx > -900:
            band = np.exp(-((xx - gx + (yy - C) * 0.45) / 26) ** 2)
            edge = 1 - nz
            col = col + (band * (0.6 + 9 * edge ** 1.2) * gpow)[..., None] * np.array([1.0, 0.98, 0.92])
        face = self.face[..., None]
        rgb = self.side * (1 - face) + col * face
        rgb = rgb * (np.maximum(self.cov, self.face) > 0.02)[..., None] + 0 * self.rim[..., None]
        alpha = self.key
        return rgb.astype(np.float32), alpha.astype(np.float32)


def affine(arr, s, ang, cx=C, cy=C, tx=0.0, ty=0.0):
    """scale s, rotate ang (rad) about (cx,cy), then translate; arr HxW or HxWxC float"""
    ca, sa = np.cos(-ang), np.sin(-ang)
    # out (X,Y) -> in: R(-ang)*((X-cx-tx, Y-cy-ty)/s) + (cx,cy)
    a, b = ca / s, -sa / s
    d, e = sa / s, ca / s
    c0 = cx - a * (cx + tx) - b * (cy + ty)
    f0 = cy - d * (cx + tx) - e * (cy + ty)
    def one(ch):
        im = Image.fromarray(ch.astype(np.float32), mode='F')
        return np.asarray(im.transform((S, S), Image.AFFINE, (a, b, c0, d, e, f0), resample=Image.BILINEAR), np.float32)
    if arr.ndim == 2:
        return one(arr)
    return np.stack([one(arr[..., i]) for i in range(arr.shape[2])], -1)


# ---------------------------------------------------------------- starfield (hyperspace streaks)
class Stars:
    def __init__(self, n=900, seed=3):
        r = np.random.default_rng(seed)
        self.x = r.uniform(-1, 1, n); self.y = r.uniform(-1, 1, n); self.z = r.uniform(0.05, 1, n)
        self.c = r.uniform(0, 1, n)

    def step(self, dz):
        self.z -= dz
        dead = self.z < 0.02
        self.z[dead] += 1.0

    def draw(self, buf, streak, gain=1.0, cx=C, cy=C):
        f = 210.0
        for k in range(10):
            z = self.z + streak * k / 9
            px = cx + f * self.x / z; py = cy + f * self.y / z
            w = gain * np.clip(0.025 / self.z, 0, 3) * (1 - k / 11) / (1 + streak * 30)
            w = w * np.clip(1.6 - self.z * 1.5, 0, 1)
            for ch, cc in enumerate((0.75 + 0.25 * self.c, 0.85, 1.0 + 0 * self.c)):
                splat(buf[..., ch], px, py, w * cc)


# ---------------------------------------------------------------- copper / raster bars
# the UI's part colours (909 orange, 808 red, 303A green, 303B blue, BREAK violet), linear light
PART = [np.array(c) for c in ((1.0, 0.30, 0.02), (1.0, 0.065, 0.05), (0.22, 0.87, 0.10), (0.06, 0.62, 1.0), (0.67, 0.19, 1.0))]
LED_RED = np.array([1.0, 0.045, 0.016])
BAR_COLS = PART + PART


def copper(t, gain=1.0, h=26.0, amp=185.0, steps=8):
    rows = np.zeros((S, 3), np.float32)
    y = np.arange(S, dtype=np.float32)
    bars = []
    for i, col in enumerate(BAR_COLS):
        ph = 1.15 * t + i * 0.628
        bars.append((np.cos(ph), C + amp * np.sin(ph), col))
    for z, yc, col in sorted(bars, key=lambda b: b[0]):
        d = np.abs(y - yc) / h
        p = np.clip(1 - d, 0, 1)
        q = np.floor((np.sin(p * np.pi / 2) ** 1.2) * steps) / steps          # banded, like real copper lists
        sh = 0.45 + 0.55 * (z + 1) / 2
        on = p > 0
        rows[on] = (q[on, None] * col * sh * gain * 1.6)
    return np.broadcast_to(rows[:, None, :], (S, S, 3))


# ---------------------------------------------------------------- lens flare
def flare(img, px, py, I, hue=(0.55, 0.75, 1.0)):
    hue = np.array(hue)
    dx, dy = xx - px, yy - py
    core = np.exp(-(dx ** 2 + dy ** 2) / (2 * 7 ** 2)) * 4 + np.exp(-(dx ** 2 + dy ** 2) / (2 * 30 ** 2)) * 0.4
    streak = np.exp(-(dy / 2.2) ** 2) * np.exp(-np.abs(dx) / 120) * 0.9
    vert = np.exp(-(dx / 1.6) ** 2) * np.exp(-np.abs(dy) / 60) * 0.5
    img += (core * I)[..., None] * np.array([1, 0.97, 0.9]) + ((streak + vert) * I)[..., None] * hue
    # ghosts along the line through the screen centre
    for s, r, col in ((-0.35, 22, (0.3, 1.0, 0.5)), (-0.7, 40, (0.3, 0.5, 1.0)), (0.45, 12, (1.0, 0.6, 0.2)),
                      (-1.15, 70, (0.7, 0.3, 1.0)), (-0.15, 8, (1.0, 1.0, 0.6))):
        gx, gy = C + (C - px) * -s * 1.0 + (px - C) * 0, C + (C - py) * -s
        gx = px + (C - px) * (1 - s) * 1.0 if False else C - (px - C) * s * 1.6
        gy = C - (py - C) * s * 1.6
        dd = np.sqrt((xx - gx) ** 2 + (yy - gy) ** 2)
        ring = np.clip(1 - dd / r, 0, 1) ** 0.6 * 0.10 + np.exp(-((dd - r) / 2.0) ** 2) * 0.10
        img += (ring * I)[..., None] * np.array(col)
    return img


def shake(img, t, t0, amp=14.0):
    if t < t0:
        return img
    a = amp * np.exp(-(t - t0) / 0.12)
    ox = int(round(a * np.sin((t - t0) * 95))); oy = int(round(a * 0.7 * np.cos((t - t0) * 77)))
    return np.roll(np.roll(img, oy, 0), ox, 1)


def chroma(img, k):
    k = int(round(k))
    if k == 0:
        return img
    out = img.copy()
    out[..., 0] = np.roll(img[..., 0], k, 1)
    out[..., 2] = np.roll(img[..., 2], -k, 1)
    return out


def shockring(img, t, t0, col=(0.6, 0.85, 1.0), speed=900.0, cx=C, cy=C, gain=1.0):
    if t < t0 or t > t0 + 0.8:
        return img
    r = (t - t0) * speed * 1.5
    dd = np.sqrt((xx - cx) ** 2 + ((yy - cy) * 1.0) ** 2)
    a = np.exp(-(t - t0) / 0.25) * gain
    ring = np.exp(-((dd - r) / (3 + 14 * (t - t0))) ** 2) * a * 0.9 * np.clip(1 - (t - t0) / 0.45, 0, 1)
    img += ring[..., None] * np.array(col)
    return img


# ---------------------------------------------------------------- CRT finish (barrel + scanlines)
_r2 = ((xx - C) / C) ** 2 + ((yy - C) / C) ** 2
_k = 0.06
_bx = C + (xx - C) * (1 - _k + _k * _r2) * 1.0
_by = C + (yy - C) * (1 - _k + _k * _r2) * 1.0
SCAN = (0.78 + 0.22 * (np.sin(yy * np.pi / 2) ** 2)).astype(np.float32)


def crt(img, scan=True, barrel=True):
    if barrel:
        img = np.stack([ndimage.map_coordinates(img[..., i], [_by, _bx], order=1, mode='constant') for i in range(3)], -1)
    if scan:
        img = img * SCAN[..., None]
    return img


# ---------------------------------------------------------------- step LEDs (from round 2's Steel, liked)
LEDC = [np.array(c, np.float32) for c in ((1.0, 0.18, 0.08), (1.0, 0.45, 0.06), (1.0, 0.78, 0.15), (1.0, 0.92, 0.75))]


def leds(img, t, t0, y, dt=0.03, lit=1.0, beat=None):
    xs = [44 + i * 25.9 + (i // 4) * 4 for i in range(16)]
    for i, x in enumerate(xs):
        on = smooth(t, t0 + i * dt, t0 + i * dt + 0.05)
        if beat is not None:
            on *= 0.55 + 0.45 * beat(i)
        c = LEDC[i // 4]
        x0, y0 = int(x) - 14, int(y) - 14
        X = xx[y0:y0 + 28, x0:x0 + 28]; Y = yy[y0:y0 + 28, x0:x0 + 28]
        d2 = (X - x) ** 2 + (Y - y) ** 2
        dome = np.clip(1 - d2 / 49.0, 0, 1)
        ring = np.exp(-((np.sqrt(d2) - 8.5) / 1.1) ** 2) * 0.10 * lit
        p = img[y0:y0 + 28, x0:x0 + 28]
        body = c * (0.05 * lit + 3.0 * on) * dome[..., None] ** 0.6
        glint = np.exp(-((X - x + 2.2) ** 2 + (Y - y + 2.6) ** 2) / 2.5) * 0.5 * lit
        p[:] = p * (1 - dome[..., None]) + body + glint[..., None] + ring[..., None]
    return img


def logo_masks():
    return mask_text('REBORN', 132, C, 150), mask_text('-1', 200, 380, 252)


CHIPS = ('909', '808', '303A', '303B', 'BREAK')


def chip_masks(y=338, size=27):
    """the five machine names, each in its part colour, as on the HOME screen"""
    f = ImageFont.truetype(SEMI, size)
    ws = [f.getlength(c) for c in CHIPS]
    gap = 26
    x = C - (sum(ws) + gap * 4) / 2
    out = []
    for c, w, col in zip(CHIPS, ws, PART):
        out.append((mask_text(c, size, x + w / 2, y, SEMI), col))
        x += w + gap
    return out


def draw_chips(img, chips, t, t0, dur=0.35):
    """wipe on left to right with a hot leading edge"""
    x = smooth(t, t0, t0 + dur)
    edge = 40 + 400 * x
    wipe = np.clip((edge - xx) / 6, 0, 1)
    hot = np.exp(-((xx - edge) / 5) ** 2) * (x < 1)
    for m, col in chips:
        img += (m * wipe * 1.1)[..., None] * col + (m * hot * 5)[..., None]
    return img
