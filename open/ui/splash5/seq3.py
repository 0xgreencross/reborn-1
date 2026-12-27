"""C3: Sequencer, pushed. Playhead records the logo + 4 part lanes, LED->chrome wipe lock,
playhead becomes the shine, kick pulses."""
import numpy as np
from px import *

L1 = text_mask('REBORN-1', scale=1, gap=1)     # 16 x 71
L3 = text_mask('REBORN-1', scale=3, gap=1)     # 48 x 213
LB = letter_boxes('REBORN-1', scale=3, gap=1)
gh, gw = L1.shape
lh, lw = L3.shape
LX, LY = (W - lw) // 2, 46
WY0, WY1 = 26, 114

BG = (22, 23, 27)
PANEL = (32, 34, 39)
DIM = np.array((50, 20, 16), float)
LANES = [('909', PART['909'], [0, 4, 8, 12]),
         ('808', PART['808'], [4, 10, 12, 15]),
         ('303A', PART['303A'], [0, 2, 3, 6, 7, 9, 11, 14]),
         ('303B', PART['303B'], [1, 5, 8, 10, 13, 15])]
KEYC = [PART['909']] * 4 + [PART['808']] * 4 + [PART['303A']] * 4 + [PART['303B']] * 4

def logo_fill(shine_x=None):
    f = band_fill(lh, lw, CHROME_B)
    x0 = LB[6][0] - 1
    f[:, x0:] = band_fill(lh, lw - x0, LED_B)
    if shine_x is not None:                     # playhead shine: vertical bright column
        xx = np.arange(lw)
        k = np.clip(1.4 - np.abs(xx - shine_x) / 6, 0, 1)
        k = np.floor(k * 3) / 3
        f = f + (255 - f) * k[None, :, None]
    return f

def key(img, x, y, c, lvl):
    c = np.array(c, float)
    base = c * (0.25 + 0.75 * lvl)
    img[y:y + 13, x:x + 13] = (10, 10, 12)
    img[y + 1:y + 12, x + 1:x + 12] = base
    img[y + 1, x + 2:x + 11] = np.minimum(base + 60, 255)
    img[y + 11, x + 2:x + 11] = base * 0.6
    if lvl > 0.6:
        img[y + 3:y + 5, x + 3:x + 10] = np.minimum(base + 120, 255)

PLAY = np.array([[1, 0, 0, 0], [1, 1, 0, 0], [1, 1, 1, 0], [1, 1, 1, 1], [1, 1, 1, 0], [1, 1, 0, 0], [1, 0, 0, 0]], bool)

def header(img, t, step):
    img[0:20] = (14, 15, 18); img[20] = (56, 58, 66); img[21] = (8, 8, 10)
    if t < 0.15:
        return
    blit(img, PLAY, LED if t < 2.0 or (t * 4) % 1 < 0.5 else (255, 140, 110), 7, 6)
    blit(img, text_mask('A1', RS), (200, 204, 212), 6, 16)
    bar = 1 + step // 16; beat = 1 + (step // 4) % 4; six = 1 + step % 4
    pos = text_mask(f'{bar}.{beat}.{six}', RS)
    blit(img, pos, (232, 234, 240), 6, 36)
    bpm = text_mask('125 BPM', RS)
    blit(img, bpm, (200, 204, 212), 6, W - 6 - bpm.shape[1])
    on = (t * 2) % 1 < 0.2
    bx = W - 14 - bpm.shape[1]
    img[7:13, bx:bx + 6] = LED if on else (70, 22, 16)
    if on:
        img[6, bx + 1:bx + 5] = (255, 150, 120)
    # mini VU (kick pulse) next to position
    lv = max(0.0, 1 - ((t * 2) % 1) * 2.2) if t >= 2.0 else (0.3 + 0.3 * ((t * 8) % 1) if t > 0.2 else 0)
    for s in range(10):
        c = (130, 240, 90) if s < 6 else ((255, 150, 40) if s < 8 else LED)
        img[8:12, 80 + s * 4:83 + s * 4] = c if s < lv * 10 else np.array(c) * 0.2

