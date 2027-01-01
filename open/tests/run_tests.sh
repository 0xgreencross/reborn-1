#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# X0X host tests: the maths, the sequencer + TB-3PO (against schwung-tb3po), each engine
# against its reference implementation, and the whole firmware app in the simulator
# (tests/scenarios/*.x0x: UI, patterns, persistence, MIDI clock), with screenshots and
# audio in build/scenarios/. Needs the reference sources (see tests/host/run_*.sh).
#   tests/run_tests.sh
set -u
cd "$(dirname "$0")/.."
CC="${CC:-cc}"
FAIL=0
OUT=build/host
mkdir -p "$OUT" build/scenarios
run() {
    name="$1"; shift
    if "$@" > "$OUT/$name.log" 2>&1; then
        echo "  ok   $name"
    else
        echo "  FAIL $name (see $OUT/$name.log)"
        tail -15 "$OUT/$name.log" | sed 's/^/       /'
        FAIL=1
    fi
}
W="-O2 -ffp-contract=off -Wall -Wextra -Wdouble-promotion -Werror"
run fastmath sh -c "$CC -O2 -ffp-contract=off -Wall -Wextra -Werror -o $OUT/fastmath_test tests/host/fastmath_test.c -lm && $OUT/fastmath_test"   # its reference is double on purpose
run ble-clock sh -c "$CC -O2 -Wall -Wno-unused-function -o $OUT/ble_clock_test tests/host/ble_clock_test.c -lm && $OUT/ble_clock_test"
TB3PO_REF="${TB3PO_REF:-../schwung-tb3po/src/dsp/tb3po.c}"
seq_test() {
    if [ -f "$TB3PO_REF" ]; then
        ref="$(cd "$(dirname "$TB3PO_REF")" && pwd)/$(basename "$TB3PO_REF")"
        $CC -O2 -ffp-contract=off -Wall -Wextra "-DREF_TB3PO=\"$ref\"" -o $OUT/seq_test tests/host/seq_test.c \
            firmware/src/seq/sequencer.c firmware/src/seq/tb3po.c firmware/src/seq/pattern.c || return 1
    else
        echo "(no schwung-tb3po checkout at $TB3PO_REF: the TB-3PO comparison is skipped)"
        $CC -O2 -ffp-contract=off -Wall -Wextra -o $OUT/seq_test tests/host/seq_test.c \
            firmware/src/seq/sequencer.c firmware/src/seq/tb3po.c firmware/src/seq/pattern.c || return 1
    fi
    $OUT/seq_test
}
run sequencer seq_test
run arp sh -c "$CC $W -fsanitize=address,undefined -o $OUT/arp_test tests/host/arp_test.c firmware/src/seq/arp.c firmware/src/seq/tb3po.c firmware/src/seq/sequencer.c firmware/src/seq/pattern.c && $OUT/arp_test"
run encoder sh -c "$CC -O2 -w -Ifirmware/hal -o $OUT/encoder_test tests/host/encoder_test.c && $OUT/encoder_test"
run bass303_lite sh -c "$CC -std=c99 -O2 -ffp-contract=off -w -Ifirmware/src/dsp -Ifirmware/src -o $OUT/bass303_lite_test tests/host/bass303_lite_test.c firmware/src/dsp/bass303.c -lm && $OUT/bass303_lite_test"
run bass303_drive sh -c "$CC -std=c99 -O2 -ffp-contract=off -w -Ifirmware/src/dsp -Ifirmware/src -o $OUT/bass303_drive_test tests/host/bass303_drive_test.c firmware/src/dsp/bass303.c -lm && $OUT/bass303_drive_test"
# Drive, Volume and the drive type turned while a note sounds: no zipper or click (the slew)
run bass303_slew sh -c "$CC -std=c99 -O2 -ffp-contract=off -w -Ifirmware/src/dsp -Ifirmware/src -o $OUT/bass303_slew_test tests/host/bass303_slew_test.c firmware/src/dsp/bass303.c -lm && $OUT/bass303_slew_test"
run uac sh -c "$CC -O2 -w -Ifirmware/src -Ifirmware/hal -o $OUT/uac_test tests/host/uac_test.c -lm && $OUT/uac_test"
run trs sh -c "$CC -O2 -w -Ifirmware/src -Ifirmware/hal -o $OUT/trs_test tests/host/trs_test.c && $OUT/trs_test"
run bluetooth sh tests/bt/run.sh                    # the Bluetooth stack, against a simulated radio, and its glue
run undo sh -c "$CC -O2 -Wall -Wextra -Wno-unused-function -o $OUT/undo_test tests/host/undo_test.c && $OUT/undo_test"
run battery sh -c "$CC $W -o $OUT/batt_test tests/host/batt_test.c && $OUT/batt_test"
run lz sh -c "$CC $W -o $OUT/lz_test tests/host/lz_test.c && $OUT/lz_test"
run motion sh -c "$CC $W -o $OUT/motion_test tests/host/motion_test.c firmware/src/seq/motion.c && $OUT/motion_test"
# the drum tables and samples the DSP tests below include (build/gen, as the host build makes them)
mkdir -p build/gen
python3 tools/gen_drum_tables.py build/gen/x0x_drum_tables.h >/dev/null
python3 tools/gen_rb_samples.py build/gen/x0x_rb_samples.h >/dev/null
run drum-decay sh -c "$CC $W -Wno-double-promotion -Ifirmware/src/dsp -Ibuild/gen -o $OUT/drum_decay_test tests/host/drum_decay_test.c firmware/src/dsp/rbdrum.c firmware/src/dsp/drum808.c firmware/src/dsp/drum909.c -lm && $OUT/drum_decay_test"
run drum-pan sh -c "$CC -O2 -ffp-contract=off -w -Ifirmware/src/dsp -Ifirmware/src -Ibuild/gen -o $OUT/drum_pan_test tests/host/drum_pan_test.c firmware/src/dsp/rbdrum.c firmware/src/dsp/drum909.c firmware/src/dsp/drum808.c -lm && $OUT/drum_pan_test"
# the 303, 909 and 808 bit for bit as their golden renders (tests/host/dsp_hash.golden): a speed-up changes no sample
run dsp-hash sh -c "$CC $W -Ifirmware/src/dsp -Ifirmware/src -Ibuild/gen -o $OUT/dsp_hash_test tests/host/dsp_hash_test.c firmware/src/dsp/bass303.c firmware/src/dsp/rbdrum.c firmware/src/dsp/drum909.c firmware/src/dsp/drum808.c -lm && $OUT/dsp_hash_test tests/host/dsp_hash.golden"
# the drums' first moments unpacked ahead of the hit: the same to the bit, and nothing read or written outside them
run heads sh -c "$CC $W -g -DX0X_HOST -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=undefined -Ifirmware/src/dsp -Ifirmware/src -Ibuild/gen -o $OUT/heads_test tests/host/heads_test.c firmware/src/dsp/rbdrum.c firmware/src/dsp/drum909.c firmware/src/dsp/drum808.c -lm && $OUT/heads_test"
# the spectrum screen's FFT, levels and MAX against a plain DFT in double
run spectrum sh -c "$CC -O2 -ffp-contract=off -Wall -Wextra -Wno-unused-parameter -Wno-unused-function -o $OUT/spectrum_test tests/host/spectrum_test.c firmware/src/app/specfft.c -lm && $OUT/spectrum_test"
run stereo sh -c "$CC -O2 -ffp-contract=off -w -Ifirmware/src/dsp -Ifirmware/src -Ibuild/gen -o $OUT/stereo_test tests/host/stereo_test.c firmware/src/dsp/master.c firmware/src/dsp/fxbus.c -lm && $OUT/stereo_test"
run reverb sh -c "$CC $W -Wno-double-promotion -Ifirmware/src/dsp -Ifirmware/src -Ibuild/gen -o $OUT/reverb_test tests/host/reverb_test.c -lm && $OUT/reverb_test"
run master sh -c "$CC $W -Wno-double-promotion -o $OUT/master_test tests/host/master_test.c firmware/src/dsp/master.c -lm && $OUT/master_test"
run mixer sh -c "$CC $W -Wno-double-promotion -o $OUT/mixer_test tests/host/mixer_test.c firmware/src/dsp/mixer.c -lm && $OUT/mixer_test"
for t in bus master; do run $t-loop sh -c "$CC -O2 -w -ffp-contract=off -Ifirmware/src/dsp -Ifirmware/src -o $OUT/${t}_loop_test tests/host/${t}_loop_test.c -lm && $OUT/${t}_loop_test"; done
run fxmem sh -c "$CC $W -o $OUT/fxmem_test tests/host/fxmem_test.c firmware/src/dsp/fxmem.c && $OUT/fxmem_test"
run fxslot sh -c "$CC $W -Wno-double-promotion -o $OUT/fxslot_test tests/host/fxslot_test.c firmware/src/dsp/fxslot.c firmware/src/dsp/mixer.c -lm && $OUT/fxslot_test"
run fxslot-pieces sh -c "$CC $W -Wno-double-promotion -Ifirmware/src/dsp -Ibuild/gen -o $OUT/fxslot_pieces_test tests/host/fxslot_pieces_test.c firmware/src/dsp/fxslot.c firmware/src/dsp/mixer.c -lm && $OUT/fxslot_pieces_test"
run fxsweep sh -c "$CC -std=c99 -O2 -g -w -D_DEFAULT_SOURCE -fsanitize=address,undefined,float-cast-overflow -fno-sanitize=shift-base -fno-sanitize-recover=undefined -Ifirmware/src -Ifirmware/src/dsp -o $OUT/fxsweep_test tests/host/fxsweep_test.c firmware/src/dsp/fxslot.c firmware/src/dsp/fxins.c firmware/src/dsp/mixer.c -lm && $OUT/fxsweep_test"
run stress sh tests/run_stress.sh 1 8 500            # the whole app played at random (tests/stress.c)
run fxins sh -c "$CC $W -Wno-double-promotion -D_DEFAULT_SOURCE -o $OUT/fxins_test tests/host/fxins_test.c firmware/src/dsp/fxins.c firmware/src/dsp/mixer.c -lm && $OUT/fxins_test"
for t in fxbus rbdrums bass303 rb303; do
    [ -f "tests/host/run_$t.sh" ] && run "$t" sh "tests/host/run_$t.sh"
