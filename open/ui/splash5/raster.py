"""A: Raster. Copper bars in part colours, interlaced scanline assembly, chrome logo."""
import numpy as np
from px import *

rng = np.random.default_rng(3)
LOGO = text_mask('REBORN-1', scale=3, gap=1)          # 48 x 213
LB = letter_boxes('REBORN-1', scale=3, gap=1)
lh, lw = LOGO.shape
LX, LY = (W - lw) // 2, 62

def logo_fill(shine):
    f = band_fill(lh, lw, CHROME_B, shine)
    x0 = LB[6][0] - 1
    f[:, x0:] = band_fill(lh, lw - x0, LED_B, None if shine is None else shine - x0)
    return f

STARS = [(rng.integers(0, W, 40), rng.integers(0, H, 40), sp, c) for sp, c in
         [(1, (60, 64, 80)), (2, (130, 136, 160)), (4, (230, 236, 255))]]

def bar(col, n=15):
    c = np.array(col, float)
    t = 1 - np.abs(np.linspace(-1, 1, n))
    pal = np.where(t[:, None] < 0.5, c * t[:, None] * 2, c + (255 - c) * (t[:, None] - 0.5) * 1.2)
    k = 5  # band to few levels
    return np.round(pal / 255 * k) / k * 255

BARS = [bar(c) for c in PARTS]
SUB = text_mask('GROOVEBOX', TMB)
CH = ['909', '808', '303A', '303B', 'BREAK']

frames = []
for i in range(NFR):
    t = i / FPS
    img = np.zeros((H, W, 3), float)
    img[:] = (4, 4, 8)
    # stars
    for xs, ys, sp, c in STARS:
        img[ys, (xs - int(i * sp)) % W] = c
    # copper bars: open from centre line during first beat
    op = ease_out(t / 0.5)
    for k, b in enumerate(BARS):
        ph = k * 1.25
        cy = 94 + np.sin(t * 3.1 + ph) * 60 * op + (k - 2) * 2 * (1 - op)
        if t > 2.0:                  # after hit: bars settle into a stacked horizon band
            s = ease_out((t - 2.0) / 0.6)
            cy = cy * (1 - s) + (LY + lh + 18 + k * 9) * s + np.sin(t * 4 + ph) * 3 * s
        y0 = int(round(cy)) - 7
        h = b.shape[0]
        for r in range(h):
            y = y0 + r
            if 0 <= y < H and (op >= 1 or abs(r - 7) <= op * 7):
                img[y, :] = b[r]
    # logo: interlaced scanline assembly until beat 4 (2.0 s)
    a = np.clip((t - 0.5) / 1.5, 0, 1)
    e = 1 - ease_out(a)
    shine = None
    if t > 2.1:
        shine = ((t - 2.1) % 1.0) * (lw + 120) - 60
    art = logo_art(LOGO, logo_fill(shine), outline=(0, 0, 0), shadow=(40, 22, 70), sdx=2, sdy=3, ow=1)
    rgb, al, p = art
    if t >= 0.5:
        shake = (rng.integers(-2, 3), rng.integers(-2, 3)) if 2.0 <= t < 2.16 else (0, 0)
        for r in range(rgb.shape[0]):
            off = int(round(e * (260 + 30 * np.sin(r * 0.4 + t * 9)) * (1 if r % 2 else -1)))
            wob = int(round(np.sin(r * 0.5 + t * 14) * 6 * e))
            y = LY - p + r + shake[0]
            if not 0 <= y < H:
                continue
            row_a = al[r]; row = rgb[r]
            xs = np.arange(rgb.shape[1]) + LX - p + off + wob + shake[1]
            ok = row_a & (xs >= 0) & (xs < W)
            img[y, xs[ok]] = row[ok]
    # hit flash
    if 2.0 <= t < 2.04:
        img[:] = 255
    elif 2.04 <= t < 2.12:
        img = 255 - img * 0.6
    # beat 5: part chips pop in on 16ths
    if t >= 2.5:
        x = 8; y = 178
        for k, (name, c) in enumerate(zip(CH, PARTS)):
            m = text_mask(name, RS)
            cw = m.shape[1] + 8
            if t >= 2.5 + k * 0.125:
                img[y:y + 14, x:x + cw] = c
                img[y, x:x + cw] = np.minimum(np.array(c) + 80, 255)
                img[y + 13, x:x + cw] = np.array(c) * 0.55
                blit(img, m, (12, 12, 16), y + 3, x + 4)
            x += cw + 4 + (2 if k < 4 else 0)
        sx = (W - SUB.shape[1]) // 2
        if t >= 3.0:
            n = int((t - 3.0) / 0.0625) + 1
            m = text_mask('GROOVEBOX'[:min(n, 9)], TMB, crop=False)
            blit(img, m, (232, 236, 244), 202, sx)
            if n < 10 and (i % 2 == 0):
                img[204:214, sx + m.shape[1]:sx + m.shape[1] + 5] = LED
    frames.append(img)
print(save(frames, 'A_raster'))
