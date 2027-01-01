#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# chip.sh [N0 N1]: random songs N0..N1 on the chip's own code against the plain C. The simulator (host/) runs the C beside each
# hand-written loop, so a fault in the loop itself is never heard there (OTT, 2026-12-31: a sample too many at an odd length).
# Here the whole simulator is compiled for the FM-1; the sound's units are the ones build.sh made (build/o2/dsp_*.s, after
# resched.py and twins.py); pi2c.py turns the instructions into C, and every song has to come out the same to the bit.
# Needs ./build.sh first. Not seen here: two cores at once (run_cores.sh), and what the FM-1's hardware does.
set -e
E=$(cd "$(dirname "$0")" && pwd); W=$(cd "$E/../.." && pwd); A=${1:-0}; B=${2:-39}
TC=${JIELI_TOOLCHAIN:?the FM-1 toolchain}; O=$W/build/chip; CC=$TC/pi32v2/bin/clang; rm -rf $O; mkdir -p $O/h $O/sg; cd $E
cp -r $W/firmware $W/host $O/h/; mkdir $O/h/gen; cp $W/build/gen/* $O/h/gen/
# the effects' memory at the same place in its eight bytes in both, wherever the linker puts it (the echo line's length hangs on it)
sed -i 's/^static int16_t fx_area\[.*POOL;/__attribute__((aligned(8))) &/' $O/h/firmware/src/app/engine.c
grep -q '^__attribute__((aligned(8))) static int16_t fx_area' $O/h/firmware/src/app/engine.c
[ -f $W/build/gen/ann_words.h ] || touch $O/h/gen/ann_words.h
FL="-target pi32v2 -S -w -fno-builtin -mcpu=r3 -mfprev1 -ffp-contract=off -I$E/inc -I$O/h/firmware/hal -I$O/h/firmware/src -I$O/h/firmware/src/dsp -I$O/h/gen -DX0X_RB_EXT=1 -Drep=rep_ -mllvm -pi32v2-large-program=true"
for u in seq/motion app/engine app/specfft; do $CC $FL -O2 $O/h/firmware/src/$u.c -o $O/$(echo $u|tr / _).s & done
for u in seq/sequencer seq/tb3po seq/arp seq/pattern; do [ -f $O/h/firmware/src/$u.c ] && $CC $FL -Os $O/h/firmware/src/$u.c -o $O/$(echo $u|tr / _).s & done
cp $W/build/o2/dsp_*.s $O/
$CC $FL -Os $O/h/host/x0x_host.c -o $O/host.s &
$CC $FL -Os -DEXT ce_libc.c -o $O/libc.s; wait
python3 - $O <<'P'
import sys,os
o=sys.argv[1]; f=open(o+'/ext.s','w')
for k in (0,1):
    p='%s/h/gen/x0x_rb_ext%d.bin'%(o,k)
    if not os.path.exists(p): continue
    b=open('%s/h/gen/x0x_rb_ext%d.bin'%(o,k),'rb').read(); f.write('\t.section\t.rodata\n\t.globl\tce_e%d\nce_e%d:\n'%(k,k)+''.join('\t.byte\t%d\n'%x for x in b))
P
# calls to a function several units have go to one of them, as in the image (tools/twins.py)
python3 $W/tools/twins.py $W/build/hot.json $O/one $O/app_*.s $O/seq_*.s $O/dsp_*.s; mv $O/one/*.s $O/; python3 $E/onename.py $O/app_*.s $O/seq_*.s $O/dsp_*.s
for q in $O/*.s; do perl -0pi -e 's/(if[sf]? \([^\n]*\)) \.Ltmp\d+,\.Ltmp\d+(.*?)\n\s*dummy[^\n]*/$1 {$2\n}/sg' $q; done
sed -i -E 's/\[--sp\] = rets/[--sp] = {rets}/; s/^(\s*)pc = \[sp\+\+\]/\1{pc} = [sp++]/' $O/*.s
python3 $E/pi2c.py $O/x.c $O/*.s
gcc -O1 -fmax-errors=20 -w -fwrapv -ffp-contract=off -I$E -o $O/emu native.c $O/x.c -lm
# the plain simulator, its echo line as long as on the chip (there the mixer's structs are smaller, and the line gets the rest)
cp -r $W/tools $W/web $W/ui $W/assets $O/h/ 2>/dev/null || true
python3 $E/sizes.py $O/h $TC
(cd $O/h && X0X_HOST_OUT=$O/host sh host/build_host.sh >/dev/null)
python3 $E/gen.py $A $((B + 1)) $O/sg
seq $A $B | xargs -P "$(getconf _NPROCESSORS_ONLN)" -I{} sh $E/one.sh $O {} > $O/log
grep -v "diff max 0 " $O/log || true
N=$(grep -c "diff max 0 " $O/log || true); echo "chip: $N of $((B - A + 1)) songs the same to the bit"; [ "$N" -eq $((B - A + 1)) ]
