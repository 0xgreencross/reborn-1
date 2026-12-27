"""ReBorn-1 splash, round 5: native 240x240 RGB565 pixel-art helpers."""
import numpy as np
from PIL import Image
from pathlib import Path

W = H = 240
FPS = 25
BEAT = FPS * 0.5           # 120 BPM
NFR = 5 * FPS
FONTS = Path(__file__).resolve().parents[2] / 'assets' / 'fonts'

PART = {'909': (255, 150, 40), '808': (255, 72, 64), '303A': (130, 240, 90),
        '303B': (70, 205, 255), 'BRK': (214, 120, 255)}
PARTS = list(PART.values())
LED = (255, 59, 34)
ANTH = (28, 30, 34)

BAYER4 = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16.0 + 1 / 32


def bayer(h, w, ox=0, oy=0):
    yy = (np.arange(h) + oy) % 4
    xx = (np.arange(w) + ox) % 4
    return BAYER4[yy[:, None], xx[None, :]]


def load_bdf(name):
    g, cur, rows, bw = {}, None, None, 0
    for ln in (FONTS / name).read_text().splitlines():
        if ln.startswith('ENCODING'):
            cur = int(ln.split()[1])
        elif ln.startswith('BBX'):
            bw = int(ln.split()[1])
        elif ln == 'BITMAP':
            rows = []
        elif ln == 'ENDCHAR':
            nb = (bw + 7) // 8
            a = np.array([[(int(r, 16) >> (nb * 8 - 1 - x)) & 1 for x in range(bw)] for r in rows], bool)
            g[chr(cur)] = a
            rows = None
        elif rows is not None:
            rows.append(ln)
    return g


XB = load_bdf('reborn-tall-xb.bdf')        # 10x20 cell, caps rows 1..16
TM = load_bdf('reborn-tall-m.bdf')         # UI tall
TMB = load_bdf('reborn-tall-mb.bdf')
RS = load_bdf('reborn-rack-s.bdf')


def text_mask(s, font=XB, scale=1, crop=True, gap=None):
    gl = [font.get(c, font[' ']) for c in s]
    h = gl[0].shape[0]
    cols = []
    for i, a in enumerate(gl):
        if gap is not None:
            a = a[:, :a.shape[1] - 2 + gap] if i < len(gl) - 1 else a[:, :a.shape[1] - 2]
        cols.append(a)
    m = np.concatenate(cols, 1)
    if crop:
        ys = np.where(m.any(1))[0]
        m = m[ys[0]:ys[-1] + 1]
        xs = np.where(m.any(0))[0]
        m = m[:, xs[0]:xs[-1] + 1]
    if scale > 1:
        m = np.kron(m, np.ones((scale, scale), bool))
    return m


def letter_boxes(s, font=XB, scale=1, gap=None):
    """x ranges of each letter in the cropped text_mask."""
    out, x = [], 0
    for c in s:
        a = font.get(c, font[' '])
        xs = np.where(a.any(0))[0]
        out.append(((x + (xs[0] if len(xs) else 0)) * scale, (x + (xs[-1] + 1 if len(xs) else 0)) * scale))
        x += a.shape[1] if gap is None else a.shape[1] - 2 + gap
    x0 = out[0][0]
    return [(a - x0, b - x0) for a, b in out]


def shift(m, dy, dx):
    o = np.zeros_like(m)
    h, w = m.shape
    ys, yd = (slice(0, h - dy), slice(dy, h)) if dy >= 0 else (slice(-dy, h), slice(0, h + dy))
    xs, xd = (slice(0, w - dx), slice(dx, w)) if dx >= 0 else (slice(-dx, w), slice(0, w + dx))
    o[yd, xd] = m[ys, xs]
    return o


def dilate(m, r=1, diag=True):
    o = m.copy()
    for dy in range(-r, r + 1):
        for dx in range(-r, r + 1):
            if (dy or dx) and (diag or abs(dy) + abs(dx) <= r):
                o |= shift(m, dy, dx)
    return o


def pad(m, p):
    return np.pad(m, p)


