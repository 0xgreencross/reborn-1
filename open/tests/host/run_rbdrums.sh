#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The 808 and the 909 against OpenRB-338's: every sound over its knobs, plain and accented hits. ORB_DUMP is a
# build of tools/rb_drums_orb_dump.rs; it plays the samples as this device unpacks them, so what is left is the
# machines' own difference (each has to null under -60 dB). ORB_RAW, if set, is the samples as ReBirth has them.
# Without ORB_DUMP the renders are checked against rbdrums.golden, made from a run that passed that. Since then the
# decays ReBirth keeps long go down to a few ms at their low end (rbd_short), so the kicks', toms', cymbals' and hats'
# settings with DECAY under 64 (the 909's closed hat and the 808's open one: 32) are ours and not OpenRB-338's: 30 of
# the renders, and ORB_DUMP's comparison reports them. So are the 909 kick's with ATTACK off its middle: ReBirth's is only a
# filter and is hardly heard, so rbd_attack shapes the hit as well (14 renders).
set -eu
cd "$(dirname "$0")/../.."
O=build/host/rbdrums
mkdir -p $O
${CC:-cc} -std=c99 -D_DEFAULT_SOURCE -O2 -ffp-contract=off -Wall -Wextra -Werror \
    -Ifirmware/src/dsp -Ibuild/gen -o $O/test tests/host/rbdrums_test.c \
    firmware/src/dsp/rbdrum.c firmware/src/dsp/drum808.c firmware/src/dsp/drum909.c -lm
$O/test golden > $O/golden.txt
if [ "${1:-}" = golden ]; then cp $O/golden.txt tests/host/rbdrums.golden; fi
if [ -n "${ORB_DUMP:-}" ]; then
    $O/test lengths > $O/lengths
    [ -n "${ORB_RAW:-}" ] && cp "$ORB_RAW" $O/samples.raw || $O/test samples > $O/samples.raw
    n=$($O/test count) i=0 bad=0
    while [ $i -lt $n ]; do
        kit=808
        { [ $i -ge 128 ] && [ $i -ne 232 ]; } && kit=909
        $O/test script $i | "$ORB_DUMP" $kit $O/samples.raw $O/lengths > $O/orb.f32
        $O/test compare $i $O/orb.f32 || bad=$((bad + 1))
        i=$((i + 1))
    done
    echo "$n scenarios, $bad over -60 dB"
    [ $bad = 0 ] || [ -n "${ORB_RAW:-}" ]
fi
cmp $O/golden.txt tests/host/rbdrums.golden && echo "rbdrums: the samples and $(wc -l < $O/golden.txt | tr -d " ") renders as they were"
