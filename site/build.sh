#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The ReBorn-1 website into site/dist: the page, and the firmware as WebAssembly (needs Emscripten).
set -e
cd "$(dirname "$0")"
X0X_VERSION="$(sed -n 's/^#define X0X_VERSION "\(.*\)"/\1/p' ../open/firmware/src/app/x0x.h)" sh ../open/web/emu/build.sh
rm -rf dist && cp -R src dist && cp ../open/build/emu/x0x.wasm dist/reborn-1.wasm
mkdir dist/control && cp ../open/web/rack/index.html ../open/web/rack/rack.css ../open/web/rack/rack.js dist/control/
cp ../open/web/fm1ota.js ../open/web/fm1pkg.js dist/install/
# the tutorial films are too big for the repository (tools/films.py); without them the pages still work, but pages.py stops
FILMS="${FILMS:-/mnt/project-files/fm1/website/films}"; mkdir -p dist/manual/films
python3 -c 'import json; [print(f["slug"]) for f in json.load(open("tools/manual/films.json"))]' | while read -r f; do cp "$FILMS/$f.mp4" "$FILMS/$f.jpg" dist/manual/films/ 2>/dev/null || echo "no film $f"; done
echo "site: site/dist"
