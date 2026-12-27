"""C4: Sequencer splash in 3.0 s at 125 BPM with three crafted outros into the first firmware screen."""
import numpy as np
import seqcore
from seqcore import *

T_IN = B                      # 1 beat intro
T_HIT = T_IN + 2 * B          # beat 3: lock to chrome
T_OUT = T_HIT + 1.5 * B       # outro start
T_END = 3.0
D = T_END - T_OUT

def splash(t, i):
    if t < T_IN:
        return intro(t * 2, i)
    if t < T_HIT:
        return scene((t - T_IN) * K * 2, i)
    return scene(2.0 + (t - T_HIT) * K, i)

# rect pairs: splash band -> first-screen band (y0, y1)
SRC = [(0, 22), (22, 118), (118, 178), (178, 208), (208, 240)]
DST = [(0, 35), (35, 128), (128, 192), (192, 223), (223, 240)]

def ease_io(x):
    x = np.clip(x, 0, 1)
    return x * x * (3 - 2 * x)

def dither_mix(a, b, k, oy=0):
    m = bayer(a.shape[0], a.shape[1], 0, oy) < np.clip(k, 0, 1)
    o = a.copy(); o[m] = b[m]
    return o

def vscale(img, h):
    h = max(1, int(round(h)))
    yi = (np.arange(h) * img.shape[0] / h).astype(int)
    return img[yi]

# ---------- outro 1: Morph
LOGO_ART = logo_art(L3, logo_fill(None), outline=(0, 0, 0), shadow=None, ow=1)
LCD = (124, 3, 84, 14)        # first screen's LED readout (x, y, w, h)

def outro_morph(t, i):
    k = (t - T_OUT) / D
    seqcore.NO_LOGO = True
    src = splash(t, i)
    seqcore.NO_LOGO = False
    out = np.zeros((H, W, 3)); out[:] = (6, 6, 8)
    out[2::3] = 0; out[:, 2::3] = 0
    for j, ((s0, s1), (d0, d1)) in enumerate(zip(SRC, DST)):
        kj = np.clip((k - 0.05 * j) / 0.8, 0, 1)
        pos = ease_out_back(kj, 1.4)
        sq = 1 - 0.5 * np.sin(np.pi * np.clip(kj / 0.9, 0, 1))      # units squash apart, then re-open
        cy = (s0 + s1) / 2 + ((d0 + d1) / 2 - (s0 + s1) / 2) * pos
        hh = ((s1 - s0) + ((d1 - d0) - (s1 - s0)) * pos) * sq
        swap = 0.45
        if kj < swap:
            band = vscale(src[s0:s1], hh)
        else:
            new = vscale(HOME[d0:d1], hh)
            old = vscale(src[s0:s1], hh)
            w = np.clip((kj - swap) / 0.15, 0, 1)                       # top-down wipe with a white line
            cut = int(w * new.shape[0])
            band = old.copy(); band[:cut] = new[:cut]
            if cut < new.shape[0]:
                band[cut] = (255, 255, 255)
        y0 = int(round(cy - band.shape[0] / 2))
        ys = np.arange(band.shape[0]) + y0
        ok = (ys >= 0) & (ys < H)
        out[ys[ok]] = band[ok]
        if sq < 0.95 and band.shape[0] > 2:                               # unit edges like rack rails
            for yy, c in ((y0, (230, 232, 238)), (y0 + band.shape[0] - 1, (70, 72, 80))):
                if 0 <= yy < H:
                    out[yy] = c
    # chrome logo lifts out and flies into the LED readout
    rgb, al, p = LOGO_ART
    f = ease_io(k / 0.6)
    if f < 1:
        sx = 1 + (LCD[2] / rgb.shape[1] - 1) * f
        sy = 1 + (LCD[3] / rgb.shape[0] - 1) * f
        nw, nh = max(1, int(rgb.shape[1] * sx)), max(1, int(rgb.shape[0] * sy))
        yi = (np.arange(nh) * rgb.shape[0] / nh).astype(int); xi = (np.arange(nw) * rgb.shape[1] / nw).astype(int)
        x = (LX - p) + (LCD[0] - (LX - p)) * f; y = (LY - p) + (LCD[1] - (LY - p)) * f - np.sin(f * np.pi) * 14
        blit(out, al[yi][:, xi], rgb[yi][:, xi], int(y), int(x))
    elif k < 0.72:
        x, y, w, h = LCD
        out[y:y + h, x:x + w] = out[y:y + h, x:x + w] * 0.3 + np.array((255, 120, 90)) * 0.7
    return out

