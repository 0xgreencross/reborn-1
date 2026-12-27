"""D: Steel. Brushed faceplate with screws; a cutter engraves the logo, it pops into chrome, LEDs ignite."""
import numpy as np
from px import *

rng = np.random.default_rng(11)
L3 = text_mask('REBORN-1', scale=3, gap=1)
LB = letter_boxes('REBORN-1', scale=3, gap=1)
lh, lw = L3.shape
LX, LY = (W - lw) // 2, 76

def logo_fill(shine):
    f = band_fill(lh, lw, CHROME_B, shine)
    x0 = LB[6][0] - 1
    f[:, x0:] = band_fill(lh, lw - x0, LED_B, None if shine is None else shine - x0)
    return f

# brushed steel: row tone + horizontally smeared grain, quantised to 6 tones with ordered dither
tone = np.linspace(0.78, 0.42, H)[:, None] + rng.normal(0, 0.03, (H, 1))
grain = rng.normal(0, 1, (H, W + 40))
k = np.ones(24) / 24
grain = np.array([np.convolve(r, k, 'same') for r in grain])[:, 20:20 + W] * 0.35
v = np.clip(tone + grain * 0.35, 0, 1)
STEEL = [(70, 74, 82), (104, 108, 116), (140, 144, 152), (166, 170, 176), (190, 194, 200), (212, 215, 219), (232, 234, 238)]
steel = dramp(STEEL, H, W, v, levels=7)

def screw(img, cx, cy):
    yy, xx = np.ogrid[-5:6, -5:6]
    d = np.sqrt(xx ** 2 + yy ** 2)
    m = d <= 4.6
    c = np.where((xx + yy)[..., None] < 0, np.array((226, 228, 232)), np.array((120, 124, 132)))
    sub = img[cy - 5:cy + 6, cx - 5:cx + 6]
    sub[(d > 4.6) & (d <= 5.6)] = (60, 62, 68)
    sub[m] = c[m]
    sub[5, 2:9] = (48, 50, 56); sub[2:9, 5] = (48, 50, 56)
    sub[4, 2:9][(np.arange(7) < 3)] = (90, 92, 100)

base = steel.copy()
base[0, :] = (250, 250, 252); base[:, 0] = (240, 240, 244)
base[-1, :] = (40, 42, 48); base[:, -1] = (60, 62, 68)
for cx, cy in [(10, 10), (229, 10), (10, 229), (229, 229)]:
    screw(base, cx, cy)
# engraved title strip slot
slot = np.zeros((H, W), bool); slot[LY - 10:LY + lh + 10, 12:228] = True
base[slot] = base[slot] * 0.55
base[LY - 10, 12:228] = (40, 42, 48); base[LY - 10:LY + lh + 10, 12] = (40, 42, 48)
base[LY + lh + 9, 12:228] = (236, 238, 242); base[LY - 10:LY + lh + 10, 227] = (220, 222, 226)
# small engraved label at top
lab = text_mask('REBIRTH OF THE ACID MACHINE'.replace('REBIRTH', 'SECOND LIFE'), RS)
lab = text_mask('BASS + DRUM GROOVEBOX', RS)
lx = (W - lab.shape[1]) // 2
blit(base, shift(np.pad(lab, 1), 1, 1), (236, 238, 242), 39, lx - 1)
blit(base, lab, (52, 54, 60), 40, lx)
base[52, 30:210] = (90, 94, 102); base[53, 30:210] = (230, 232, 236)

# LEDs row
LEDX = [36 + k * 42 for k in range(5)]
NAMES = ['909', '808', '303A', '303B', 'BREAK']

def led(img, cx, cy, c, on):
    c = np.array(c, float)
    yy, xx = np.ogrid[-4:5, -4:5]
    d = np.sqrt(xx ** 2 + yy ** 2)
    sub = img[cy - 4:cy + 5, cx - 4:cx + 5]
    sub[(d > 3.2) & (d <= 4.4)] = (36, 38, 44)
    body = c if on else c * 0.22 + 20
    sub[d <= 3.2] = body
    if on:
        sub[(d <= 1.5) & (xx + yy < 0)] = np.minimum(c + 140, 255)
        # pixel glow cross on the plate
        for dx, dy in [(-6, 0), (6, 0), (0, -6), (0, 6)]:
            img[cy + dy, cx + dx] = c * 0.5 + img[cy + dy, cx + dx] * 0.5

