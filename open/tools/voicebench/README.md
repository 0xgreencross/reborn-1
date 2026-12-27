# Voice bench (ReBorn-1)

Measures how close a voice comes to a recording of the real machine, by numbers, so tuning does
not depend on anyone's ear.

- `vb_render` renders one hit or note with the firmware's own DSP (`build.sh` builds it).
- `bench.py` compares a render with a reference recording and estimates undocumented knob positions.
- `selftest.py` proves the method: our own voices at hidden settings, sent through a made-up
  recording chain (low cut, high cut, presence bump, gain, noise, pre-roll, 48 kHz round trip),
  must be found again (within 8 of 127 knob steps) and score far better than a wrong setting.

## How recording colour and unknown settings are handled

- **Chain-invariant features first.** Each 1/3-octave band's envelope is normalised to its own
  peak, so a static EQ or gain changes nothing; the main partial's pitch comes from the phase
  advance between frames, not from a magnitude peak that an EQ tilt can move.
- **One chain per session.** Takes with documented knobs from the same recording session give the
  chain's EQ (`estimate_chain`, a smooth curve shared by all of them). Every candidate render goes
  through that EQ as a minimum-phase filter before comparing, so the low cut's tilt and delay bias
  both sides alike. Without anchors the EQ is fitted per take, and knobs that act like an EQ (a
  filter cutoff, a snare's noise level) are then poorly determined: the bench says so by needing
  anchors for them.
- **Unknown knobs are parameters.** `KNOB=?` (or `?lo:hi`) is estimated by differential evolution;
  documented knobs are fixed.

## Use

    sh tools/voicebench/build.sh
    python3 tools/voicebench/bench.py score REF.wav 909 BD Tune=64 Decay=90 vel=1 len=0.8
    python3 tools/voicebench/bench.py fit   REF.wav 909 BD Tune=? Decay=? Attack=40 vel=1 len=0.8
    python3 tools/voicebench/selftest.py

The distance is in dB of envelope error, plus pitch error / 25 cents, plus tone error in dB after
the chain. Same sound = 0; the self-test's right settings score about 1 to 2.5 through the made-up
chain, wrong ones 6 to 50.
