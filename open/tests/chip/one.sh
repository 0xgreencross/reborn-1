#!/bin/sh
# one.sh DIR N: song N on both
d=$1/t$2; mkdir -p $d/h $d/e; (printf 'load 5\nwav a.wav\n'; cat $1/sg/s$2.x0x; echo wavstop) > $d/s.x0x
timeout 300 $1/host $d/s.x0x $d/h >/dev/null 2>&1; timeout 300 $1/emu $d/s.x0x $d/e >$d/log 2>&1 || echo "$2 rc $?"
echo "$2 $(python3 $(dirname $0)/cmp.py $d/h/a.wav $d/e/a.wav)"; rm -rf $d
