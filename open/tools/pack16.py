# SPDX-License-Identifier: GPL-3.0-only
"""Packs the RAM code for the image; firmware/src/unpack.h unpacks it and says how it is laid out.
Every way to write each stretch is weighed, the 64 nearest places it stood before included, and the shortest whole is taken."""
import struct
import sys

LOW = 5
NEAR = 64
LONG = 255


def _g(x):
    return 2 * x.bit_length() - 1


def pack(blob):
    if len(blob) % 2:
        raise SystemExit("pack16: an odd length")
    u = struct.unpack("<%dH" % (len(blob) // 2), blob)
    n = len(u)
    cost, how, seen = [0] + [1 << 60] * n, [None] * (n + 1), {}
    for i in range(n):
        c = cost[i]
        if c + 17 < cost[i + 1]:
            cost[i + 1], how[i + 1] = c + 17, (1, 0)
        done = 0
        for j in reversed(seen.get(u[i], [])[-NEAR:]):
            far = _g((i - j - 1 >> LOW) + 1) + LOW
            m = 1
            while m < LONG and i + m < n and u[j + m] == u[i + m]:
                m += 1
            for k in range(done + 1, m + 1):          # (a nearer place wrote the shorter ones for less)
                cc = c + 1 + _g(k) + far
                if cc < cost[i + k]:
                    cost[i + k], how[i + k] = cc, (k, i - j)
            done = max(done, m)
        seen.setdefault(u[i], []).append(i)
    steps, i = [], n
    while i:
        steps.append((i, how[i]))
        i -= how[i][0]
    out, at, left = [], 0, 0

    def bit(b):
        nonlocal at, left
        if not left:
            at, left = len(out), 16
            out.append(0)
        out[at] |= b << (16 - left)
        left -= 1

    def gamma(x):
        for k in range(x.bit_length() - 2, -1, -1):
            bit(1)
            bit(x >> k & 1)
        bit(0)
    for end, (k, d) in reversed(steps):
        if not d:
            bit(0)
            out.append(u[end - 1])
        else:
            bit(1)
            gamma(k)
            gamma((d - 1 >> LOW) + 1)
            for q in range(LOW - 1, -1, -1):
                bit(d - 1 >> q & 1)
    r = struct.pack("<%dH" % len(out), *out)
    if unpack(r, n) != blob:
        raise SystemExit("pack16: it does not come back as it was")
    return r


def unpack(r, n):
    s = struct.unpack("<%dH" % (len(r) // 2), r)
    p, acc, left, o = 0, 0, 0, []

    def bit():
        nonlocal p, acc, left
        if not left:
            acc, left, p = s[p], 16, p + 1
        b = acc & 1
        acc >>= 1
        left -= 1
        return b

    def gamma():
        x = 1
        while bit():
            x = x << 1 | bit()
        return x
    while len(o) < n:
        if not bit():
            o.append(s[p])
            p += 1
            continue
        k, x = gamma(), gamma() - 1
        for _ in range(LOW):
            x = x << 1 | bit()
        for _ in range(k):
            o.append(o[-x - 1])
    return struct.pack("<%dH" % n, *o)


if __name__ == "__main__":
    b = open(sys.argv[1], "rb").read()
    r = pack(b)
    open(sys.argv[2], "wb").write(r)
    print(len(b), "->", len(r))
