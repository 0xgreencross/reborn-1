# ReBorn-1 for the M-VAVE FM-1

ReBorn-1 turns the M-VAVE FM-1 into a groovebox: a **909**, an **808** and two **303s** with a bass line generator, all
playing at once. Each part can play its own pattern, you can string patterns into a song, and you can record knob moves.
There is a mixer with inserts and four send effects, and four skins to choose from. Over USB, the FM-1 is both a MIDI device
and an audio input with ten channels, with no driver needed.

- **Play it in your browser** (no FM-1 needed): <https://reborn.greencross.art/play/>
- **Install it** (Chrome or Edge, with the FM-1 plugged in): <https://reborn.greencross.art/#beta>
- **Control it from a bigger screen** (Bluetooth or USB): <https://reborn.greencross.art/control/>
- **Send feedback** (with your install link): <https://reborn.greencross.art/feedback/>
- **Read the manual**: <https://reborn.greencross.art/manual/>, or [docs/MANUAL.md](docs/MANUAL.md)
- **What's new**: [docs/NEW.md](docs/NEW.md)

> **ReBorn-1 is in beta.** In our heaviest test, with every effect slot full, all 22 drums hitting at once and both 303s playing, BETA 17
> stayed under 92 % load on three FM-1s and nothing dropped out. If a project ever asks for more, it trades a little sound quality
> to keep playing. Installing it is at your own risk. The install page can put M-VAVE's firmware back, an FM-1
> that keeps crashing starts in a safe mode, and the manual's Troubleshooting chapter covers the rest.

> **Is there an M-VAVE logo under your FM-1's screen?** Then you have the newer version. One tester has ReBorn-1 running on it. We haven't confirmed the sound, saving or updating there yet, and another person told us there was no sound after installing. We don't know why yet. You can put M-VAVE's firmware back if you need to.

It is built on [X0X](https://github.com/charlesvestal/fm1-x0x) by Charles Vestal. Below, and in the code, X0X is the name of
that base.

## What's inside

| Part | What it is | Based on |
|---|---|---|
| 909 | 11 voices: ReBirth's, sample for sample | [OpenRB-338](https://github.com/pingw33n/OpenRB-338) |
| 808 | 11 tracks, ReBirth's too, including the tom/conga, rim/claves and clap/maracas switches | OpenRB-338 |
| 303 A and B | Open303 with Devilfish-style ranges, each with a TB-3PO line generator | [schwung-303](https://github.com/charlesvestal/schwung-303), [schwung-tb3po](https://github.com/charlesvestal/schwung-tb3po) |

Each part has its own step length (up to 64 steps) and rate, so parts can drift against each
other. Pattern changes wait for the end of the bar, and patterns can be chained.

X0X is a fork of [Felucca](https://github.com/hugelton/Felucca) by Leo Kuroshita (Hügelton
Instruments). It keeps Felucca's foundations (the hardware layer, USB, the update loader, the web
installer and the storage) and replaces the instrument on top.

## Building and testing

[BUILDING.md](BUILDING.md) explains the toolchain. In short:

```
tests/run_tests.sh      # the maths, the sequencer, every engine against its original, the app in a simulator
./build.sh              # build/x0x.fwsc
```

`host/x0x_host` runs the whole app on a computer from a script (`tests/scenarios/*.x0x`). Button
presses, keys, knob turns and MIDI go in; audio and screenshots come out. That's how most of
X0X is tested before it reaches the FM-1.

## Licence and credits

X0X is GPL-3.0-only, like Felucca, 9W9, 8W8 and schwung-tb3po. Open303 (by Robin Schmidt) is
MIT. The 808
and the 909 are ported from OpenRB-338 (GPL-3.0) and play ReBirth's samples (Propellerhead Software).
The effects come from 9W9 and ER-99 (Matthew Cieplak, GPL-3.0). The fonts are Barlow
Semi Condensed and Terminus (SIL OFL 1.1).

The second core follows what keremimo's [Melodee](https://github.com/keremimo/melodee) found on the
device (how to start it, the jobs done kept in a register), with zednaked's
[Jangada](https://github.com/zednaked/jangada) measurements and mailbox layout.

The 303's render in passes, the 909's sample voices past their end and the 808's metal bank by
blocks are after [Optimist](https://github.com/w0ts/optimist) (henri), a fork of X0X: the same
sound, bit for bit, for less of the CPU.

Felucca's own assets that aren't under its GPL (the icon set, the panel photo and the Hügelton
drum pack) aren't part of this fork.

M-VAVE and FM-1 are trademarks of their owners. TR-808, TR-909 and TB-303 are Roland trademarks,
used here only to describe what the parts are modelled on. X0X isn't affiliated with or endorsed
by M-VAVE, Roland or Hügelton Instruments.