done
run storage sh -c "$CC -O2 -o $OUT/storage_test tests/storage_test.c && $OUT/storage_test"
run flash-ok sh -c "$CC -std=c99 -Wall -Wextra -Werror -o $OUT/flash_ok_test tests/host/flash_ok_test.c && $OUT/flash_ok_test"   # firmware/hal/fm1_flash_ok.h: the flash parts the storage may use
run clock sh -c "$CC -std=c99 -Wall -Wextra -Werror -o $OUT/clock_test tests/host/clock_test.c && $OUT/clock_test"   # firmware/hal/fm1_clock.h: 360 MHz after V16's boot loader too, nothing written after V15's
# backup and restore over USB (firmware/src/backup.c) on storage.c over a simulated flash: the stream's frames, a
# restore refused, cut or damaged changing nothing, SEL restoring it all, a power cut at each write: the old project
# or the new, whole. Then tools/fm1_backup.py against a simulated X0X, on that image
run backup sh -c "$CC -std=c99 -Wall -Wextra -Werror -Wno-unused-function -O2 -o $OUT/backup_test tests/backup_test.c && $OUT/backup_test $OUT/backup.x0b"
run x0x-backup python3 tests/x0x_backup_test.py $OUT/backup.x0b
# the web backup page (web/backup/index.html): the same bytes as fm1_backup.py's on that conversation, replayed;
# then a simulated X0X: a backup and a restore byte for byte, STOP FIRST, HOME, a damaged or another firmware's file
# not sent
if command -v node >/dev/null 2>&1; then
    run backup-page sh -c "python3 tests/x0x_backup_record.py $OUT/backup.x0b $OUT/backup_transcript.json && \
        node tests/host/backup_page_test.mjs $OUT/backup_transcript.json"
    # the web installer's handshake (web/fm1ota.js): an X0X that answers M-UPGRADE 3.11's query short and its whole
    # identity to the one with 01, older builds, M-VAVE's firmware, the loader
    run installer-hs node tests/host/installer_hs_test.mjs
