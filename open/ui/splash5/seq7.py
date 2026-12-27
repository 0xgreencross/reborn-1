"""C7: polished Sequencer splash, 3.0 s at 125 BPM.
Intro: LED dot -> glowing copper bar -> part-coloured copper rules -> units flow open.
Write: playhead runs once, soft LED envelopes everywhere. Lock: warm glow wipe.
Outro: every unit flows into its counterpart on the first screen; the logo glides into the BPM readout."""
import numpy as np
from PIL import Image
from px import *

B = 60 / 125
T_IN, T_HIT = B, 3 * B                 # write runs beats 1..3, lock on beat 3
T_OUT, T_END = 4 * B, 3.0
FPS_ = FPS

L1 = text_mask('REBORN-1', scale=1, gap=1)
L3 = text_mask('REBORN-1', scale=3, gap=1)
LB = letter_boxes('REBORN-1', scale=3, gap=1)
gh, gw = L1.shape
lh, lw = L3.shape
LX, LY = (W - lw) // 2, 46
WX0, WX1, WY0, WY1 = 4, 236, 26, 114
BG = np.array((22, 23, 27), float)
PANEL = np.array((32, 34, 39), float)
LEDc = np.array(LED, float)
DIM = np.array((50, 20, 16), float)
WARM = np.array((255, 214, 170), float)
LANES = [('909', PART['909'], [0, 4, 8, 12]), ('808', PART['808'], [4, 10, 12, 15]),
         ('303A', PART['303A'], [0, 2, 3, 6, 7, 9, 11, 14]), ('303B', PART['303B'], [1, 5, 8, 10, 13, 15])]
KEYC = [PART['909']] * 4 + [PART['808']] * 4 + [PART['303A']] * 4 + [PART['303B']] * 4
HOME = np.asarray(Image.open(__file__.replace('seq7.py', 'boot_home.png')).convert('RGB')).astype(float)

def sm(x):
    x = np.clip(x, 0, 1); return x * x * (3 - 2 * x)

def eio(x):
    x = np.clip(x, 0, 1); return np.where(x < 0.5, 4 * x ** 3, 1 - (-2 * x + 2) ** 3 / 2) if np.ndim(x) else (4 * x ** 3 if x < 0.5 else 1 - (-2 * x + 2) ** 3 / 2)

def env(dt, a=0.03, d=0.22):
    """soft LED envelope: dt seconds since trigger."""
    if dt < 0:
        return 0.0
    if dt < a:
        return dt / a
    return float(np.exp(-(dt - a) / d))

def mix(a, b, k):
    return a + (b - a) * k

def chrome_logo():
    f = band_fill(lh, lw, CHROME_B)
    x0 = LB[6][0] - 1
    f[:, x0:] = band_fill(lh, lw - x0, LED_B)
    return logo_art(L3, f, outline=(0, 0, 0), shadow=(8, 8, 10), sdx=2, sdy=2, ow=1)

LOGO = chrome_logo()

# ---------------------------------------------------------------- static layers
def layout(img, a=1.0):
    """empty panels (no content)."""
    img[0:20] = mix(img[0:20], np.array((14, 15, 18)), a)
    img[20] = mix(img[20], np.array((56, 58, 66)), a); img[21] = mix(img[21], np.array((8, 8, 10)), a)
    img[WY0:WY1, WX0:WX1] = mix(img[WY0:WY1, WX0:WX1], PANEL, a)
    img[WY0, WX0:WX1] = mix(img[WY0, WX0:WX1], np.array((10, 10, 12)), a)
    img[WY1 - 1, WX0:WX1] = mix(img[WY1 - 1, WX0:WX1], np.array((66, 68, 76)), a)

def cell_grid(img, a=1.0):
    for k in range(4):
        y = 122 + k * 13
        for s in range(16):
            x = 40 + s * 12
            img[y:y + 11, x:x + 11] = mix(img[y:y + 11, x:x + 11], np.array((30, 32, 37)), a)
            img[y + 10, x:x + 11] = mix(img[y + 10, x:x + 11], np.array((14, 14, 16)), a)

