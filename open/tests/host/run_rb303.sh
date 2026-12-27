#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# rb303, the port of openrb-338's TB-303: the exact build bit for bit as openrb-338 (the golden hashes;
# with ORB_DUMP set to a build of tools/rb303_orb_dump.rs, against openrb-338 itself), the device build
# as a null test against it, and the generated tables as tools/rb303_tables.py makes them.
set -eu
cd "$(dirname "$0")/../.."
CC="${CC:-cc}"
O=build/host
mkdir -p $O
W="-std=c99 -D_DEFAULT_SOURCE -O2 -ffp-contract=off -Wall -Wextra -Werror"
$CC $W -Wno-double-promotion -DRB303_REAL=double -DRB303_HOST_LIBM -Ifirmware/src/dsp -Ifirmware/src \
    -o $O/rb303_test_x tests/host/rb303_test.c -lm
$CC $W -Wdouble-promotion -Ifirmware/src/dsp -Ifirmware/src -o $O/rb303_test_f tests/host/rb303_test.c -lm
$O/rb303_test_x golden tests/host/rb303.golden
$O/rb303_test_f knobs
if [ -n "${ORB_DUMP:-}" ]; then
    bad=0
    for n in $(seq 0 99); do
        $O/rb303_test_x script $n | "$ORB_DUMP" > $O/rb303_orb.f32
        $O/rb303_test_x render $n > $O/rb303_c.f32
        cmp -s $O/rb303_orb.f32 $O/rb303_c.f32 || { echo "scenario $n differs from openrb-338"; bad=1; }
    done
    [ $bad = 0 ] && echo "and against openrb-338 itself: 100 of 100 bit for bit"
    [ $bad = 0 ]
fi
$O/rb303_test_x write $O/rb303_ref.bin
$O/rb303_test_f compare $O/rb303_ref.bin
mkdir -p $O/rb303_gen
python3 tools/rb303_tables.py $O/rb303_gen
cmp firmware/src/dsp/rb303_pitch.h $O/rb303_gen/rb303_pitch.h
cmp firmware/src/dsp/rb303_note.h $O/rb303_gen/rb303_note.h
echo "tables as tools/rb303_tables.py makes them"
