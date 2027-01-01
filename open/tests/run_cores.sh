#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The work shared between the FM-1's two cores (engine.c core2_job, core_split): the output is the same to the
# bit with one core and with two, and the cores never touch the same data at once (the second core is a real
# thread here, under the thread sanitizer). The load is given: measured, a busy computer sets off the overload guard.
#   tests/run_cores.sh          (after host/build_host.sh)
set -eu
cd "$(dirname "$0")/.."
O=build/host/cores
mkdir -p $O
LIST="tests/fixtures/dense.x0x tests/fixtures/twocores.x0x tests/fixtures/arpcores.x0x tests/fixtures/heaviest.x0x tests/fixtures/heavy.x0x tests/fixtures/shared.x0x tests/fixtures/slices.x0x tests/fixtures/wake.x0x $(for s in groove showcase drive303 drive303lanes inserts returns sendslots punchfx plock rebirthdrums guard; do echo tests/scenarios/$s.x0x; done)"
rc=0
X0X_HOST_OUT=$O/tsan CC="${CC:-cc} -g -fsanitize=thread -pthread" X0X_HOST_DEFS=-DX0X_HOST_THREADS sh host/build_host.sh > /dev/null
for s in $LIST; do
    n=$(basename "$s" .x0x)
    for c in 0 1; do
        mkdir -p $O/$n.$c
        { echo "cpu2 $c"; echo "load 50"; echo "wav out.wav"; sed '/^wav/d' "$s"; echo wavstop; } > $O/$n.$c.x0x
        build/host/x0x_host $O/$n.$c.x0x $O/$n.$c > $O/$n.$c.log 2>&1 || { echo "FAILED $n with cpu2 $c"; tail -3 $O/$n.$c.log; rc=1; }
    done
    if cmp -s $O/$n.0/out.wav $O/$n.1/out.wav; then echo "$n: the same on one core and two"
    else echo "FAILED $n: two cores sound different"; rc=1; fi
done
for n in dense twocores arpcores heaviest heavy drive303 rebirthdrums sendslots returns inserts shared slices wake; do
    mkdir -p $O/$n.t
    if TSAN_OPTIONS=exitcode=66 $O/tsan $O/$n.1.x0x $O/$n.t > $O/$n.t.log 2>&1 && cmp -s $O/$n.0/out.wav $O/$n.t/out.wav; then
        echo "$n: no data race"
    else echo "FAILED $n: threads"; grep -A12 "WARNING: Thread" $O/$n.t.log | head -30; tail -2 $O/$n.t.log; rc=1; fi
done
exit $rc
