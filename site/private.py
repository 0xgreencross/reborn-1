#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The files behind the personal install links, out of the tested beta package, as a module for the functions:

  python3 site/private.py ReBorn-1-beta-3.zip

They stay out of dist/, so nobody gets them without a link. Not in git: the repository has the firmware in builds/."""
import base64
import hashlib
import json
import re
import sys
import zipfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "open" / "web"))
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
files = {
    "firmware": {"name": Path(name).name, "type": "application/octet-stream", "b64": base64.b64encode(fw).decode()},
    "source": {"name": Path(sname).name, "type": "application/zip", "b64": base64.b64encode(src).decode()},
}
for key, end in (("manual", "/Manual.html"), ("backup", "/Back up.html")):
    n, page = one(end)
    files[key] = {"name": Path(n).name, "type": "text/html; charset=utf-8", "b64": base64.b64encode(page).decode()}
info = {"version": re.match(r"ReBorn-1 (.+)", build)[1].strip(), "product": product_of(fw), "sha256": sha}
out = HERE / "netlify" / "lib" / "private.mjs"
out.write_text(f"// Made by private.py. Not in git.\nexport const info = {json.dumps(info)};\nexport const files = {json.dumps(files)};\n")
print(out, info)
