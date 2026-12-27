"""ReBorn-1 boot splash renderer: HDR frames at 2x, motion blur, bloom, filmic tone map, 240x240 out."""
import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy import ndimage

S = 480                      # render size (2x the FM-1's 240)
OUT = 240
FPS = 30
FONT = '' + __import__('os').path.join(__import__('os').path.dirname(__file__), '../../assets/fonts') + '/BarlowSemiCondensed-Bold.ttf'
FONT_M = '' + __import__('os').path.join(__import__('os').path.dirname(__file__), '../../assets/fonts') + '/BarlowSemiCondensed-Medium.ttf'

yy, xx = np.mgrid[0:S, 0:S].astype(np.float32)


def text_mask(txt, size, cx, cy, font=FONT, spacing=0):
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


def blur(a, s):
    if a.ndim == 3:
        return np.stack([ndimage.gaussian_filter(a[..., i], s) for i in range(a.shape[2])], -1)
    return ndimage.gaussian_filter(a, s)


def bloom(img, thr=0.7, k=(0.5, 0.35, 0.25)):
    hi = np.clip(img - thr, 0, None)
    small = hi[::4, ::4]
    acc = np.zeros_like(small)
    for s, w in zip((2, 6, 16), k):
        acc += blur(small, s) * w
    up = np.repeat(np.repeat(acc, 4, 0), 4, 1)
    return img + up


def filmic(x):
    x = np.clip(x, 0, None)
    return np.clip((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0, 1)


def finish(hdr, frame, grain=0.012, vignette=0.35, do_bloom=True, thr=0.7):
    img = bloom(hdr, thr) if do_bloom else hdr
    r = np.sqrt(((xx - S / 2) / (S / 2)) ** 2 + ((yy - S / 2) / (S / 2)) ** 2)
    img = img * (1 - vignette * np.clip(r - 0.35, 0, None) ** 1.5)[..., None]
    img = filmic(img) ** (1 / 2.2)
    img = img.reshape(OUT, 2, OUT, 2, 3).mean((1, 3))
    rng = np.random.default_rng(1)      # the same grain every frame: film texture, and it costs nothing to store
    img = img + (rng.random((OUT, OUT, 1)) - 0.5) * grain
    return (np.clip(img, 0, 1) * 255 + 0.5).astype(np.uint8)


def smooth(t, a, b):
    x = np.clip((t - a) / (b - a), 0, 1)
    return x * x * (3 - 2 * x)


def ease_out(t, a, b):
    x = np.clip((t - a) / (b - a), 0, 1)
    return 1 - (1 - x) ** 3


def splat(buf, px, py, w, sigma_px=1.0):
    """add intensities w at float points (px,py) into buf, bilinear"""
    x0 = np.floor(px).astype(int); y0 = np.floor(py).astype(int)
    fx = px - x0; fy = py - y0
    for dx, dy, ww in ((0, 0, (1 - fx) * (1 - fy)), (1, 0, fx * (1 - fy)), (0, 1, (1 - fx) * fy), (1, 1, fx * fy)):
        X = x0 + dx; Y = y0 + dy
        ok = (X >= 0) & (X < S) & (Y >= 0) & (Y < S)
        np.add.at(buf, (Y[ok], X[ok]), (w * ww)[ok])


def contours(mask, level=0.5):
    """ordered outline paths of a mask, longest first, as (N,2) arrays of x,y"""
    import matplotlib
    matplotlib.use('Agg')
    import matplotlib.pyplot as plt
    fig = plt.figure()
    cs = plt.contour(blur(mask, 1.2), levels=[level])
    paths = [p for p in cs.allsegs[0] if len(p) > 8]
    plt.close(fig)
    paths.sort(key=lambda p: p[:, 0].min())
    return paths


def resample(path, step):
    d = np.sqrt((np.diff(path, axis=0) ** 2).sum(1))
    s = np.concatenate([[0], np.cumsum(d)])
    n = max(2, int(s[-1] / step))
    q = np.linspace(0, s[-1], n)
    return np.stack([np.interp(q, s, path[:, 0]), np.interp(q, s, path[:, 1])], 1)


def save_clip(name, frames):
    import os
    os.makedirs(f'out/{name}', exist_ok=True)
    for i, f in enumerate(frames):
        Image.fromarray(f).save(f'out/{name}/{i:03d}.png')
