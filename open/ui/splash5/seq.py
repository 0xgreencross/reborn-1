"""C: Sequencer. A 16-step playhead writes the logo into an LED matrix, then it locks into chrome."""
import numpy as np
from px import *

L1 = text_mask('REBORN-1', scale=1, gap=1)     # 16 x 71
L3 = text_mask('REBORN-1', scale=3, gap=1)     # 48 x 213
LB = letter_boxes('REBORN-1', scale=3, gap=1)
gh, gw = L1.shape
lh, lw = L3.shape
LX, LY = (W - lw) // 2, 78

def logo_fill(shine):
    f = band_fill(lh, lw, CHROME_B, shine)
    x0 = LB[6][0] - 1
    f[:, x0:] = band_fill(lh, lw - x0, LED_B, None if shine is None else shine - x0)
    return f

BG = (24, 26, 30)
PANEL = (34, 36, 41)
KEYC = [PART['909']] * 4 + [PART['808']] * 4 + [PART['303A']] * 4 + [PART['303B']] * 4

def key(img, x, y, c, lvl):
    c = np.array(c, float)
    base = c * (0.28 + 0.72 * lvl)
    img[y:y + 13, x:x + 13] = (12, 12, 14)
    img[y + 1:y + 12, x + 1:x + 12] = base
    img[y + 1, x + 2:x + 11] = np.minimum(base + 60, 255)
    img[y + 11, x + 2:x + 11] = base * 0.6
    if lvl > 0.6:
        img[y + 3:y + 5, x + 3:x + 10] = np.minimum(base + 120, 255)

def hdr(img, t):
    img[0:20] = (16, 17, 20)
    img[20] = (60, 62, 70)
    blit(img, text_mask('PATTERN A1', RS), (200, 204, 212), 6, 6)
    bpm = text_mask('120 BPM', RS)
    blit(img, bpm, LED, 6, W - 6 - bpm.shape[1])
    # beat LED
    if (t * 2) % 1 < 0.25:
        img[7:13, W - 14 - bpm.shape[1]:W - 8 - bpm.shape[1]] = LED

frames = []
for i in range(NFR):
    t = i / FPS
    img = np.zeros((H, W, 3), float); img[:] = BG
    hdr(img, t)
    # matrix window
    img[60:144, 6:234] = PANEL
    img[60, 6:234] = (14, 14, 16); img[143, 6:234] = (70, 72, 80)
    step = int(t / 0.125)
    if t < 2.0:
        ph = t / 2.0 * (gw + 1)              # playhead column (float)
        on = 0 <= ph
        for gy in range(gh):
            for gx in range(gw):
                x = LX + gx * 3; y = LY + gy * 3
                if L1[gy, gx] and gx < ph:
                    age = ph - gx
                    hot = age < 2
                    img[y:y + 2, x:x + 2] = (255, 220, 190) if hot else LED
                    img[y, x] = (255, 170, 130) if not hot else (255, 255, 255)
                else:
                    img[y:y + 2, x:x + 2] = (52, 22, 18) if L1[gy, gx] or True else BG
        # playhead bar
        px_ = LX + int(ph) * 3
        if px_ < LX + lw + 3:
            img[LY - 6:LY + lh + 5, px_ - 1:px_ + 1] = (255, 255, 255)
            img[LY - 6:LY + lh + 5, px_ - 2] = (150, 150, 160)
            img[LY - 10:LY - 6, px_ - 3:px_ + 2] = (255, 255, 255)
    else:
        # dim matrix behind, chrome logo on top
        for gy in range(gh):
            img[LY + gy * 3:LY + gy * 3 + 2, LX:LX + lw] = np.where(
                (np.arange(lw) % 3 < 2)[:, None], np.array((44, 20, 16)), np.array(PANEL))
        shine = ((t - 2.6) % 1.0) * (lw + 120) - 60 if t > 2.6 else None
        art = logo_art(L3, logo_fill(shine), outline=(0, 0, 0), shadow=(12, 12, 14), sdx=2, sdy=2, ow=1)
        dy = -3 if 2.0 <= t < 2.08 else (-1 if 2.08 <= t < 2.16 else 0)
        put(img, art, LY + dy, LX)
        if 2.0 <= t < 2.04:
            img[60:144, 6:234] = 255
        elif 2.04 <= t < 2.12:
            img[60:144, 6:234] = img[60:144, 6:234] * 0.5 + 127
    # part labels under the matrix (appear beat 5)
    names = ['909', '808', '303A', '303B']
    for k, nm in enumerate(names):
        m = text_mask(nm, RS)
        x = 4 + k * 60 + (56 - m.shape[1]) // 2
        c = np.array(PART[['909', '808', '303A', '303B'][k]])
        vis = t >= 2.5 + k * 0.0625
        blit(img, m, c if vis else (60, 62, 70), 170, x)
        img[165, 4 + k * 60:4 + k * 60 + 56] = c if vis else (50, 52, 58)
    # 16 step keys
    for k in range(16):
        x = 1 + k * 15; y = 192
        if t < 2.0:
            lvl = 1.0 if k == step else (0.45 if k < step else 0.0)
        elif t < 2.12:
            lvl = 1.0
        else:
            s = step % 16
            pat = k % 4 == 0 or k in (6, 14)
            lvl = 1.0 if k == s else (0.5 if pat else 0.0)
        key(img, x, y, KEYC[k], lvl)
        n = text_mask(str(k + 1), RS)
        blit(img, n, (90, 92, 100) if lvl < 1 else (230, 232, 236), 211, x + 7 - n.shape[1] // 2)
    # footer subtitle
    if t >= 3.0:
        n = int((t - 3.0) / 0.0625) + 1
        m = text_mask('GROOVEBOX'[:min(n, 9)], TMB, crop=False)
        full = text_mask('GROOVEBOX', TMB, crop=False).shape[1]
        blit(img, m, (232, 236, 244), 30, (W - full) // 2)
    if 2.0 <= t < 2.16:
        img[20:58] = np.minimum(img[20:58] + 0, 255)
    frames.append(img)
print(save(frames, 'C_sequencer'))