fi
# the M-UPGRADE handshake (firmware/src/ota.c): a release's identity cut to NAME_ and three digits for the plain
# query (M-UPGRADE 3.11), the whole one for the query with body 01; a dev build's; the update loader's, whole
for m in long short loader; do
    case $m in long) f="" ;; short) f="-DTEST_ID='\"FM-1_900\"'" ;; loader) f="-DFELUCCA_LOADER=1" ;; esac
    run "ota-hs-$m" sh -c "$CC -std=c11 -O1 -Wall -Wextra -Werror -Wno-unused-function $f -o $OUT/ota_hs_$m tests/ota_hs_test.c && $OUT/ota_hs_$m"
done
# the update path, against the firmware package (Felucca's tests; needs ./build.sh)
if [ -f build/x0x.fwsc ]; then
    run ota-entry sh -c "$CC -o $OUT/ota_test tests/ota_test.c && $OUT/ota_test build/x0x.fwsc"
    if [ -z "${AC79_SDK:-}" ]; then
        echo "  skip update-loader (needs AC79_SDK, as the build)"
    else
    run update-loader sh -c "head -c 200000 build/x0x.bin > $OUT/old_app.bin && \
        python3 tools/fm1pkg_make.py $OUT/old_app.bin build/loader/ota.bin $OUT/old.fwsc >/dev/null && \
        $CC -o $OUT/ldr_test tests/ldr_test.c && $OUT/ldr_test $OUT/old.fwsc build/x0x.fwsc"
    fi
    run installer python3 tests/install_test.py
