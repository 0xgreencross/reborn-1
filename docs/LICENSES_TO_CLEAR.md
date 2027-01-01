# ReBorn-1: licences and rights to clear

Everything third-party that ReBorn-1 uses, ships, builds with or measures against, and what you
may want to clear. Claude keeps this list current; clearing is yours. "Ships" = in the firmware
or the repository. "Reference only" = used inside the cloud bench, never shipped.

## A. Code that ships (all compatible with the firmware's GPL-3.0)

| What | Where it comes from | Licence | Your action |
|---|---|---|---|
| Platform: boot, USB, storage, update, installer | Felucca (Hügelton Instruments) via X0X | GPL-3.0-only | ReBorn-1 must stay GPL-3.0 and publish its source when distributed |
| X0X app, engine, sequencer, UI | X0X (charlesvestal/fm1-x0x) | GPL-3.0-only | as above |
| FX bus and drive stages (the 909's voices until 2026-12-22; that 909 now only in the tests) | 9W9 (athousanddetails), after ER-99 (Matthew Cieplak) | GPL-3.0 | as above |
| 909 hi-hat, ride, crash samples: no longer shipped, only in `open/tests/fixtures/909` | ER-99 via 9W9 | GPL-3.0 | only if the repository is published |
| 808 voices: no longer shipped (replaced 2026-12-22) | 8W8 (athousanddetails); rim shot after sc808 | GPL-3.0 | nothing |
| 303 voice | Open303 (Robin Schmidt, MIT) via schwung-303; Devilfish parts after jc303; RAT drive after dm-Rat | GPL-3.0 (Open303 parts MIT) | keep the MIT notice |
| Break generator | schwung-breakbeat (mestela), "used with the author's permission", no licence file | permission only | **dropped**: the break player was removed in BETA 7 (2026-12-26). Only builds up to BETA 6 contain it |
| Speed-ups | Optimist (w0ts) | GPL-3.0-only | as above |
| Screen reader, flash list, handshake tests | fm1-base (Charles Vestal, Laurens) | MPL-2.0 | keep MPL notices |
| Fonts | Barlow, Terminus | SIL OFL 1.1 | keep licence files |
| ReBorn-1's own additions (11-channel USB audio, voice bench) | written for this project | GPL-3.0-only | none |

## B. Build tools (used, not shipped)

| What | Licence | Your action |
|---|---|---|
| JieLi Linux toolchain (pkgman.jieliapp.com) | proprietary, free download | check redistribution terms if you ever ship a build environment |
| Three AC79 SDK files placed in the update package (uboot.boot, cfg_tool.bin, eq_cfg_hw.bin) | Apache-2.0 | keep the Apache notice with released packages |

## C. Reference material (measured only, never shipped or committed)

| What | Licence / terms as stated | Notes | Your action |
|---|---|---|---|
| openrb-338 (pingw33n), run as a tool to render ReBirth 303 audio | GPL-3.0 label; its engine is translated from a disassembly of ReBirth 2.01 and it bundles Propellerhead's samples and panel art | used to render references and, since you chose the port, as the source of shipped code (see below) | see the shipped-code row below |
| **openrb-338's TB-303 engine, ported to C and SHIPPED** (`open/firmware/src/dsp/rb303.c`, `rb303_pitch.h`, `rb303_note.h`, `tools/rb303_orb_dump.rs`; from openrb-338 commit 17625d8, `crates/orb-engine/src/tb303.rs` and `tables/mod.rs`) | GPL-3.0 label on openrb-338; but its 303 is a translation of ReBirth RB-338 2.01's machine code, so Reason Studios (Propellerhead) may hold rights in the algorithm's expression and constants | the firmware's default 303 model "RB-1"; no samples or art are copied, and no ReBirth name is in the product | clear with Reason Studios (or decide to ship only the X0X model) before publishing |
| **openrb-338's TR-808 and TR-909 engines, ported to C and SHIPPED** (`open/firmware/src/dsp/{rbdrum,drum808,drum909}.*`, `tools/gen_rb_samples.py`, `tools/rb_drums_orb_dump.rs`; commit 17625d8, `crates/orb-engine/src/{drums,tr808,tr909}.rs`, `tables/`) | GPL-3.0 label; translated from a disassembly of ReBirth 2.01 | the 808 and the 909, since you asked for ReBirth's drum machines (2026-12-22) | as for its TB-303: whether a translation of ReBirth's code may be published |
| **ReBirth RB-338's 45 drum samples, SHIPPED packed** (`open/assets/rebirth/drums.rbp`, in every firmware build and in the public repository since 2026-12-27), from OpenRB-338's `Standard.rbm` | Propellerhead Software (Reason Studios); **no licence stated** | the 808's and the 909's sounds | permission from Reason Studios before the firmware or the repository is given to anyone else |
| Michael Fischer TR-808 set (1994, aminet mods/smpl/tr-808) | "absolutely free", no restrictions stated | recorded from a real TR-808 (serial 103852) | none expected |
| Rob Roy TR-909 set (1995, aminet mods/smpl/tr-909) | free; copy allowed; no selling; don't modify the samples or text | normalized | fine for internal measurement; don't redistribute altered copies |

## D. Names and trademarks

| What | Owner | Notes | Your action |
|---|---|---|---|
| "ReBorn-1" | (yours) | close to "ReBirth" (Reason Studios trademark) | consider a trademark search |
| TB-303, TR-808, TR-909 | Roland | X0X uses them only descriptively; the USB channel names say "808 L", "909 R" | decide whether descriptive use is fine for ReBorn-1 |
| ReBirth, RB-338 | Reason Studios (Propellerhead) | not in the firmware's name or screens; the manual's credits name ReBirth as the source of the 808 and 909 | none, as long as it stays out |
| M-VAVE, FM-1 | their owners | the hardware we run on | none for personal use; check before selling |
| SSL, Binson Echorec and other gear names (planned effects and mixer) | their owners | listed in section F4 | see F4 |

## E. Radio

ReBorn-1 now turns the Bluetooth LE radio on (2026-12-22; Wi-Fi stays off). GLO > BLUETOOTH turns it off.

| Source | What we use | Terms | To clear |
|---|---|---|---|
| Optimist, Henri David (github.com/w0ts/optimist) | the Bluetooth LE stack, `open/firmware/src/ble/`, and its tests | GPL-3.0-only OR MPL-2.0 | keep the notices; fits our GPL-3.0 |
| fm1-base, Charles Vestal (github.com/charlesvestal/fm1-base, c4a7334) | the copy of the stack we took, its test programs | MPL-2.0 | keep the notices, publish changes to its files |
| felucca-bsp, Hügelton Instruments and contributors (in fm1-base) | the radio driver, `open/firmware/hal/fm1_ble*.h`, `fm1_rf_regs.h` | as each file's header says (MPL-2.0 or Apache-2.0) | keep the notices |
| fm1-base / felucca-bsp | the power setup in `open/firmware/hal/fm1_sys.h` (`fm1_power_stock`) | MPL-2.0 | keep the notice |
| JieLi AC79 SDK | the radio calibration, rewritten in C, `fm1_rf_cal.h` | Apache-2.0 | keep the notice |
| M-VAVE FM-1 V15 firmware (github.com/m-vave/fm1_open) | radio start-up values, `ble_rf_tables_v15.h` | Apache-2.0 | keep the notice |

**OPEN before selling or a wide release:** the FM-1's radio certification (CE, FCC) was made with M-VAVE's firmware,
and calling a product "Bluetooth" needs a Bluetooth SIG qualification.

## F. Effects and mixer (proposal, 2026-12-21)

Sources the effects and mixer proposal may use.

### F1. Code (effects and mixer)

| Source | Licence (as found) | Our use | What to clear |
| --- | --- | --- | --- |
| Airwindows (Console, compressors, tape) — github.com/airwindows/airwindows | MIT (Chris Johnson) | Console colour, algorithm ideas | Keep MIT notice. |
| torchcomp — github.com/DiffAPF/torchcomp | MIT (Chin-Yun Yu) | Gray-box compressor structure | Keep MIT notice. |
| 4a2a (LA-2A match) — github.com/aim-qmul/4a2a | MPL-2.0 | Fitted LA-2A parameters / code | MPL files we copy stay MPL; GPL-compatible. |
| CHOW Tape — github.com/jatinchowdhury18/AnalogTapeModel | GPL-3.0 | Tape saturation / hysteresis | GPL-compatible. |
| BYOD — github.com/Chowdhury-DSP/BYOD | GPL-3.0 | Tube Screamer, Big Muff, spring reverb references | GPL-compatible. |
| chowdsp_wdf — github.com/Chowdhury-DSP/chowdsp_wdf | BSD-3-Clause | Wave-digital circuit models (Pultec, 1176 stage, RAT) | Keep BSD notice. |
| chowdsp_utils (BBD and other DSP modules) | Per module: some BSD-3, some GPL-3 | BBD delay reference | Check the licence of the specific module we take. |
| Mutable Instruments eurorack (Clouds/Rings reverb) — github.com/pichenettes/eurorack | MIT (Emilie Gillet), per file header | Embedded plate reverb structure | Keep MIT notice. |
| dattorro-verb — github.com/el-visio/dattorro-verb | MIT (Pauli Pölkki) | Plate reverb reference | Keep MIT notice. |
| D-lay — github.com/thezhe/D-lay | MIT (Zhe Deng) | BBD delay reference | Keep MIT notice. |
| DaisySP (already in `third_party/`) | MIT (Electrosmith) | Utility DSP | Keep MIT notice. |
| MVerb — github.com/FigBug/mverb | GPL-3.0 | Reference only (plate/hall ideas) | GPL-compatible. |
| BBD BLEP Octave code (Gabrielli, D'Angelo, Squartini; dangelo.audio/dafx2025-bbd.html) | **No licence stated** | Reference only unless cleared | Ask the authors for permission, or treat as reference only. |
| Digital Morphophone Environment — github.com/danielscorranese/DigitalMorphophoneEnvironment | **No licence stated** | Structure reference only (Max patch) | Same. |
| Solid State Bus-Comp code and models (Google Drive, DAFx25) | **No licence stated** | Not planned (we only need the recordings) | Same, if we ever want it. |
| jpcima BBD gist — gist.github.com/jpcima/7b02edb894ecfbd4009d284793c3d5ed | **Not checked** (gist) | Reference only | Check before copying anything. |

### F2. Measurement data (for tuning effects)

| Data | Licence (as found) | Our use | What to clear |
| --- | --- | --- | --- |
| Solid State Bus-Comp dataset (SSL 500 G-Bus, DAFx25) — yichenggu.com/SolidStateBusComp | Paper CC BY 4.0; **dataset licence not stated** | Fit the bus compressor | Check dataset terms (it is built from Cambridge-MT multitracks, which have their own terms). |
| SSL G384 control-voltage dataset (DAFx26) — doi.org/10.60593/ur.d.31892026 | Paper CC BY 4.0; **dataset licence not stated** | Fit the bus compressor's gain curve | Check the Figshare page. |
| SignalTrain LA-2A dataset (Hawley et al.) | **Not checked** (believed CC BY 4.0) | Fit the opto compressor | Verify. |
| Published EMT 140 / spring tank / Echorec measurements and impulse responses | Varies | Tuning targets | Check each set if we use recordings rather than published numbers. |

Using data only to tune our own model (no audio copied into the firmware) is usually the lightest case,
but the terms decide.

### F3. Papers and schematics (ideas only, no code)

Algorithms described in papers and circuits in schematics are used as ideas; no text or code is copied.
Listed so you know what we rely on, and in case any patent applies (none known to me).

- Dattorro, "Effect Design Part 1: Reverberator and Other Filters", JAES 1997.
- Välimäki, Parker, Abel, "Parametric Spring Reverberation Effect", JAES 2010; Parker, EURASIP 2011; Bilbao & Parker, DAFx10.
- Holters & Parker, "A Combined Model for a Bucket Brigade Device and its Input and Output Filters", DAFx18; Raffel & Smith, DAFx10; Gabrielli, D'Angelo, Squartini, DAFx25.
- Giannoulis, Massberg, Reiss, "Digital Dynamic Range Compressor Design", JAES 2012.
- Eichas et al., optocoupler compressor model (SPIE 2015/2016).
- Yu & Fazekas, LA-2A sound matching (arXiv 2509.10706).
- Thompson & Heilemann, DAFx26; Gu et al., DAFx25 (both CC BY 4.0).
- UAD webzine 2009 article on the SSL 4000 models (description only).
- Effectrode's Binson Echorec schematic article; Binson T7E schematic scans; Roland RE-201, EHX Memory Man, MXR Phase 90, ProCo RAT, Pultec EQP-1A, UA 1176, Teletronix LA-2A, Fairchild 660/670, dbx 160 schematics and service manuals.

### F4. Gear names and trademarks (effects and mixer)

The firmware's screens use generic names (e.g. "VCA BUS", "DRUM ECHO", "PLATE"). The names below appear in
our documents to describe what we model. If you publish ReBorn-1, check how you may mention them (a
"modelled on" line in docs is common practice, but that is your call), and don't put them on the device
screens or in the product name.

Solid State Logic, SSL, SuperAnalogue, BiG SiX, G-Series · Binson, Echorec · Roland, Space Echo, RE-201,
Juno-60, TR-808, TR-909, TB-303 · BOSS, DM-2, BF-2 · EMT, EMT 140 · Universal Audio, 1176, Teletronix,
LA-2A · Fairchild · dbx · Pulse Techniques, Pultec · SPL, Transient Designer · AMS, RMX16 · E-mu, SP-1200 ·
Electro-Harmonix, Memory Man, Big Muff, Electric Mistress · MXR, Phase 90 · ProCo, RAT · Ibanez, Tube
Screamer · Mu-Tron · Lexicon · Accutronics · Fender · Studer, Ampex · Echoplex (ReBirth is covered in section D).

Fattener-style effects (modelled on behaviour only; these are commercial plugins, no code exists to copy):
Dada Life, Sausage Fattener · Camel Audio, Camel Crusher (Camel Audio is now owned by Apple) · Xfer Records, OTT ·
Ableton · Soundtoys, Devil-Loc, Decapitator · Shure, Level-Loc · EMI, TG · Neve · Thermionic Culture, Culture Vulture ·
iZotope, Trash · Nicky Romero, Kickstart · Xfer LFOTool · Native Instruments, Supercharger GT · FabFilter, Saturn ·
Waves, OneKnob · KClip (Kazrog), StandardCLIP. If you check renders of these plugins against ours, use your own licensed
copies; their licence terms may restrict that use.

## G. Matching the BiG SiX sound (2026-12-21)

Nothing from these ships except numbers
fitted from measurements.

| Source | Licence / terms as found | Our use | What to clear |
| --- | --- | --- | --- |
| Gyraf GSSL schematic (gyraf.dk) | **Free for educational use; commercial use not allowed** (including building units for others for money) | Circuit simulation, to learn the ballistics | If ReBorn-1 is ever sold, check whether fitted numbers from this simulation are OK, or use the DIYRE schematic instead |
| DIYRE G Bus schematic (diyrecordingequipment.com) | **No licence stated** | Circuit simulation | Check their terms |
| SSL 500 G-Bus dataset (Hugging Face Amphion/SolidStateBusComp) | **CC BY-NC 4.0, gated**: access must be requested; also bound by the Cambridge Multitrack Library's terms | Fit the bus compressor | Non-commercial: fine for fitting numbers privately; if ReBorn-1 is ever sold, check whether fitted parameters count as use |
| SSL G384 CV dataset (Figshare, DAFx26) | **Not stated** | Fit the gain curve | Check the Figshare page |
| Airwindows Channel (SSL mode) | MIT | Reference | Keep MIT notice if code is used |
| pedalboard (Spotify) | GPL-3.0 | Measurement tool on a Mac, not shipped | None |
| ngspice | BSD-3 / public domain parts | Circuit simulator, not shipped | None |
| Plugin trials measured as black boxes: SSL Native Bus Compressor 2 and Channel Strip 2, Cytomic The Glue, Studio9 G Bus, UAD SSL 4000 E/G, Brainworx bx_console SSL 4000 E/G, Waves SSL | Each one's EULA | Measuring input/output only, never decompiling | Check whether each trial's EULA allows measurement for building a competing product (some forbid it) |
| EQ curves digitised from SSL's SiX and BiG SiX user guides (`open/tests/fixtures/bigsix_eq/`, fitted band values in `mixer.c`) | SSL's copyright on the guides; the digitised numbers are measurements | Test targets in the repo; fitted numbers in the firmware | Check that shipping fitted numbers and keeping the digitised CSVs in a public repo is OK |
| Names: Solid State Logic, SSL, BiG SiX, SiX, SuperAnalogue, G-Series, E-Series, Cytomic, The Glue, Slate Digital, Universal Audio, UAD, Waves, Brainworx, Plugin Alliance, Overloud, Studio9, Gyraf, DIYRE | Their owners | Descriptive mentions in docs only | As section F4 |
| Measurements actually taken (2026-12-21): Studio9 G-Bus Compressor 2.0.0 (free download) and Cytomic The Glue 1.9.3 (demo), rendered offline with pedalboard; CSVs in `open/tests/fixtures/buscomp/`; the bus compressor's knee and timing constants in `mixer.c` are fitted to the G-Bus data by `open/tools/fit_buscomp.py` | Studio9's and Cytomic's EULAs (not reviewed by Claude) | Black-box input/output measurement only; the CSVs are kept in the repo as test targets | Check both EULAs allow measuring for a competing product, and that keeping the CSVs in the repo is OK |
| Inter Display Black Italic font (rsms/inter) | SIL OFL 1.1 | Logo lettering in the boot splash (rendered into the splash sprite/outline) | None beyond keeping the OFL notice if the font or its outlines ship |

## H. The beta package for testers (BETA 1, 2026-12-22)

Handing the package to testers is distribution, also when it is private and free. What is in it and what that asks:

| In the package | Terms | Status |
|---|---|---|
| The firmware (`more/reborn-1-beta-1.fwsc`, and inside the installer page) and its source (`more/...-source.zip`) | GPL-3.0-only | met: the source it was built from is in the package, with the licence |
| **ReBirth RB-338's 45 drum samples**, in the firmware and in the source zip | Propellerhead Software (Reason Studios); **no licence stated** | **OPEN: no permission. The biggest risk of sending it out** |
| **The 303, 808 and 909 engines after openrb-338** | GPL-3.0 label, but translated from a disassembly of ReBirth 2.01 | **OPEN: see section C** |
| **The break generator** (schwung-breakbeat, mestela) | the author's permission, given for X0X | **CLOSED**: removed in BETA 7. Only builds up to BETA 6 contain it |
| Open303 parts | MIT | met: notice in `more/licences` |
| JieLi's `uboot.boot`, `cfg_tool.bin`, `eq_cfg_hw.bin`, inside the .fwsc | Apache-2.0 | met: licence text in `more/licences` |
| Parts after fm1-base | MPL-2.0 | met: licence text and source in the package |
| Barlow and Terminus | SIL OFL 1.1 | met: licence files in `more/licences` |
| M-VAVE's stock firmware | M-VAVE's | **not in the package**: the installer links to M-VAVE's own download |
| The names ReBorn-1, TR-808, TR-909, TB-303, and ReBirth in the manual's credits | their owners | see section D |

## I. The website (`site/`, 2026-12-22, not public yet)

Publishing it is distribution to everyone: the page runs the firmware itself, compiled to WebAssembly.

| In the site | Terms | Status |
|---|---|---|
| The ReBorn-1 firmware as `fm1.wasm`, with X0X and Felucca parts | GPL-3.0-only | The public page needs a link to the matching source; the repo is private today |
| Everything marked OPEN in section H (ReBirth's drum samples, the engines after openrb-338) | as in section H | **OPEN: the same material is inside `fm1.wasm`** |
| Barlow Semi Condensed (web font) | SIL OFL 1.1 | Ship the OFL text with the site |
| ReBorn Black (web font, made from our own `reborn-tall-xb.bdf`) | own work | None |
| The drawing of the FM-1 and the names M-VAVE and FM-1 | M-VAVE's design and names | Drawn by us; the footer says the project is independent |
| Emscripten runtime code in `fm1.wasm`'s loader | MIT / NCSA | Keep the notice |
| The install page's update code (`fm1ota.js`, `fm1pkg.js`), Felucca's by way of X0X | GPL-3.0-only | Credited in the page's footer |
| `@netlify/blobs` (stores the sign-ups) | MIT | None |
| `nodemailer` 10.6.7 (sends the website's emails) | MIT-0 | None |

## Pixel interfaces (open/ui/pixel-faces, drawings only, 2026-12-27)

| Item | Terms | Status |
|---|---|---|
| SECOND SUMMER's smiley | our own drawing; smiley marks are registered in many countries (The Smiley Company and others) | **OPEN: check before publishing** |
| SIXTEEN TEETH, a homage to Aphex Twin's artwork | our own drawing; no logo, photo, likeness or name on the screen | Do not market it with the artist's name |

## The system clock after V16's boot loader (open/firmware/hal/fm1_clock.h, 2026-12-29)

| Item | Terms | Status |
|---|---|---|
| felucca-bsp's `chip/fm1_clock.h` (Charles Vestal) | MPL-2.0 | Notice kept in the file |
| m-bootloader's order of steps and register values (jvitkauskas) | MIT | Credited in the file |


## What others measured of the chip's instructions (open/firmware/hal/pi32_dsp.h, 2026-12-30)

| Item | Terms | Status |
|---|---|---|
| pi32v2-isa (jvitkauskas): the instructions' forms and their times, measured on an FM-1; facts only, no code copied | MIT-0 and CC0-1.0 | None known |
| fm1-emu (Joakim Eriksson), fm1-dock: read only, nothing copied | MIT; GPL-3.0 | None: not in the firmware |