def ramp(stops, n):
    """Banded colour ramp of n entries through RGB stops."""
    stops = np.array(stops, float)
    t = np.linspace(0, len(stops) - 1, n)
    i = np.minimum(t.astype(int), len(stops) - 2)
    f = (t - i)[:, None]
    return (stops[i] * (1 - f) + stops[i + 1] * f)


def dramp(stops, h, w, axis_vals, ox=0, oy=0, levels=None):
    """Ordered-dithered gradient: axis_vals (h,w) in 0..1 mapped to stops with
    `levels` discrete bands and bayer dither between bands."""
    stops = np.array(stops, float)
    n = levels or (len(stops) - 1) * 4 + 1
    pal = ramp(stops, n)
    v = np.clip(axis_vals, 0, 1) * (n - 1)
    idx = np.floor(v + bayer(h, w, ox, oy) - 0.5 + 0.5).astype(int)
    idx = np.clip(np.floor(v) + ((v - np.floor(v)) > bayer(h, w, ox, oy)), 0, n - 1).astype(int)
    return pal[idx]


def q565(img):
    a = np.clip(img, 0, 255).astype(np.uint8)
    r = (a[..., 0] >> 3); g = (a[..., 1] >> 2); b = (a[..., 2] >> 3)
    return np.stack([(r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2)], -1).astype(np.uint8)


def blit(dst, mask, col, y, x):
    """paint mask (bool) at y,x with col (rgb tuple or (h,w,3) array), clipped."""
    h, w = mask.shape
    y0, x0 = max(0, y), max(0, x)
    y1, x1 = min(dst.shape[0], y + h), min(dst.shape[1], x + w)
    if y1 <= y0 or x1 <= x0:
        return
    m = mask[y0 - y:y1 - y, x0 - x:x1 - x]
    if isinstance(col, np.ndarray) and col.ndim == 3:
        c = col[y0 - y:y1 - y, x0 - x:x1 - x]
        dst[y0:y1, x0:x1][m] = c[m]
    else:
        dst[y0:y1, x0:x1][m] = col


CHROME = [(255, 255, 255), (214, 226, 240), (150, 168, 196), (82, 96, 128), (34, 36, 52),
          (110, 62, 26), (214, 120, 40), (255, 190, 110), (255, 236, 200)]
SILVER = [(250, 251, 252), (212, 215, 219), (166, 170, 176), (120, 124, 132), (84, 88, 96)]
LEDR = [(255, 214, 190), (255, 128, 90), (255, 59, 34), (190, 30, 16), (110, 14, 8)]


def chrome_fill(h, w, stops=CHROME, horizon=0.5, shine=None, ox=0, oy=0, levels=None):
    """90s pixel chrome: vertical banded ramp, optional diagonal shine band."""
    yy = (np.arange(h)[:, None] + 0.5) / h * np.ones((1, w))
    col = dramp(stops, h, w, yy, ox, oy, levels)
    if shine is not None:                       # shine = x position of a 45deg band
        xx = np.arange(w)[None, :] + np.arange(h)[:, None] * 0.6
        d = np.abs(xx - shine)
        k = np.clip(1 - d / 7, 0, 1)
        k = (k > bayer(h, w, ox, oy) * 0.9).astype(float)[..., None]
        col = col * (1 - k) + np.array([255, 255, 255]) * k
    return col


def logo_art(m, fill, outline=(8, 8, 12), hi=(255, 255, 255), lo=None, shadow=None, sdx=3, sdy=3, ow=1):
    """Return (rgb, alpha) for a pixel-art logo: dark outline, filled body,
    1-px top/left highlight, optional bottom/right low edge and drop shadow."""
    p = ow + max(sdx, sdy) + 1
    M = pad(m, p)
    h, w = M.shape
    rgb = np.zeros((h, w, 3), float)
    a = np.zeros((h, w), bool)
    if shadow is not None:
        S = shift(dilate(M, ow), sdy, sdx)
        rgb[S] = shadow; a |= S
    O = dilate(M, ow)
    rgb[O] = outline; a |= O
    F = fill if fill.shape[:2] == (h, w) else np.pad(fill, ((p, p), (p, p), (0, 0)), mode='edge')
    rgb[M] = F[M]
    if hi is not None:
        top = M & ~shift(M, 1, 0)
        left = M & ~shift(M, 0, 1)
        rgb[top | left] = hi
    if lo is not None:
        bot = M & ~shift(M, -1, 0)
        right = M & ~shift(M, 0, -1)
        rgb[(bot | right) & ~(M & ~shift(M, 1, 0))] = lo
    return rgb, a, p