else
    echo "  skip update-path tests (no build/x0x.fwsc: run ./build.sh)"
fi
run host-build sh host/build_host.sh
# the sound's hand-written loops as the FM-1 runs them, whole songs against the plain C
if [ -n "${JIELI_TOOLCHAIN:-}" ] && ls build/o2/dsp_*.s >/dev/null 2>&1; then
    run chip-code sh tests/chip/chip.sh
else
    echo "  skip chip-code (needs JIELI_TOOLCHAIN and ./build.sh)"
fi
# the packed RAM code (tools/pack16.py, src/unpack.h), whole and damaged; the build's own if there is one
run unpack sh -c "f=build/hottext.bin; [ -f \$f ] || f=firmware/src/dsp/fxins.c; head -c \$((\$(wc -c < \$f) / 4 * 4)) \$f > $OUT/unpack.raw && python3 tools/pack16.py $OUT/unpack.raw $OUT/unpack.bin && $CC -std=c99 -Wall -Wextra -Werror -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=undefined -Ifirmware/src -o $OUT/unpack_test tests/host/unpack_test.c && $OUT/unpack_test $OUT/unpack.raw $OUT/unpack.bin"
# the chip's filter unit: its driver against a unit made from what an FM-1 answered
run eqhal sh -c "$CC -O1 -Wall -std=c99 -ffp-contract=off -Ifirmware/src -Ifirmware/src/dsp -Ibuild/gen -o $OUT/eqhal_test tests/host/eqhal_test.c firmware/src/dsp/mixer.c -lm && $OUT/eqhal_test"
run eqcores sh -c "$CC -O1 -Wall -std=c99 -ffp-contract=off -Ifirmware/src -Ifirmware/src/dsp -Ibuild/gen -o $OUT/eqcores_test tests/host/eqcores_test.c firmware/src/dsp/mixer.c -lm -lpthread && $OUT/eqcores_test"
# every pot has a knob on some page
run reach sh -c "$CC -O1 -w -std=c99 -ffp-contract=off -D_DEFAULT_SOURCE -DX0X_HOST -Ifirmware/src -Ifirmware/src/dsp -Ibuild/gen -o $OUT/reach_test tests/host/reach_test.c \
    $(sed -n '/^U="/,/"$/p' host/build_host.sh | tr -d '"' | sed 's/^U=//' | tr '\n' ' ') -lm && $OUT/reach_test"
