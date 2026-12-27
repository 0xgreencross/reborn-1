# SPDX-License-Identifier: GPL-3.0-only
"""What both sides of the guided bug test's comparison measure in the sound: octave bands of the main pair, in dB."""
import numpy as np
RATE = 44100; EDGE = [30, 60, 120, 250, 500, 1000, 2000, 4000, 8000, 16000]


def bands(x):
    """x: samples as +-1, mono -> [rms dB, then each octave band's dB]; None for less than 0.2 s"""
    if len(x) < RATE // 5: return None
    n = 8192; k = max(1, len(x) // n); acc = np.zeros(n // 2 + 1); w = np.hanning(n)
    x = np.pad(np.asarray(x, "float32"), (0, max(0, n - len(x))))
    for i in range(k): acc += np.abs(np.fft.rfft(x[i * n:i * n + n] * w)) ** 2
    acc /= k * (w ** 2).sum() * n / 2; f = np.fft.rfftfreq(n, 1 / RATE); db = lambda e: round(float(10 * np.log10(e + 1e-12)), 1)
    return [db(float(np.mean(x ** 2)))] + [db(acc[(f >= a) & (f < b)].sum()) for a, b in zip(EDGE, EDGE[1:])]
