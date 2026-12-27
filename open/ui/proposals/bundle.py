#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""page/ as one HTML file: python3 bundle.py OUT.html"""
import base64, glob, json, os, sys
P = os.path.join(os.path.dirname(os.path.abspath(__file__)), "page")
b64 = lambda f: base64.b64encode(open(f, "rb").read()).decode()
s = open(os.path.join(P, "index.html")).read()
for f in glob.glob(P + "/f/*.woff2"):
    s = s.replace("url(f/%s)" % os.path.basename(f), "url(data:font/woff2;base64,%s)" % b64(f))
img = {os.path.basename(f)[:-4]: "data:image/png;base64," + b64(f) for f in sorted(glob.glob(P + "/s/*.png"))}
a = "const src=s=>`s/${s}.png`;"
assert a in s
s = s.replace(a, "const IMG=" + json.dumps(img) + ";\nconst src=s=>IMG[s];")
open(sys.argv[1], "w").write(s)
