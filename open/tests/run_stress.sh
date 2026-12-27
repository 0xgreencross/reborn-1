#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The monkey test (tests/stress.c), sanitizer-built: run_stress.sh [FIRST_SEED [SEEDS [ACTIONS]]]
# A failing seed's actions are in build/stress/SEED.x0x, to replay with build/host/x0x_host.
set -e
cd "$(dirname "$0")/.."
A="${1:-1}"; N="${2:-8}"; ACT="${3:-1200}"
[ -f build/gen/ann_words.h ] || sh host/build_host.sh
U="$(sed -n '/^U="/,/"$/p' host/build_host.sh | tr -d '"' | sed 's/^U=//')"
mkdir -p build/stress build/host
# shellcheck disable=SC2086
${CC:-cc} -g -O1 -fsanitize=address,undefined,float-cast-overflow -fno-sanitize=shift-base -fno-omit-frame-pointer -ffp-contract=off -std=c99 \
    -D_DEFAULT_SOURCE -w -DX0X_HOST -DX0X_STRESS -Ifirmware/src -Ifirmware/src/dsp -Ibuild/gen -o build/host/stress tests/stress.c $U -lm
seq "$A" $((A + N - 1)) | xargs -P "$(getconf _NPROCESSORS_ONLN)" -I{} sh -c \
    './build/host/stress {} '"$ACT"' build/stress/{}.x0x 2> build/stress/{}.log; echo $? > build/stress/{}.rc'
rc=0
for s in $(seq "$A" $((A + N - 1))); do
    if [ "$(cat build/stress/$s.rc)" = 0 ] && ! grep -q 'runtime error' "build/stress/$s.log"; then tail -1 "build/stress/$s.log"
    else rc=1; echo "FAILED seed $s"; tail -"${LINES_SHOWN:-12}" "build/stress/$s.log"; fi
done
exit $rc
