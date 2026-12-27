#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The drum sounds into a build that was made without them (assets/rebirth/README.txt), and the package anew.

  AC79_SDK=DIR tools/put_samples.py PARTS OUT.fwsc [OUT.bin]

PARTS: x0x.bin, ota.bin, x0x.fwsc of one build (CI's builds/parts). First it packs PARTS again as they are, which must
give x0x.fwsc to the byte; then it changes only the samples, their tables and their two checksums, each found once."""
import re
import struct
import sys
import zlib
from pathlib import Path

import build
from gen_rb_samples import NP, NST, ORD, SRC, ext_file, layout

parts, out = Path(sys.argv[1]), Path(sys.argv[2])
img, ota, pkg = ((parts / n).read_bytes() for n in ("x0x.bin", "ota.bin", "x0x.fwsc"))
blank, real = (layout((SRC / "assets" / "rebirth" / n).read_bytes()) for n in ("drums.blank.rbp", "drums.rbp"))
if blank.dirs != real.dirs or blank.starts != real.starts or blank.taps != real.taps:
    raise SystemExit("put_samples: the two sets are not laid out alike")
product = "".join(chr((pkg[i * 0x30 + 0x2F] - i - 1) & 0xFF) for i in range(20) if pkg[i * 0x30 + 0x2F] != 0x7D)
if not re.fullmatch(r"FM-1_9\d+", product):
    raise SystemExit(f"put_samples: identity {product!r}")
if build.package(img, ota, [ext_file(e) for e in blank.exts], product) != pkg:
    raise SystemExit("put_samples: these parts do not give their own package")


def pieces(s):
    yield "samples", s.data[:s.starts[1]]
    yield "predictors", struct.pack(f"<{NP * ORD}h", *s.pred)
    yield "steps", struct.pack(f"<{NST}h", *s.step)
    for k, e in enumerate(s.exts):
        yield f"checksum {k}", struct.pack("<II", len(e), zlib.crc32(e))


new = bytearray(img)
for (what, a), (_, b) in zip(pieces(blank), pieces(real)):
    if img.count(a) != 1 or len(a) != len(b):
        raise SystemExit(f"put_samples: the {what}: {img.count(a)} times in the image, want 1")
    at = img.index(a)
    new[at:at + len(a)] = b
    print(f"put_samples: {what}: {len(a)} bytes at {at:#x}")
done = build.package(bytes(new), ota, [ext_file(e) for e in real.exts], product)
out.write_bytes(done)
if len(sys.argv) > 3:
    Path(sys.argv[3]).write_bytes(new)
print(f"put_samples: {out}, {len(done)} bytes, identity {product}")
