"""C5: refined Morph outro. Units close like shutters, travel, reopen on the first screen;
pixels never scale. The logo steps 3x -> 2x -> 1x (real renders) into the LED readout."""
import numpy as np
import seqcore
from seq4 import *

def art_at(scale):
    m = text_mask('REBORN-1', scale=scale, gap=1)
    lb = letter_boxes('REBORN-1', scale=scale, gap=1)
    h, w = m.shape
    f = band_fill(h, w, CHROME_B)
    x0 = lb[6][0] - 1
    f[:, x0:] = band_fill(h, w - x0, LED_B)
    return logo_art(m, f, outline=(0, 0, 0), shadow=(8, 8, 10) if scale > 1 else None, sdx=scale - 1 or 1,
                    sdy=scale - 1 or 1, ow=1)

ARTS = {s: art_at(s) for s in (3, 2, 1)}
LCDC = (LCD[0] + LCD[2] / 2, LCD[1] + LCD[3] / 2)
SRC_C = (LX + lw / 2, LY + lh / 2)
RAIL_HI, RAIL_LO = (236, 238, 242), (60, 62, 70)

def unit_rows(img, c0, c1, h):
    """the h rows of band [c0,c1) around its centre (crisp crop)."""
    cy = (c0 + c1) / 2
    a = int(round(cy - h / 2)); a = max(c0, min(a, c1 - h))
    return img[a:a + h]

def outro_morph2(t, i):
    k = (t - T_OUT) / D
    seqcore.NO_LOGO = True
    src = splash(t, i)
    seqcore.NO_LOGO = False
    out = np.zeros((H, W, 3)); out[:] = (8, 8, 10)
    out[2::3] = (4, 4, 5); out[:, 2::3] = (4, 4, 5)
    for j, ((s0, s1), (d0, d1)) in enumerate(zip(SRC, DST)):
        kj = np.clip((k - 0.07 * j) / 0.68, 0, 1)
        move = ease_io(kj)
        cy = (s0 + s1) / 2 + ((d0 + d1) / 2 - (s0 + s1) / 2) * move
        if kj < 0.4:                       # shutter closes on the splash unit
            e = ease_io(kj / 0.4)
            h = max(2, int(round((s1 - s0) * (1 - e))))
            band = unit_rows(src, s0, s1, min(h, s1 - s0)).copy()
        else:                              # reopens on the first-screen unit, slight overshoot
            e = ease_out_back((kj - 0.4) / 0.6, 1.1)
            h = max(2, int(round((d1 - d0) * e)))
            band = unit_rows(HOME, d0, d1, min(h, d1 - d0)).copy()
            if h > d1 - d0:                # overshoot: extend with rails
                extra = h - (d1 - d0)
                band = np.concatenate([np.repeat(band[:1], extra // 2, 0), band,
                                       np.repeat(band[-1:], extra - extra // 2, 0)])
        h = band.shape[0]
        open_full = (kj >= 1) or (kj == 0)
        if not open_full:
            if h <= 3:                     # closed: a lit bar
                band[:] = (255, 255, 255)
                band[-1] = LED
            else:
                band[0] = RAIL_HI; band[-1] = RAIL_LO
        y0 = int(round(cy - h / 2))
        if kj >= 1:
            y0 = d0
        elif kj == 0:
            y0 = s0
        ys = np.arange(h) + y0
        ok = (ys >= 0) & (ys < H)
        out[ys[ok]] = band[ok]
    # logo: arcs to the LED readout, stepping through crisp 3x / 2x / 1x renders on 32nds
    f = ease_io(k / 0.56)
    if f < 1:
        s = 3 if f < 0.3 else (2 if f < 0.62 else 1)
        rgb, al, p = ARTS[s]
        cx = SRC_C[0] + (LCDC[0] - SRC_C[0]) * f
        cyl = SRC_C[1] + (LCDC[1] - SRC_C[1]) * f - np.sin(f * np.pi) * 18
        blit(out, al, rgb, int(round(cyl - al.shape[0] / 2)), int(round(cx - al.shape[1] / 2)))
    elif k < 0.56 + 0.1:                   # lands: readout flashes LED-hot for 2 frames, then cools
        x, y, w, h = LCD
        hot = (k - 0.56) / 0.1
        c = np.array((255, 236, 220)) if hot < 0.5 else np.array((255, 120, 90))
        a = 0.8 if hot < 0.5 else 0.45
        out[y:y + h, x:x + w] = out[y:y + h, x:x + w] * (1 - a) + c * a
        out[y - 1, x:x + w] = (255, 255, 255); out[y + h, x:x + w] = (255, 255, 255)
    return out

if __name__ == '__main__':
    render('C5_morph', outro_morph2)