# ---------- outro 2: Playhead scan
LEDPAL = np.array([(34, 12, 10), (96, 22, 14), (170, 36, 20), (255, 59, 34), (255, 150, 110), (255, 230, 210)], float)

def leds(img, tint=True):
    """3x3 cells: 2x2 dot, black gaps; tint maps cell brightness onto the LED red ramp."""
    h, w = img.shape[:2]
    c = img[:h - h % 3, :w - w % 3].reshape(h // 3, 3, w // 3, 3, 3).mean(axis=(1, 3))
    if tint:
        lum = (c @ np.array([0.3, 0.59, 0.11])) / 255
        c = LEDPAL[np.clip((lum * 1.25 * (len(LEDPAL) - 1)).astype(int), 0, len(LEDPAL) - 1)]
    o = np.zeros_like(img)
    big = np.repeat(np.repeat(c, 3, 0), 3, 1)
    o[:big.shape[0], :big.shape[1]] = big
    o[2::3] = 0; o[:, 2::3] = 0
    return o

HOME_LED = leds(HOME)

def outro_scan(t, i):
    k = (t - T_OUT) / D
    img = splash(t, i)
    px_ = int(-30 + (W + 60) * ease_io(k / 0.85))
    xs = np.arange(W)
    zone_full = xs < px_ - 30
    zone_led = (xs >= px_ - 30) & (xs < px_ - 4)
    zone_hot = (xs >= px_ - 4) & (xs < px_)
    img[:, zone_full] = HOME[:, zone_full]
    img[:, zone_led] = HOME_LED[:, zone_led]
    img[:, zone_hot] = HOME[:, zone_hot] * 0.3 + 178
    if 0 <= px_ < W:
        img[:, px_] = (255, 255, 255)
        if px_ + 1 < W:
            img[:, px_ + 1] = (130, 132, 140)
        img[:, max(0, px_ - 1)] = (255, 255, 255)
        for dy in range(4):
            img[dy, max(0, px_ - 3 + dy):min(W, px_ + 4 - dy)] = (255, 255, 255)
            img[H - 1 - dy, max(0, px_ - 3 + dy):min(W, px_ + 4 - dy)] = (255, 255, 255)
    return img

# ---------- outro 3: LED mosaic
def blocks(img):
    h, w = img.shape[:2]
    c = img[:h - h % 3, :w - w % 3].reshape(h // 3, 3, w // 3, 3, 3).mean(axis=(1, 3))
    o = img.copy()
    big = np.repeat(np.repeat(c, 3, 0), 3, 1); o[:big.shape[0], :big.shape[1]] = big
    return o

CY, CX = np.mgrid[0:H, 0:W]
RAD = np.hypot((CY // 3) * 3 - 70, (CX // 3) * 3 - 204) / 270   # wave starts at the logo's -1

def outro_mosaic(t, i):
    k = (t - T_OUT) / D
    a = splash(t, i)
    if k < 0.2:                                   # full -> blocks -> LED dots
        s = k / 0.2
        return a if s < 0.33 else (blocks(a) if s < 0.66 else leds(a, False))
    if k < 0.8:                                   # radial wave recolours dots on 32nds
        s = np.floor((k - 0.2) / 0.6 * 12) / 12
        la, lb = leds(a, False), leds(HOME, False)
        done = RAD < s * 1.15 - 0.1
        edge = (RAD >= s * 1.15 - 0.1) & (RAD < s * 1.15 - 0.07)
        o = la.copy(); o[done] = lb[done]
        o[edge & (lb.sum(-1) > 0)] = (255, 255, 255)
        pre = RAD >= s * 1.15 - 0.07
        o[pre] = leds(a, False)[pre]
        return np.minimum(o, 255)
    s = (k - 0.8) / 0.2                           # dots -> blocks -> full
    return leds(HOME, False) if s < 0.33 else (blocks(HOME) if s < 0.66 else HOME.copy())

OUTROS = {'C4_morph': outro_morph, 'C4_scan': outro_scan, 'C4_mosaic': outro_mosaic}
HOLD = 0.6     # preview only: the first screen held after the splash ends

def render(name, fn):
    frames = []
    for i in range(int(round((T_END + HOLD) * FPS))):
        t = i / FPS
        if t < T_OUT:
            frames.append(splash(t, i))
        elif t < T_END:
            frames.append(fn(t, i))
        else:
            frames.append(HOME.copy())
    print(save(frames, name))

if __name__ == '__main__':
    for name, fn in OUTROS.items():
        render(name, fn)