# every skin: every screen, every value, each text fits
run skins sh -c "$CC -O1 -w -std=c99 -ffp-contract=off -D_DEFAULT_SOURCE -DX0X_HOST -Ifirmware/src -Ifirmware/src/dsp -Ibuild/gen -o $OUT/skins_test tests/host/skins_test.c \
    $(sed -n '/^U="/,/"$/p' host/build_host.sh | tr -d '"' | sed 's/^U=//' | tr '\n' ' ') -lm && $OUT/skins_test"
# the drums' black keys light up with their hits
run keylights sh -c "$CC -O1 -w -std=c99 -ffp-contract=off -D_DEFAULT_SOURCE -DX0X_HOST -Ifirmware/src -Ifirmware/src/dsp -Ibuild/gen -o $OUT/keylights_test tests/host/keylights_test.c \
    $(sed -n '/^U="/,/"$/p' host/build_host.sh | tr -d '"' | sed 's/^U=//' | tr '\n' ' ') -lm && $OUT/keylights_test"
# every key's light at the FM-1's pins, through its own code (plat_fm1.c's lights, cut out here, and the timer tick)
run ledpins sh -c "sed -n '/^static uint8_t led_pos\[/,/^\/\* MIDI: /p' firmware/src/app/plat_fm1.c | sed '\$d' > build/gen/leds_fm1.h && \
    $CC -O1 -w -std=gnu99 -ffp-contract=off -D_DEFAULT_SOURCE -DX0X_HOST -Ifirmware/src -Ifirmware/src/dsp -Ibuild/gen -o $OUT/ledpins_test tests/host/ledpins_test.c \
    $(sed -n '/^U="/,/"$/p' host/build_host.sh | tr -d '"' | sed 's/^U=//' | tr '\n' ' ') -lm && $OUT/ledpins_test"
# the boot splash in every skin: the same picture whether its two pictures fit packed or not, and it ends on the first screen
run splash sh -c "$CC -O1 -w -std=c99 -ffp-contract=off -D_DEFAULT_SOURCE -DX0X_HOST -Ifirmware/src -Ifirmware/src/dsp -Ibuild/gen -o $OUT/splash_test tests/host/splash_test.c \
    $(sed -n '/^U="/,/"$/p' host/build_host.sh | tr -d '"' | sed 's/^U=//' | tr '\n' ' ') -lm && $OUT/splash_test"
# the MIDI CC map (engine.c): the drum voices' pots by name, every CC its pot's own (or an alias), a value out and
# back in unchanged (after the host build: the engine needs its generated tables)
ENG_U="$(echo firmware/src/dsp/rbdrum.c firmware/src/dsp/drum909.c firmware/src/dsp/drum808.c firmware/src/dsp/bass303.c firmware/src/dsp/rb303.c \
    firmware/src/dsp/fxbus.c firmware/src/dsp/master.c firmware/src/dsp/fxmem.c firmware/src/dsp/mixer.c firmware/src/dsp/fxslot.c firmware/src/dsp/fxins.c firmware/src/seq/sequencer.c firmware/src/seq/tb3po.c \
    firmware/src/seq/arp.c firmware/src/seq/pattern.c firmware/src/seq/motion.c firmware/src/app/engine.c)"
run midicc sh -c "$CC -O2 -ffp-contract=off -std=c99 -Wall -Wextra -Wno-unused-function -Wno-unused-parameter -DX0X_HOST \
    -Ifirmware/src -Ifirmware/src/dsp -Ibuild/gen -o $OUT/midicc_test tests/host/midicc_test.c $ENG_U -lm && $OUT/midicc_test"
