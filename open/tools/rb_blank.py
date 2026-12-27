#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""assets/rebirth/drums.blank.rbp: as drums.rbp (the drum samples), of the same layout and size, with nothing of its sound.

  tools/rb_blank.py

Every sample goes to the slowest rate and is empty blocks from there (rbsmp.h: 0 bits), so it plays silence. What is never read is noise from a fixed seed, so
that tools/put_samples.py finds each piece in a finished build."""
import random
import struct

from gen_rb_samples import NP, NST, NT, ORD, SRC

real = (SRC / "assets" / "rebirth" / "drums.rbp").read_bytes()
rnd = random.Random(1)
n = struct.unpack("<I", real[4:8])[0]
at = 8 + NP * ORD * 2 + NST * 2
out = bytearray(b"RBP1" + struct.pack("<I", n))
out += struct.pack(f"<{NP * ORD + NST}h", *(rnd.randrange(1, 4096) for _ in range(NP * ORD + NST)))
out += real[at:at + 8 * NT * 2]                    # the interpolator: a plain low-pass
at += 8 * NT * 2
out += real[at:at + n * 24]                         # names, lengths, sizes
for i in range(n):
    _, frames, size = struct.unpack("<16sII", real[at + i * 24:at + i * 24 + 24])
    heads = 2 * ((frames + 511) // 512 + 3)         # (the decoder may look a block ahead)
    if heads > size:
        raise SystemExit("rb_blank: a sample too short for its silence")
    body = bytearray(rnd.randrange(256) & (0xF8 if k % 2 == 0 and k < heads else 0xFF) for k in range(size))
    body[:2] = b"\x07\x03"
    out += body
(SRC / "assets" / "rebirth" / "drums.blank.rbp").write_bytes(out)
print(f"rb_blank: {len(out)} bytes, as {len(real)}")
