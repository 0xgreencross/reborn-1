#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The files behind the personal install links, out of the tested beta package, encrypted into dist/install/beta:

  python3 site/private.py ReBorn-1-beta-3.zip          (after build.sh)

Whoever has a link gets the key of a file from netlify/functions/key.mjs, which makes it from the secret in keys/beta-files.key
(only in the private repository). A new beta therefore only needs new pages, no new functions."""
import hashlib
import hmac
import json
import os
import re
import shutil
import sys
import zipfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "open" / "web"))
from cryptography.hazmat.primitives.ciphers.aead import AESGCM  # noqa: E402
from make_site import product_of  # noqa: E402

z = zipfile.ZipFile(sys.argv[1])


def one(end):
    names = [n for n in z.namelist() if n.endswith(end)]
    if len(names) != 1:
        raise SystemExit(f"{end}: {len(names)} in the package, want 1")
    return names[0], z.read(names[0])


name, fw = one(".fwsc")
sname, src = one("-source.zip")
build = one("more/BUILD.txt")[1].decode()
sha = hashlib.sha256(fw).hexdigest()
if sha not in build:
    raise SystemExit("the firmware is not the one BUILD.txt describes")
SECRET = HERE.parent / "keys" / "beta-files.key"
secret = SECRET.read_text().strip() if SECRET.exists() else os.environ["BETA_FILES_KEY"]
assert re.fullmatch(r"[0-9a-f]{64}", secret)
out = HERE / "dist" / "install" / "beta"
shutil.rmtree(out, ignore_errors=True)
out.mkdir()
files = {}
for key, (n, data), kind in (("firmware", (name, fw), "application/octet-stream"), ("source", (sname, src), "application/zip"),
                             ("manual", one("/Manual.html"), "text/html"), ("backup", one("/Back up.html"), "text/html")):
    k, iv = hmac.digest(bytes.fromhex(secret), f"{sha}/{key}".encode(), "sha256"), os.urandom(12)
    blob = iv + AESGCM(k).encrypt(iv, data, None)
    path = f"{key}-{hashlib.sha256(blob).hexdigest()[:12]}.bin"        # (another name for other contents: no old copy from a browser)
    (out / path).write_bytes(blob)
    files[key] = {"name": Path(n).name, "type": kind, "path": path}
info = {"version": re.match(r"ReBorn-1 (.+)", build)[1].strip(), "product": product_of(fw), "sha256": sha, "files": files}
(out / "release.json").write_text(json.dumps(info))
lib = HERE / "netlify" / "lib" / "private.mjs"
lib.write_text(f'// Made by private.py. Not in git.\nexport const SECRET = "{secret}";\n')
print(out, info["version"], sha, sum(p.stat().st_size for p in out.iterdir()), "bytes")
