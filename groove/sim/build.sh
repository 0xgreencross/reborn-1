#!/bin/sh
# Builds the browser simulator: engine -> WebAssembly -> one self-contained HTML file.
set -e
here=$(cd "$(dirname "$0")" && pwd)
out=${1:-$here/../../build/sim}
mkdir -p "$out"
clang --target=wasm32 -O2 -nostdlib -ffreestanding -Wall -Wextra -Wno-unused-parameter \
  -I"$here/../engine" -Wl,--no-entry -Wl,--export-memory -Wl,--initial-memory=1048576 \
  -o "$out/groove.wasm" "$here/wasm_glue.c" "$here/../engine/bass.c" "$here/../engine/drums.c" "$here/../engine/groove.c"
python3 - "$here/template.html" "$out/groove.wasm" "$out/index.html" <<'PY'
import base64, sys
t = open(sys.argv[1]).read()
w = base64.b64encode(open(sys.argv[2], 'rb').read()).decode()
open(sys.argv[3], 'w').write(t.replace('@WASM_BASE64@', w))
PY
echo "Simulator: $out/index.html"