# a harder hit is never quieter, through the whole engine and the master, effects on or off
run loudness sh -c "$CC -O2 -ffp-contract=off -std=c99 -D_DEFAULT_SOURCE -Wall -Wextra -Wno-unused-function -Wno-unused-parameter -DX0X_HOST \
    -Ifirmware/src -Ifirmware/src/dsp -Ibuild/gen -o $OUT/loudness_test tests/host/loudness_test.c $ENG_U -lm && $OUT/loudness_test"
# every knob of the mixer, the master, the effects, the inserts, the drums and the 303 turned and jumped while it
# plays: no click over what the sound does by itself, and it arrives; mutes at once (tests/host/click_test.c)
run clicks sh -c "$CC -O2 -ffp-contract=off -std=c99 -D_DEFAULT_SOURCE -Wall -Wextra -Wno-unused-function -Wno-unused-parameter -DX0X_HOST \
    -Ifirmware/src -Ifirmware/src/dsp -Ibuild/gen -o $OUT/click_test tests/host/click_test.c $ENG_U -lm && \
    printf '%s\n' master fx mix bus ret slot ins drum bass sends mute | xargs -P $(getconf _NPROCESSORS_ONLN) -I{} $OUT/click_test {}"
# one bad number in anything the sound remembers: the sound is back at once and nothing of it stays (a 24th of the places
# each time here; `guard_test SETUP` alone: all of them, a minute and a half on four cores)
run guard sh -c "$CC -O2 -ffp-contract=off -std=c99 -D_DEFAULT_SOURCE -Wall -Wextra -Wno-unused-function -Wno-unused-parameter -Wno-unused-variable -DX0X_HOST \
    -Ifirmware/src -Ifirmware/src/dsp -Ibuild/gen -o $OUT/guard_test tests/host/guard_test.c ${ENG_U%firmware/src/app/engine.c} -lm && \
    printf '%s\n' 0 1 2 3 | xargs -P $(getconf _NPROCESSORS_ONLN) -I{} $OUT/guard_test {} {} 24"
if command -v emcc >/dev/null 2>&1 && command -v node >/dev/null 2>&1; then   # the browser build, when it can be built
    printf 'wav emu_ref.wav\nwait 500\ntapkey b0\ntapkey w0\ntapkey w8\ntap PLAY\nwait 2960\nwavstop\n' > build/host/emu_ref.x0x
    run emu sh -c "sh web/emu/build.sh >/dev/null 2>&1 && build/host/x0x_host build/host/emu_ref.x0x build/host >/dev/null && \
        node tests/host/emu_test.mjs build/emu/x0x.wasm build/host/emu_ref.wav"
fi
run vain sh -c "X0X_HOST_DEFS='-DX0X_HOST_THREADS -pthread' X0X_HOST_OUT=$OUT/x0x_threads sh host/build_host.sh >/dev/null 2>&1 && mkdir -p build/scenarios/vain && for r in 1 77777 3000000001; do X0X_RUBBISH=\$r $OUT/x0x_threads tests/host/vain.x0x build/scenarios/vain || exit 1; done"
# the scenarios, as many at a time as there are cores; then each one's result, in order
ls tests/scenarios/*.x0x | xargs -P "$(getconf _NPROCESSORS_ONLN)" -I{} sh -c 'n=$(basename {} .x0x); mkdir -p build/scenarios/$n
    build/host/x0x_host {} build/scenarios/$n > build/scenarios/$n/run.log 2>&1; echo $? > build/scenarios/$n/rc'
for s in tests/scenarios/*.x0x; do
    n=$(basename "$s" .x0x)
    run "scenario-$n" sh -c "cat build/scenarios/$n/run.log; exit \$(cat build/scenarios/$n/rc)"
done
# the two cores: the same output as one, and no data shared while both work
run cores sh tests/run_cores.sh
[ $FAIL -eq 0 ] && echo "all tests passed" || echo "TESTS FAILED"
exit $FAIL
