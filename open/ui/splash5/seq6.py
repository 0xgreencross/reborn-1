"""C6: Morph v3. Every splash element travels into its counterpart on the first screen:
header -> header, LED window -> knob panel, lane labels -> instrument tabs, lanes -> step grid,
step keys -> step keys (left to right on the beat grid), logo -> LED readout. Pixel-exact, no white lines."""
import numpy as np
import seqcore
from seq4 import splash, HOME, LCD, T_IN, T_HIT, B, ease_io, save
from seq5 import ARTS, LCDC, SRC_C
from px import *

T_OUT = T_HIT + B            # one beat of chrome, then hand over
T_END = 3.0
D = T_END - T_OUT
HBG = np.array((16, 20, 16), float)
SBG = np.array((22, 23, 27), float)

HKEYX = [5, 19, 33, 47, 62, 76, 90, 104, 119, 133, 147, 161, 176, 190, 204, 218]
EL = []      # (src rect, dst rect, start, dur)  rects = (x, y, w, h); times as fractions of D
EL.append(((0, 0, 240, 22), (0, 0, 240, 35), 0.00, 0.50))          # header
EL.append(((4, 26, 232, 88), (0, 35, 240, 80), 0.06, 0.50))         # LED window -> knob panel
for k in range(4):                                                  # lane labels -> instrument tabs
    EL.append(((5, 123 + 13 * k, 28, 9), (3 + round(21.5 * k), 115, 19, 11), 0.14 + 0.04 * k, 0.42))
for k in range(4):                                                  # lanes -> step grid bands
    EL.append(((38, 121 + 13 * k, 196, 12), (0, 129 + 15 * k, 240, 15), 0.18 + 0.04 * k, 0.45))
for k in range(16):                                                 # keys -> keys, left to right
    EL.append(((1 + 15 * k, 180, 13, 13), (HKEYX[k], 193, 11, 29), 0.22 + 0.028 * k, 0.36))
EL.append(((0, 195, 240, 12), (0, 223, 240, 17), 0.50, 0.42))       # key numbers -> parameter line

def mean_col(img, r):
    x, y, w, h = r
    return img[y:y + h, x:x + w].reshape(-1, 3).mean(0)

def lerp_r(a, b, f):
    return tuple(int(round(a[i] + (b[i] - a[i]) * f)) for i in range(4))

def flat(out, r, col):
    x, y, w, h = r
    if w < 1 or h < 1:
        return
    x0, y0, x1, y1 = max(0, x), max(0, y), min(W, x + w), min(H, y + h)
    out[y0:y1, x0:x1] = col
    if h > 3:                                   # pixel bevel from the unit's own colour
        if y0 == y: out[y0, x0:x1] = np.minimum(col * 1.3 + 12, 255)
        if y1 == y + h: out[y1 - 1, x0:x1] = col * 0.55
    if w > 3:
        if x0 == x: out[y0:y1, x0] = np.minimum(col * 1.15 + 6, 255)
        if x1 == x + w: out[y0:y1, x1 - 1] = col * 0.7

def outro(t, i):
    k = (t - T_OUT) / D
    seqcore.NO_LOGO = True
    src = splash(T_OUT, i)       # freeze the splash at hand-over: no more motion underneath
    seqcore.NO_LOGO = False
    # background: splash bg -> first-screen bg in 3 banded steps
    out = np.zeros((H, W, 3)); out[:] = SBG + (HBG - SBG) * (np.floor(np.clip(k / 0.5, 0, 1) * 3) / 3)
    # keep everything that isn't an element in place until the very end
    late = []
    for (sr, dr, st, du) in EL:
        e = (k - st) / du
        if e <= 0:
            x, y, w, h = sr
            out[y:y + h, x:x + w] = src[y:y + h, x:x + w]
            continue
        if e >= 1:
            late.append(dr)
            continue
        cs, cd = mean_col(src, sr), mean_col(HOME, dr)
        if e < 0.1:                             # lift: crisp source, 1 px up
            x, y, w, h = sr
            yy = max(0, y - 1)
            out[yy:yy + h, x:x + w] = src[y:y + h, x:x + w]
        elif e < 0.78:                          # travel: flat unit, eased, colour in bands
            f = ease_io((e - 0.1) / 0.68)
            r = lerp_r(sr, dr, f)
            col = cs + (cd - cs) * (np.floor(f * 4) / 4)
            flat(out, r, col)
        elif e < 0.86:                          # land: the unit lights up once
            big = dr[2] * dr[3] > 1500
            flat(out, dr, cd if big else np.minimum(cd * 1.25 + 28, 255))
        else:                                   # first-screen pixels, crisp
            x, y, w, h = dr
            out[y:y + h, x:x + w] = HOME[y:y + h, x:x + w]
    for (x, y, w, h) in late:
        out[y:y + h, x:x + w] = HOME[y:y + h, x:x + w]
    # everything else of the first screen (rails, gaps) settles in over the last 15 %
    if k > 0.94:
        cov = np.zeros((H, W), bool)
        for (x, y, w, h) in late:
            cov[y:y + h, x:x + w] = True
        out[~cov] = HOME[~cov]
    # logo arcs into the LED readout through crisp 3x / 2x / 1x renders
    f = ease_io(k / 0.5)
    if f < 1:
        s = 3 if f < 0.3 else (2 if f < 0.62 else 1)
        rgb, al, p = ARTS[s]
        cx = SRC_C[0] + (LCDC[0] - SRC_C[0]) * f
        cy = SRC_C[1] + (LCDC[1] - SRC_C[1]) * f - np.sin(f * np.pi) * 18
        blit(out, al, rgb, int(round(cy - al.shape[0] / 2)), int(round(cx - al.shape[1] / 2)))
    elif k < 0.62:                              # lands: readout glows LED-hot, then cools
        x, y, w, h = LCD
        hot = (k - 0.5) / 0.12
        a = 0.75 if hot < 0.5 else 0.4
        out[y:y + h, x:x + w] = out[y:y + h, x:x + w] * (1 - a) + np.array((255, 96, 60)) * a
    return out

if __name__ == '__main__':
    frames = []
    for i in range(int(round((T_END + 0.6) * FPS))):
        t = i / FPS
        if t < T_OUT:
            frames.append(splash(t, i))
        elif t < T_END:
            frames.append(outro(t, i))
        else:
            frames.append(HOME.copy())
    print(save(frames, 'C6_morph'))