def scene(t, i):
    img = np.zeros((H, W, 3), float); img[:] = BG
    step = int(t / 0.125)
    header(img, t, step)
    # matrix window
    img[WY0:WY1, 4:236] = PANEL
    img[WY0, 4:236] = (10, 10, 12); img[WY1 - 1, 4:236] = (66, 68, 76)
    kick = max(0.0, 1 - ((t * 2) % 1) * 3) if t >= 2.0 else 0.0
    ph = t / 2.0 * (gw + 1)
    wipe = (t - 2.0) / 0.24 * (lw + 24) - 12 if t >= 2.0 else -99
    # LED matrix cells (power-on diagonal wave in the first 0.4 s)
    for gy in range(gh):
        for gx in range(gw):
            x = LX + gx * 3; y = LY + gy * 3
            if (gx + gy * 2) / (gw + 2 * gh) > t / 0.4:
                continue
            if x + 3 < LX + wipe:          # already converted: drawn by chrome below
                if kick > 0.34:
                    img[y:y + 2, x:x + 2] = DIM * (0.6 + 1.6 * kick)
                continue
            if L1[gy, gx] and gx < ph:
                hot = ph - gx < 2
                img[y:y + 2, x:x + 2] = (255, 225, 200) if hot else LED
                img[y, x] = (255, 255, 255) if hot else (255, 170, 130)
                if hot:                   # halo
                    for dx, dy in ((-1, 0), (2, 0), (0, -1), (0, 2)):
                        img[y + dy, x + dx] = (180, 60, 40)
            else:
                img[y:y + 2, x:x + 2] = DIM
    if t < 2.0:
        px_ = LX + int(ph) * 3 - 1
        if px_ < LX + lw + 3 and t > 0.05:
            img[WY0 + 6:WY1 - 6, px_:px_ + 1] = (255, 255, 255)
            img[WY0 + 6:WY1 - 6, px_ - 1] = (120, 122, 132)
            blit(img, np.tri(4, 7, 3, dtype=bool)[:, ::-1] & np.tri(4, 7, 3, dtype=bool), (255, 255, 255), WY0 + 2, px_ - 3)
    else:
        # chrome, revealed by a left-to-right lock wipe with a white leading edge
        bump = -1 if kick > 0.6 else 0
        sx = None
        if t >= 2.25:
            sx = ((t - 2.25) % 2.0) / 2.0 * (lw + 20) - 10
        art = logo_art(L3, logo_fill(sx), outline=(0, 0, 0), shadow=(8, 8, 10), sdx=2, sdy=2, ow=1)
        rgb, al, p = art
        cutx = int(wipe) + p
        al2 = al.copy(); al2[:, max(0, cutx):] = False
        put(img, (rgb, al2, p), LY + bump, LX)
        edge = np.zeros_like(al); edge[:, max(0, cutx):max(0, cutx + 8)] = al[:, max(0, cutx):max(0, cutx + 8)]
        blit(img, edge, (255, 255, 255), LY - p + bump, LX - p)
        if 2.0 <= t < 2.04:
            img[WY0:WY1, 4:236] = img[WY0:WY1, 4:236] * 0.4 + 153
        if sx is not None:                  # playhead markers ride on the shine
            mx = LX + int(sx)
            if 4 < mx < 236:
                img[WY0 + 2:WY0 + 5, mx - 1:mx + 2] = (255, 255, 255)
                img[WY1 - 5:WY1 - 2, mx - 1:mx + 2] = (255, 255, 255)
    # shake on the hit
    if 2.0 <= t < 2.12:
        d = 2 if t < 2.06 else 1
        img[22:] = np.roll(img[22:], d if i % 2 else -d, axis=1)
    # part lanes: notes record in as the playhead passes
    for k, (nm, c, notes) in enumerate(LANES):
        y = 122 + k * 13
        c = np.array(c, float)
        hit = t >= 2.5 and t < 2.62
        lab = text_mask(nm, RS)
        lab_on = t >= 2.0 + k * 0.0625
        blit(img, lab, c if lab_on else (70, 72, 80), y + 2, 6)
        for s in range(16):
            x = 40 + s * 12
            img[y:y + 11, x:x + 11] = (30, 32, 37)
            img[y + 10, x:x + 11] = (14, 14, 16)
            rec = s in notes and (t >= 2.0 or s < step or (t < 2.0 and s == step))
            cur = (step % 16 == s) and t > 0.1
            if rec:
                lv = 1.0 if (cur or hit) else 0.55
                img[y + 2:y + 8, x + 2:x + 9] = c * lv
                img[y + 2, x + 2:x + 9] = np.minimum(c * lv + 70, 255)
            if cur:
                img[y:y + 11, x] = (230, 232, 238); img[y:y + 11, x + 10] = (230, 232, 238)
    # step keys
    for k in range(16):
        x = 1 + k * 15; y = 180
        if t < 2.0:
            lvl = 1.0 if k == step else (0.4 if k < step else 0.0)
        elif t < 2.12 or 2.5 <= t < 2.56:
            lvl = 1.0
        else:
            s = step % 16
            lvl = 1.0 if k == s else (0.45 if k % 4 == 0 else 0.0)
        key(img, x, y, KEYC[k], lvl)
        n = text_mask(str(k + 1), RS)
        blit(img, n, (84, 86, 94) if lvl < 1 else (232, 234, 240), 197, x + 7 - n.shape[1] // 2)
    # subtitle
    if t >= 2.75:
        full = text_mask('GROOVEBOX', TMB, crop=False)
        n = int((t - 2.75) / 0.0625) + 1
        m = full[:, :min(full.shape[1], n * 6)] if n < 9 else full
        x0 = (W - full.shape[1]) // 2
        blit(img, m, (236, 238, 244), 219, x0)
        if n < 10 and i % 2 == 0:
            img[220:229, x0 + m.shape[1] + 1:x0 + m.shape[1] + 6] = LED
    return img


# ---------------------------------------------------------------- C3 driver
# 125 BPM to match the firmware's default tempo; scene() timeline is in 120-BPM seconds.
from PIL import Image
K = 125 / 120
B = 60 / 125                       # one beat in seconds
HOME = np.asarray(Image.open(__file__.replace('seq3.py', 'boot_home.png')).convert('RGB')).astype(float)
L0 = scene(-0.2, 0)                # empty layout
ROWS = [0, 20, 26, 113, 122, 174, 180, 193]   # layout rules the line splits into

def intro(t, i):
    img = np.zeros((H, W, 3))
    cy = 120
    if t < B * 0.5:                              # red LED fades in at centre (banded)
        a = np.floor(min(t / (B * 0.4), 1) * 4) / 4
        img[cy - 1:cy + 1, 119:121] = np.array(LED) * a
        if a >= 1:
            img[cy - 2, 119:121] = img[cy + 1, 119:121] = np.array(LED) * 0.4
            img[cy - 1:cy + 1, 118] = img[cy - 1:cy + 1, 121] = np.array(LED) * 0.4
    elif t < B:                                  # dot stretches into a full-width scan line
        k = ease_out((t - B * 0.5) / (B * 0.5))
        hw = int(1 + 119 * k)
        img[cy - 1:cy + 1, 120 - hw:120 + hw] = LED
        img[cy, 120 - hw:120 + hw] = (255, 220, 200)
        img[cy - 1:cy + 1, max(0, 120 - hw - 2):120 - hw] = (255, 255, 255)
        img[cy - 1:cy + 1, 120 + hw:min(W, 120 + hw + 2)] = (255, 255, 255)
    elif t < B * 1.5:                            # line splits into the layout rules
        k = ease_out((t - B) / (B * 0.5))
        for r in ROWS:
            y = int(round(cy + (r - cy) * k))
            img[y] = (255, 255, 255) if k < 1 else (140, 142, 150)
            if y + 1 < H:
                img[y + 1] = np.array(LED) * (1 - k) + 30
    else:                                        # bands fill between the rules, top-down on 16ths
        k = (t - B * 1.5) / (B * 0.5)
        n = int(k * 8) + 1
        edges = ROWS + [H]
        for j in range(len(ROWS)):
            if j < n:
                img[edges[j]:edges[j + 1]] = L0[edges[j]:edges[j + 1]]
            else:
                img[edges[j]] = (140, 142, 150)
        if n <= len(ROWS) and n > 0:             # white edge on the newest band
            img[edges[min(n, len(ROWS)) - 1]] = (255, 255, 255)
    return img

def outro(t, i, u):
    img = scene(u, i)
    k = (t - T_OUT) / (B * 2)                    # 16 columns on 32nds over 2 beats
    n = int(k * 16)
    for c in range(16):
        x0, x1 = c * 15, min(W, c * 15 + 15)
        if c < n:
            img[:, x0:x1] = HOME[:, x0:x1]
        elif c == n:
            img[:, x0:x1] = img[:, x0:x1] * 0.3 + 178
            img[:, x0] = (255, 255, 255)
    return img

T_IN = 2 * B                                     # intro length (2 beats)
U_OUT = 4.0                                      # scene time when the outro starts
T_OUT = T_IN + U_OUT / K
T_END = T_OUT + 2 * B + 0.6                      # hold the home screen 0.6 s
frames = []
for i in range(int(round(T_END * FPS))):
    t = i / FPS
    if t < T_IN:
        frames.append(intro(t, i))
    elif t < T_OUT:
        frames.append(scene((t - T_IN) * K, i))
    elif t < T_OUT + 2 * B:
        frames.append(outro(t, i, (t - T_IN) * K))
    else:
        frames.append(HOME.copy())
print(len(frames) / FPS, 's')
print(save(frames, 'C3_sequencer'))
