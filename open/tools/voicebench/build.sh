#!/bin/sh
# Build vb_render (the firmware's own DSP, on the host) into build/vb/. Needs build/gen from ./build.sh
# or host/build_host.sh (the 909's generated tables).
set -eu
cd "$(dirname "$0")/../.."
CC="${CC:-cc}"
W="-O2 -ffp-contract=off -w -std=gnu99 -Ifirmware/src -Ifirmware/src/dsp -Ibuild/gen"
mkdir -p build/vb build/gen
python3 tools/gen_drum_tables.py build/gen/x0x_drum_tables.h >/dev/null
python3 tools/gen_rb_samples.py build/gen/x0x_rb_samples.h >/dev/null
for f in rbdrum drum909 drum808 bass303 fxbus; do "$CC" $W -c firmware/src/dsp/$f.c -o build/vb/$f.o; done
"$CC" $W -c tools/voicebench/vb_render.c -o build/vb/vb_render.o
"$CC" -o build/vb/vb_render build/vb/vb_render.o build/vb/rbdrum.o build/vb/drum909.o build/vb/drum808.o build/vb/bass303.o build/vb/fxbus.o -lm
echo "build/vb/vb_render"