def put(dst, art, y, x):
    rgb, a, p = art
    blit(dst, a, rgb, y - p, x - p)


def save(frames, name, outdir='/home/user/splash5/out'):
    out = Path(outdir); out.mkdir(parents=True, exist_ok=True)
    ims = []
    for f in frames:
        f = q565(f)
        im = Image.fromarray(f).resize((480, 480), Image.NEAREST)
        ims.append(im.quantize(colors=255, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE))
    ims[0].save(out / f'{name}.gif', save_all=True, append_images=ims[1:], duration=1000 // FPS, loop=0,
                optimize=False, disposal=1)
    # contact sheet at native res
    pick = [int(i) for i in np.linspace(0, len(frames) - 1, 12)]
    sheet = Image.new('RGB', (4 * 242, 3 * 242), (60, 60, 60))
    for k, i in enumerate(pick):
        sheet.paste(Image.fromarray(q565(frames[i])), ((k % 4) * 242 + 1, (k // 4) * 242 + 1))
    sheet.save(out / f'{name}_sheet.png')
    Image.fromarray(q565(frames[-1])).resize((480, 480), Image.NEAREST).save(out / f'{name}_final.png')
    return out / f'{name}.gif'


def ease_out_back(t, s=1.7):
    t = np.clip(t, 0, 1) - 1
    return t * t * ((s + 1) * t + s) + 1


def ease_out(t):
    t = np.clip(t, 0, 1)
    return 1 - (1 - t) ** 3


# hand-tuned pixel chrome bands (colour, weight): sky / horizon / ground
CHROME_B = [((255, 255, 255), 2), ((232, 238, 246), 4), ((198, 210, 228), 5), ((156, 174, 204), 5),
            ((108, 124, 160), 4), ((70, 80, 112), 2), ((24, 24, 36), 2), ((96, 50, 20), 2),
            ((160, 84, 28), 3), ((214, 124, 40), 4), ((246, 168, 72), 5), ((255, 208, 136), 5),
            ((255, 238, 206), 5)]
SILVER_B = [((255, 255, 255), 2), ((232, 234, 238), 5), ((212, 215, 219), 7), ((190, 194, 200), 7),
            ((166, 170, 176), 7), ((140, 144, 152), 6), ((112, 116, 126), 6), ((188, 192, 198), 3),
            ((226, 228, 232), 3)]
LED_B = [((255, 226, 206), 2), ((255, 160, 120), 5), ((255, 96, 60), 8), ((255, 59, 34), 10),
         ((214, 40, 22), 8), ((160, 24, 12), 6), ((214, 48, 26), 4), ((255, 120, 80), 5)]


def bands(b, h):
    w = np.array([x[1] for x in b], float)
    edges = np.round(np.cumsum(w) / w.sum() * h).astype(int)
    out = np.zeros((h, 3))
    y = 0
    for (c, _), e in zip(b, edges):
        out[y:e] = c; y = e
    return out


def band_fill(h, w, b=CHROME_B, shine=None, slope=0.6, sw=3):
    f = np.repeat(bands(b, h)[:, None, :], w, 1)
    if shine is not None:
        xx = np.arange(w)[None, :] + np.arange(h)[:, None] * slope - shine
        f[(xx >= 0) & (xx < sw)] = (255, 255, 255)
        f[((xx >= -2) & (xx < 0)) | ((xx >= sw) & (xx < sw + 2))] = f[((xx >= -2) & (xx < 0)) | ((xx >= sw) & (xx < sw + 2))] * 0.4 + 153
    return f