def key(img, x, y, c, lvl, a=1.0):
    c = np.array(c, float)
    base = c * (0.25 + 0.75 * lvl)
    sub = img[y:y + 13, x:x + 13]
    k = np.zeros((13, 13, 3)); k[:] = (10, 10, 12)
    k[1:12, 1:12] = base
    k[1, 2:11] = np.minimum(base + 60, 255)
    k[11, 2:11] = base * 0.6
    k[3:5, 3:10] = mix(base, np.minimum(base + 120, 255), np.clip((lvl - 0.4) / 0.6, 0, 1))
    img[y:y + 13, x:x + 13] = mix(sub, k, a)

PLAY = np.array([[1, 0, 0, 0], [1, 1, 0, 0], [1, 1, 1, 0], [1, 1, 1, 1], [1, 1, 1, 0], [1, 1, 0, 0], [1, 0, 0, 0]], bool)

def tblit(img, m, col, y, x, a=1.0):
    """text/sprite blit with opacity."""
    h, w = m.shape
    y0, x0, y1, x1 = max(0, y), max(0, x), min(H, y + h), min(W, x + w)
    if y1 <= y0 or x1 <= x0:
        return
    mm = m[y0 - y:y1 - y, x0 - x:x1 - x]
    sub = img[y0:y1, x0:x1]
    sub[mm] = mix(sub[mm], np.array(col, float), a)

