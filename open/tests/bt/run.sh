#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only OR MPL-2.0
# The Bluetooth stack's host tests (firmware/src/ble; Henri David's, by way of fm1-base's tests/bt), with ASan and UBSan,
# and ours of the glue (firmware/src/ble_fm1.c, app/rackwire.c).  sh tests/bt/run.sh
set -u
cd "$(dirname "$0")/../.."
CC="${CC:-cc}"
OUT=build/host/bt
FAIL=0
mkdir -p "$OUT"
t() {   # t NAME SOURCE [FLAGS...]
    name="$1"; src="$2"; shift 2
    if $CC -g -Wextra -Wno-unused-function -fsanitize=address,undefined -fno-sanitize-recover=all -Itests/bt -Ifirmware/src/ble "$@" \
        -o "$OUT/$name" "tests/bt/$src" > "$OUT/$name.log" 2>&1 && "$OUT/$name" >> "$OUT/$name.log" 2>&1; then
        echo "  ok   bt/$name"
    else
        echo "  FAIL bt/$name (see $OUT/$name.log)"
        tail -15 "$OUT/$name.log" | sed 's/^/       /'
        FAIL=1
    fi
}
SMP="-DBLE_LL_ENC=1 -DBLE_SMP_LEGACY=1"
t ble_prim ble_prim_test.c
t ble_midi ble_midi_test.c
t ble_clock ble_clock_test.c
t ble_stack ble_stack_test.c
t ble_stack_smp ble_stack_test.c $SMP
t ble_driver ble_driver_test.c -Itests/bt/ble_fake
t ble_driver_fm1 ble_driver_test.c -Itests/bt/ble_fake -DBLE_DIAG=0 $SMP
t ble_driver_pair ble_driver_test.c -Itests/bt/ble_fake $SMP -DBLE_MIDI_NEED_ENC=1
[ -f tests/bt/ble_fm1_test.c ] && t ble_fm1 ble_fm1_test.c -Ifirmware/src
exit $FAIL
