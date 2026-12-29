#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The ReBorn-1 website into site/dist: the page, and the firmware as WebAssembly (needs Emscripten).
set -e
cd "$(dirname "$0")"
X0X_VERSION="$(sed -n 's/^#define X0X_VERSION "\(.*\)"/\1/p' ../open/firmware/src/app/x0x.h)" sh ../open/web/emu/build.sh
rm -rf dist && cp -R src dist && cp ../open/build/emu/x0x.wasm dist/reborn-1.wasm
mkdir dist/control && cp ../open/web/rack/index.html ../open/web/rack/rack.css ../open/web/rack/rack.js dist/control/
cp ../open/web/fm1ota.js ../open/web/fm1pkg.js dist/install/
echo "site: site/dist"