order = []
for k, (a, b) in enumerate(LB):
    order.append((k, a, b))

frames = []
for i in range(NFR):
    t = i / FPS
    img = base.copy()
    # engraving 0.5..2.0 s: cutter scans each letter column-wise
    if t < 2.0:
        cut = np.zeros_like(L3)
        prog = np.clip((t - 0.5) / 1.5, 0, 1) * lw
        cut[:, :int(prog)] = L3[:, :int(prog)]
        heat = np.clip(1 - (prog - np.arange(lw)) / 30, 0, 1)[None, :] * np.ones((lh, 1))
        E = np.zeros((H, W), bool); E[LY:LY + lh, LX:LX + lw] = cut
        img[E] = (34, 36, 42)
        top = E & ~shift(E, 1, 0); left = E & ~shift(E, 0, 1)
        img[top | left] = (10, 10, 14)
        bot = shift(E, 1, 0) & ~E; rgt = shift(E, 0, 1) & ~E
        img[(bot | rgt) & slot] = (200, 204, 210)
        hh = np.zeros((H, W)); hh[LY:LY + lh, LX:LX + lw] = heat * cut
        hot = hh > 0.05
        hq = np.floor(hh * 4) / 4
        img[hot] = (np.array((255, 59, 34)) * hq[hot, None] * 1.0 + img[hot] * (1 - hq[hot, None]))
        img[hh > 0.85] = (255, 220, 160)
        if 0.5 <= t < 2.0:
            cx = LX + int(prog)
            cy = LY + int((np.sin(t * 40) * 0.5 + 0.5) * lh)
            img[max(0, cy - 2):cy + 3, cx] = (255, 255, 255); img[cy, max(0, cx - 2):cx + 3] = (255, 255, 255)
            for s in range(6):          # sparks
                sx = cx + rng.integers(-1, 12); sy = cy + rng.integers(-8, 9)
                if 0 <= sx < W and 0 <= sy < H:
                    img[sy, sx] = (255, 200, 90) if s % 2 else (255, 255, 220)
    else:
        shine = ((t - 2.6) % 1.0) * (lw + 120) - 60 if t > 2.6 else None
        pop = ease_out_back((t - 2.0) / 0.25)
        art = logo_art(L3, logo_fill(shine), outline=(0, 0, 0), shadow=(14, 14, 18), sdx=int(round(3 * pop)),
                       sdy=int(round(3 * pop)), ow=1)
        put(img, art, LY - int(round(2 * pop)), LX - int(round(1 * pop)))
        if 2.0 <= t < 2.04:
            img[slot] = 255
    # LEDs + labels
    for k, (x, nm) in enumerate(zip(LEDX, NAMES)):
        on = t >= 2.5 + k * 0.125
        if on and t > 3.2:
            on = not (int((t - 3.2) / 0.125) % 8 == k)   # chaser blink
        led(img, x, 168, PARTS[k], on)
        m = text_mask(nm, RS)
        blit(img, shift(np.pad(m, 1), 1, 1), (236, 238, 242), 179, x - m.shape[1] // 2 - 1)
        blit(img, m, (44, 46, 52), 180, x - m.shape[1] // 2)
    # steel shine sweep (palette band) after 2.6
    if t > 2.6:
        sp = ((t - 2.6) % 2.0) / 2.0 * (W + 240) - 120
        xx = np.arange(W)[None, :] + np.arange(H)[:, None] * 0.6 - sp
        band = (xx > 0) & (xx < 10)
        img[band] = np.minimum(img[band] * 1.12 + 10, 255)
    # light-up: banded reveal from top during 0..0.5 s
    if t < 0.5:
        lvl = np.clip((t / 0.5) * 1.4 - np.arange(H) / H * 0.4, 0, 1)
        q = np.floor(lvl * 5) / 5
        img = img * q[:, None, None]
    frames.append(img)
print(save(frames, 'D_steel'))
