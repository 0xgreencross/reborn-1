ReBirth RB-338's drum samples, TR-808 (24) and TR-909 (21): Propellerhead Software's standard kit, from
OpenRB-338's assets/Standard.rbm (github.com/pingw33n/OpenRB-338, commit 17625d8; "orb mod unpack").
Mono, 44.1 kHz, 16 bits: 2 MB. No licence for them is stated: docs/LICENSES_TO_CLEAR.md.

drums.rbp is them packed to 181 KB by tools/rbpack.c (its header has the command), for firmware/src/dsp/rbsmp.h to
play. tools/gen_rb_samples.py turns it into build/gen/x0x_rb_samples.h at each build. The packing's error is 30 to
45 dB under the kicks and the toms and 19 to 28 dB under the noises (snares, hats, cymbals), shaped like the sound.

The public repository has only drums.blank.rbp: the same layout and size, silent (tools/rb_blank.py). A build from it
is the whole firmware with a silent 808 and 909. tools/put_samples.py puts drums.rbp into such a build afterwards.