# ---------------------------------------------------------------- main scene (after intro)
def scene(t, img, a_ui=1.0, logo=True):
    """t = seconds since song start (T_IN). write = 0..2B, lock at 2B."""
    tw = 2 * B
    s16 = tw / 16
    step = min(int(t / s16), 15) if t < tw else 15
    # header content
    hdr_a = sm(t / 0.16) * a_ui
    tblit(img, PLAY, mix(np.array((90, 30, 20)), LEDc, 0.6 + 0.4 * env(t % B, 0.02, 0.15)), 7, 6, hdr_a)
    tblit(img, text_mask('A1', RS), (200, 204, 212), 6, 16, hdr_a)
    bar, beat, six = 1, 1 + step // 4, 1 + step % 4
    tblit(img, text_mask(f'{bar}.{beat}.{six}', RS), (232, 234, 240), 6, 36, hdr_a)
    bpm = text_mask('125 BPM', RS)
    tblit(img, bpm, (200, 204, 212), 6, W - 6 - bpm.shape[1], hdr_a)
    bx = W - 14 - bpm.shape[1]
    e = env(t % B, 0.02, 0.12)
    img[7:13, bx:bx + 6] = mix(img[7:13, bx:bx + 6], mix(np.array((70, 22, 16)), LEDc, e), hdr_a)
    lv = 0.35 + 0.65 * env(t % (B / 2), 0.02, 0.10) if t < tw else env((t - tw) % B, 0.02, 0.18)
    for s in range(10):
        c = np.array((130, 240, 90) if s < 6 else ((255, 150, 40) if s < 8 else LED), float)
        on = np.clip(lv * 10 - s, 0, 1)
        img[8:12, 80 + s * 4:83 + s * 4] = mix(img[8:12, 80 + s * 4:83 + s * 4], c * (0.2 + 0.8 * on), hdr_a)
    # LED matrix with power-on wave and the playhead writing
    ph = t / tw * (gw + 1)
    lock = (t - tw) / 0.12 * (lw + 30) - 15 if t >= tw else -99
    kick = env((t - tw) % B, 0.02, 0.12) if t >= tw else 0.0
    for gy in range(gh):
        for gx in range(gw):
            x = LX + gx * 3; y = LY + gy * 3
            on = sm(t / 0.12 - (gx + gy * 2) / (gw + 2 * gh) * 1.0)
            if on <= 0:
                continue
            if x + 2 < LX + lock:
                c = DIM * (0.35 * kick)
                img[y:y + 2, x:x + 2] = mix(img[y:y + 2, x:x + 2], PANEL + c, 1)
                continue
            if L1[gy, gx] and gx < ph:
                hot = env((ph - gx) * tw / (gw + 1), 0.0, 0.07)
                c = mix(LEDc, WARM, hot)
                img[y:y + 2, x:x + 2] = c
                img[y, x] = mix(np.array((255, 170, 130)), np.array((255, 245, 235)), hot)
                if hot > 0.3:
                    for dx, dy in ((-1, 0), (2, 0), (0, -1), (0, 2), (-1, 1), (2, 1), (1, -1), (1, 2)):
                        img[y + dy, x + dx] = mix(img[y + dy, x + dx], LEDc * 0.7, hot * 0.6)
            else:
                img[y:y + 2, x:x + 2] = mix(PANEL, DIM, on)
    if t < tw:   # playhead: soft glowing ruler
        px_ = LX + int(ph * 3) - 1
        if WX0 < px_ < WX1 - 1:
            y0, y1 = WY0 + 6, WY1 - 6
            img[y0:y1, px_] = (255, 236, 220)
            img[y0:y1, px_ - 1] = mix(img[y0:y1, px_ - 1], LEDc, 0.55)
            img[y0:y1, px_ + 1] = mix(img[y0:y1, px_ + 1], LEDc, 0.35)
            img[y0:y1, px_ - 2] = mix(img[y0:y1, px_ - 2], LEDc, 0.2)
            for dy in range(3):
                img[WY0 + 2 + dy, px_ - 2 + dy:px_ + 3 - dy] = (255, 236, 220)
    else:        # chrome, revealed by a warm glowing lock wipe
        rgb, al, p = LOGO
        cut = int(lock) + p
        al2 = al.copy(); al2[:, max(0, cut):] = False
        if logo:
            blit(img, al2, rgb, LY - p, LX - p)
        for d in (range(8) if logo else []):      # glow edge: warm, fading
            xx = cut + d
            if 0 <= xx < al.shape[1]:
                col = al[:, xx]
                ys = np.where(col)[0] + LY - p
                img[ys, LX - p + xx] = mix(img[ys, LX - p + xx], WARM, 1 - d / 8)
        fl = env(t - tw, 0.02, 0.08) * 0.18   # soft warm flash
        img[WY0:WY1, WX0:WX1] = mix(img[WY0:WY1, WX0:WX1], WARM, fl)
    # lanes: notes record in with a soft attack, labels light on the hit
    for k, (nm, c, notes) in enumerate(LANES):
        y = 122 + k * 13
        c = np.array(c, float)
        lab = text_mask(nm, RS)
        la = sm((t - tw - k * 0.03) / 0.12)
        tblit(img, lab, mix(np.array((70, 72, 80)), c, la), y + 2, 6, a_ui * sm(t / 0.16 - k * 0.15))
        for s in notes:
            x = 40 + s * 12
            ts = (s + 0.5) * s16
            if t < ts:
                continue
            e = env(t - ts, 0.02, 0.10)
            hit = env(t - tw - s * 0.006, 0.02, 0.15) if t >= tw else 0
            lvl = 0.55 + 0.45 * max(e, hit)
            cc = c * lvl
            img[y + 2:y + 8, x + 2:x + 9] = cc
            img[y + 2, x + 2:x + 9] = np.minimum(cc + 70, 255)
        if t < tw:   # soft cursor column
            x = 40 + step * 12
            img[y:y + 11, x:x + 11] = mix(img[y:y + 11, x:x + 11], np.array((230, 232, 238)), 0.16)
    # step keys: fast soft chase while writing, soft swell on the hit
    for k in range(16):
        x = 1 + k * 15; y = 180
        if t < tw:
            lvl = env(t - k * s16, 0.03, 0.09) + (0.18 if t >= k * s16 else 0)
        else:
            lvl = env(t - tw - k * 0.012, 0.03, 0.2) * 0.9 + (0.35 if k % 4 == 0 else 0.12)
        key(img, x, y, KEYC[k], min(lvl, 1.0))
        n = text_mask(str(k + 1), RS)
        tblit(img, n, mix(np.array((84, 86, 94)), np.array((232, 234, 240)), min(lvl, 1)), 197, x + 7 - n.shape[1] // 2, a_ui * sm(t / 0.2 - k * 0.02))
    return img

# ---------------------------------------------------------------- intro
RULES = [(20, LED), (26, PART['909']), (113, PART['808']), (120, PART['303A']), (176, PART['303B']),
         (179, PART['BRK']), (193, LED)]

def copper(img, y, c, a=1.0, w=(0, W)):
    """90s copper bar: 5 rows of banded glow around row y."""
    c = np.array(c, float)
    prof = [(-2, 0.18), (-1, 0.55), (0, 1.0), (1, 0.55), (2, 0.18)]
    for dy, k in prof:
        yy = y + dy
        if 0 <= yy < H:
            col = c * k if dy else mix(c, np.array((255, 236, 220)), 0.45)
            img[yy, w[0]:w[1]] = mix(img[yy, w[0]:w[1]], col, a * (1 if dy == 0 else 0.9))

def intro(t, img):
    cy = 120
    p = t / T_IN
    if p < 0.25:                                        # LED glow fades in
        a = sm(p / 0.2)
        yy, xx = np.ogrid[-6:7, -6:7]
        g = np.clip(1 - np.hypot(yy, xx) / 6.5, 0, 1) ** 2 * a
        img[cy - 6:cy + 7, 114:127] = mix(img[cy - 6:cy + 7, 114:127], LEDc, g[..., None])
        img[cy - 1:cy + 1, 119:121] = mix(img[cy - 1:cy + 1, 119:121], np.array((255, 220, 200)), a)
        return img
    if p < 0.5:                                         # stretches into a copper bar
        k = sm((p - 0.25) / 0.22)
        hw = int(2 + 118 * k)
        copper(img, cy, LED, 1.0, (120 - hw, 120 + hw))
        return img
    if p < 0.75:                                        # splits into part-coloured copper rules
        k = sm((p - 0.5) / 0.22)
        for r, c in RULES:
            copper(img, int(round(cy + (r - cy) * k)), mix(LEDc, np.array(c, float), k))
        return img
    k = (p - 0.75) / 0.25                               # units flow open from their rules
    a = sm(k)
    layout(img, a)
    cell_grid(img, sm(k * 1.3 - 0.2))
    for j, (r, c) in enumerate(RULES):
        copper(img, r, c, 1 - sm(k * 1.4 - j * 0.04))
    for kk in range(16):                                # keys rise in, staggered on 32nds
        e = sm(k * 2.2 - kk * 0.06)
        if e > 0:
            key(img, 1 + kk * 15, 180 + int(round((1 - e) * 10)), KEYC[kk], 0.0, e)
    return img

# ---------------------------------------------------------------- outro
HKEYX = [5, 19, 33, 47, 62, 76, 90, 104, 119, 133, 147, 161, 176, 190, 204, 218]
EL = [((0, 0, 240, 22), (0, 0, 240, 35), 0.00, 0.55),
      ((4, 26, 232, 88), (0, 35, 240, 80), 0.05, 0.55)]
EL += [((5, 123 + 13 * k, 28, 9), (3 + round(21.5 * k), 115, 19, 11), 0.14 + 0.04 * k, 0.45) for k in range(4)]
EL += [((38, 121 + 13 * k, 196, 12), (0, 129 + 15 * k, 240, 15), 0.18 + 0.04 * k, 0.48) for k in range(4)]
EL += [((1 + 15 * k, 180, 13, 13), (HKEYX[k], 193, 11, 29), 0.22 + 0.026 * k, 0.4) for k in range(16)]
EL += [((0, 195, 240, 12), (0, 223, 240, 17), 0.45, 0.45)]

def crop_c(img, r, w, h):
    x, y, rw, rh = r
    cx, cy = x + rw / 2, y + rh / 2
    x0, y0 = int(round(cx - w / 2)), int(round(cy - h / 2))
    out = np.zeros((h, w, 3)); out[:] = img[y:y + rh, x:x + rw].reshape(-1, 3).mean(0)
    sx0, sy0 = max(x0, x, 0), max(y0, y, 0)
    sx1, sy1 = min(x0 + w, x + rw, W), min(y0 + h, y + rh, H)
    if sx1 > sx0 and sy1 > sy0:
        out[sy0 - y0:sy1 - y0, sx0 - x0:sx1 - x0] = img[sy0:sy1, sx0:sx1]
    return out

LCD = (124, 3, 84, 14)
LRGB, LAL, LP = LOGO
LRGBA = np.dstack([LRGB, LAL * 255.0]).astype(np.uint8)

def logo_at(img, cx, cy, w, tint, a=1.0):
    h = max(1, int(round(w * LRGBA.shape[0] / LRGBA.shape[1])))
    w = max(1, int(round(w)))
    im = Image.fromarray(LRGBA).resize((w, h), Image.BOX)
    arr = np.asarray(im).astype(float)
    al = arr[..., 3:4] / 255 * a
    rgb = mix(arr[..., :3], np.array((255, 96, 60)) * (0.6 + 0.4 * arr[..., :3] / 255), tint)
    x0, y0 = int(round(cx - w / 2)), int(round(cy - h / 2))
    xs0, ys0, xs1, ys1 = max(0, x0), max(0, y0), min(W, x0 + w), min(H, y0 + h)
    if xs1 <= xs0 or ys1 <= ys0:
        return
    sub = img[ys0:ys1, xs0:xs1]
    A = al[ys0 - y0:ys1 - y0, xs0 - x0:xs1 - x0]
    img[ys0:ys1, xs0:xs1] = sub * (1 - A) + rgb[ys0 - y0:ys1 - y0, xs0 - x0:xs1 - x0] * A

# ---- transfiguration: logo pixels -> readout pixels
TR = (118, 0, 96, 14)                     # readout region on the first screen
SX, SY = LX + lw / 2, LY + lh / 2
GX, GY, GW = 166, 22, 112                 # glide end: just under the readout, a bit wider than it
K0, K1 = 0.36, 0.86                       # outro fractions: glide ends, morph ends

def _logo_px(w):
    h = max(1, int(round(w * LRGBA.shape[0] / LRGBA.shape[1]))); w = int(round(w))
    arr = np.asarray(Image.fromarray(LRGBA).resize((w, h), Image.BOX)).astype(float)
    al = arr[..., 3] / 255
    rgb = mix(arr[..., :3], np.array((255, 96, 60)) * (0.6 + 0.4 * arr[..., :3] / 255), 0.35)
    ys, xs = np.where(al > 0.35)
    return xs + GX - w / 2, ys + GY - h / 2, rgb[ys, xs], al[ys, xs]

_reg = HOME[TR[1]:TR[1] + TR[3], TR[0]:TR[0] + TR[2]]
_lum = _reg @ np.array([0.3, 0.59, 0.11])
TY, TX = np.where(_lum > 55)
TC = _reg[TY, TX]
TX = TX + TR[0]; TY = TY + TR[1]
PX, PY, PC, PA = _logo_px(GW)
# left-to-right ordered mapping keeps letters flowing into the digits in reading order
_so = np.lexsort((PY, PX)); _to = np.lexsort((TY, TX))
PX, PY, PC, PA = PX[_so], PY[_so], PC[_so], PA[_so]
TXs, TYs, TCs = TX[_to], TY[_to], TC[_to]
_idx = np.minimum((np.arange(len(PX)) * len(TXs) / len(PX)).astype(int), len(TXs) - 1)
QX, QY, QC = TXs[_idx], TYs[_idx], TCs[_idx]
RANK = np.arange(len(PX)) / len(PX)
rng_t = np.random.default_rng(5)
ARC = rng_t.uniform(-6, 3, len(PX))
HOT = np.array((255, 176, 128), float)
QI = _to[_idx]                             # target pixel index for each particle
_bgm = _lum <= 55
BGC = _reg[_bgm].mean(0)

def arrival(m):
    d = np.clip((m - RANK * 0.35) / 0.55, 0, 1)
    a = np.zeros(len(TX))
    np.maximum.at(a, QI, sm((d - 0.75) / 0.25))
    return a

def mask_readout(out, k):
    e = k / 0.55
    c = 1.0 if e >= 1 else sm((e - 0.3) / 0.4)
    m = (k - K0) / (K1 - K0)
    a = arrival(m) if m > 0 else np.zeros(len(TX))
    out[TY, TX] = mix(out[TY, TX], BGC, (c * (1 - a))[:, None])


def transfig(out, m):
    """m: 0..1. Particles leave in reading order, glow hot in flight, cool into LED red."""
    acc = np.zeros((H, W, 3)); wsum = np.zeros((H, W))
    d = np.clip((m - RANK * 0.35) / 0.55, 0, 1)
    e = d * d * (3 - 2 * d)
    x = PX + (QX - PX) * e
    y = PY + (QY - PY) * e + np.sin(e * np.pi) * ARC
    heat = np.sin(np.clip(d, 0, 1) * np.pi)
    col = np.where(d[:, None] < 0.5, mix(PC, HOT, heat[:, None]), mix(QC, HOT, heat[:, None]))
    xi = np.clip(np.round(x).astype(int), 0, W - 1); yi = np.clip(np.round(y).astype(int), 0, H - 1)
    a = PA * (1 - sm((d - 0.85) / 0.15))
    np.add.at(acc, (yi, xi), col * a[:, None]); np.add.at(wsum, (yi, xi), a)
    fat = a * np.clip(1 - e * 1.6, 0, 1) * 0.6          # particles start as 2x2 and condense to 1 px
    for dy, dx in ((0, 1), (1, 0), (1, 1)):
        y2 = np.clip(yi + dy, 0, H - 1); x2 = np.clip(xi + dx, 0, W - 1)
        np.add.at(acc, (y2, x2), col * fat[:, None]); np.add.at(wsum, (y2, x2), fat)
    lit = wsum > 0
    pc = np.zeros((H, W, 3)); pc[lit] = acc[lit] / wsum[lit][:, None]
    cov = np.clip(wsum, 0, 1)[..., None]
    # soft bloom from the hot particles
    gl = np.zeros((H, W, 3)); gl[lit] = pc[lit] * (np.clip(wsum[lit], 0, 1) * heat.mean())[:, None]
    g4 = gl[::2, ::2]
    g4 = (g4 + np.roll(g4, 1, 0) + np.roll(g4, -1, 0) + np.roll(g4, 1, 1) + np.roll(g4, -1, 1)) / 5
    g = np.repeat(np.repeat(g4, 2, 0), 2, 1)[:H, :W]
    out[:] = np.minimum(out + g * 0.35, 255)
    out[:] = out * (1 - cov) + pc * cov
    return out

def outro(t, src_frozen):
    k = (t - T_OUT) / (T_END - T_OUT)
    src = src_frozen
    out = mix(np.repeat(np.repeat(BG[None, None], H, 0), W, 1), HOME, 0.0)
    out[:] = mix(BG, np.array((16, 20, 16), float), sm(k / 0.6))
    for (sr, dr, st, du) in EL:
        e = (k - st) / du
        if e <= 0:
            x, y, w, h = sr; out[y:y + h, x:x + w] = src[y:y + h, x:x + w]; continue
        if e >= 1:
            x, y, w, h = dr; out[y:y + h, x:x + w] = HOME[y:y + h, x:x + w]; continue
        f = eio(e)
        r = tuple(int(round(mix(sr[i], dr[i], f))) for i in range(4))
        x, y, w, h = r
        c = sm((e - 0.3) / 0.4)                    # content crossfade in the middle of the move
        A = crop_c(src, sr, w, h); Bc = crop_c(HOME, dr, w, h)
        blk = mix(A, Bc, c)
        y0, x0 = max(0, y), max(0, x)
        out[y0:y + h, x0:x + w] = blk[y0 - y:, x0 - x:]
    if k < K1 + 0.05:
        mask_readout(out, k)
    # logo glides down, then transfigures pixel by pixel into the BPM readout
    if k < K0:
        f = eio(k / K0)
        cx, cy = mix(SX, GX, f), mix(SY, GY, f) - np.sin(f * np.pi) * 10
        logo_at(out, cx, cy, mix(LRGBA.shape[1], GW, f), f * 0.35)
    else:
        transfig(out, (k - K0) / (K1 - K0))
    # anything left settles into the first screen softly
    out = mix(out, HOME, sm((k - 0.82) / 0.18))
    return out

# ---------------------------------------------------------------- outro v2: the intro in reverse, into the first screen
S_BANDS = [(0, 20, 20), (26, 113, 26), (120, 176, 120), (179, 208, 179)]     # (y0, y1, rule it closes into)
S_RULES = [(20, LED), (26, PART['909']), (113, PART['808']), (120, PART['303A']), (176, PART['303B']),
           (179, PART['BRK']), (208, LED)]
H_RULES = [19, 34, 114, 127, 191, 222, 239]
H_BANDS = [(0, 19), (19, 34), (34, 114), (114, 127), (127, 191), (222, 240)]
HKEYX = [5, 19, 33, 47, 62, 76, 90, 104, 119, 133, 147, 161, 176, 190, 204, 218]
HBG = np.array((16, 20, 16), float)

def outro2(t, src):
    k = (t - T_OUT) / (T_END - T_OUT)
    out = np.zeros((H, W, 3)); out[:] = mix(BG, HBG, sm((k - 0.3) / 0.2))
    # 1) splash rolls up into its rules, keys sink away (0.00 - 0.32)
    for j, (y0, y1, r) in enumerate(S_BANDS):
        c = sm((k - 0.03 * j) / 0.26)
        if c >= 1:
            continue
        h = int(round((y1 - y0) * (1 - c)))
        if j == 3:   # keys sink and fade, left to right
            for kk in range(16):
                ck = sm((k - kk * 0.008) / 0.24)
                x = 1 + kk * 15
                dy = int(round(ck * 10))
                blk = src[180:207, x:x + 14]
                ys = slice(180 + dy, min(H, 207 + dy))
                out[ys, x:x + 14] = mix(out[ys, x:x + 14], blk[:ys.stop - ys.start], 1 - ck)
            continue
        out[y0:y1] = mix(out[y0:y1], src[y0:y1], 1 - c)
    # 2) copper rules: glow up, glide to the first screen's lines (0.10 - 0.55), then cool off (0.55 - 0.9)
    gl = sm(k / 0.12) * (1 - sm((k - 0.55) / 0.3))
    mv = sm((k - 0.22) / 0.3)
    for j, ((sr, c), hr) in enumerate(zip(S_RULES, H_RULES)):
        y = int(round(mix(sr, hr, mv)))
        copper(out, y, c, gl)
    # 3) the first screen opens out of its rules (0.45 - 0.9), top to bottom
    for j, (y0, y1) in enumerate(H_BANDS):
        o = sm((k - 0.45 - 0.04 * j) / 0.3)
        if o <= 0:
            continue
        out[y0:y1] = mix(out[y0:y1], HOME[y0:y1], o)
    # keys rise in one by one (0.5 - 0.95)
    for kk in range(16):
        e = sm((k - 0.5 - kk * 0.014) / 0.22)
        if e <= 0:
            continue
        x = HKEYX[kk] - 1
        dy = int(round((1 - e) * 12))
        blk = HOME[191:222, x:x + 13]
        ys0 = 191 + dy
        n = min(H, ys0 + blk.shape[0]) - ys0
        out[ys0:ys0 + n, x:x + 13] = mix(out[ys0:ys0 + n, x:x + 13], blk[:n], e)
    # 4) settle exactly onto the first screen
    return mix(out, HOME, sm((k - 0.88) / 0.12))

# ---------------------------------------------------------------- render
def frame(t, logo=True):
    img = np.zeros((H, W, 3)); img[:] = 0
    if t < T_IN:
        return intro(t, img)
    img[:] = BG
    layout(img); cell_grid(img)
    return scene(t - T_IN, img, logo=logo)

if __name__ == '__main__':
    frames = []
    src = frame(T_OUT - 1e-6)
    for i in range(int(round((T_END + 0.6) * FPS))):
        t = i / FPS
        if t < T_OUT:
            frames.append(frame(t))
        elif t < T_END:
            frames.append(outro2(t, src))
        else:
            frames.append(HOME.copy())
    print(save(frames, 'C9_outro'))
