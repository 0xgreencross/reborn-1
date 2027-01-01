# X0X licensing

X0X is free software under the GNU General Public License, version 3 only
(`GPL-3.0-only`, full text in `LICENSE`). It is a fork of Felucca and keeps Felucca's
licence. If you distribute X0X, or firmware derived from it, you must give your
recipients its complete corresponding source under the same licence.

## Where the code comes from

| What | Origin | Licence |
| --- | --- | --- |
| Platform: `firmware/hal/`, `firmware/loader/`, `firmware/src/{libc,lcd,gfx,usb,storage,ota}.c`, `tools/` (build, package, install, upload), `web/` (installer) | [Felucca](https://github.com/hugelton/Felucca), Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments; `usb.c` and `storage.c` changed for X0X | GPL-3.0-only |
| `firmware/src/app/{editor,panel,main_fm1}.c` | adapted from Felucca's `editor.c`, `panel.c`, `main.c` / `audio.c` | GPL-3.0-only |
| 909 and 808 (`dsp/drum909.*`, `dsp/drum808.*`, `dsp/rbdrum.*`) | ported from [OpenRB-338](https://github.com/pingw33n/OpenRB-338) (pingw33n), `crates/orb-engine/src/{drums,tr808,tr909}.rs`; its engine follows ReBirth RB-338's | GPL-3.0 |
| 909 and 808 samples (`assets/rebirth/`) | ReBirth RB-338's standard kit, Propellerhead Software, from OpenRB-338's `Standard.rbm` | **no licence stated**: see `docs/LICENSES_TO_CLEAR.md` |
| Drive stages and FX bus (`dsp/drum909_dsp.h`, `dsp/fxbus*`); for the tests only, the 909 before ReBirth's and its samples (`tests/host/ninew9/`, `tests/fixtures/909/`) | ported from [9W9](https://github.com/athousanddetails/schwung-9W9) (athousanddetails), itself after [ER-99](https://github.com/matthewcieplak/er-99) (Matthew Cieplak) | GPL-3.0 |
| 303 (`dsp/bass303*`) | ported from [schwung-303](https://github.com/charlesvestal/schwung-303): Open303 by Robin Schmidt (MIT), Devilfish extensions after jc303 (midilab), RAT drive after dm-Rat (Dave Mollen) | GPL-3.0 (Open303 parts MIT) |
| TB-3PO (`seq/tb3po*`) | ported from [schwung-tb3po](https://github.com/charlesvestal/schwung-tb3po), itself a port of the Phazerville Hemisphere Suite `TB_3PO` applet (djphazer and contributors) | GPL-3.0 |
| The second core's start-up and job hand-off (`firmware/hal/fm1_cpu1.*`) | X0X, after what [Melodee](https://github.com/keremimo/melodee) (keremimo)'s dual-core audio found, with [Jangada](https://github.com/zednaked/jangada) (zednaked)'s measurements and mailbox layout | GPL-3.0-only |
| Speed-ups of the 303's render (passes over sub-blocks, the shared coefficients) (`dsp/bass303*`), the same samples bit for bit | after [Optimist](https://github.com/w0ts/optimist) (henri / hdavid), a fork of X0X | GPL-3.0-only |
| The idea of a browser emulator for FM-1 firmware (`web/emu/`) | [Groove OS](https://www.groove-os.com/) by Peter Gombos, whose site runs its firmware in the browser; no code from it | credit only |
| The screen reader's firmware side: `firmware/src/announce.c`, `tools/gen_words.py` | [fm1-base](https://github.com/charlesvestal/fm1-base) (`device/announce.c`, `tools/gen_words.py`), Copyright (C) 2026 Charles Vestal, copied by [fm1-reader](https://github.com/charlesvestal/fm1-reader)'s `tools/sync_announce.sh` | MPL-2.0 (compatible with the GPL: MPL-2.0 section 3.3) |
| The flash parts the storage may use: `firmware/hal/fm1_flash_ok.h`, `tests/host/flash_ok_test.c` | [fm1-base](https://github.com/charlesvestal/fm1-base) (`device/fm1_flash_ok.h`, `tests/flash_ok_test.c`, fm1-base#35), Copyright (C) 2026 Laurens (@profikid) | MPL-2.0 (compatible with the GPL: MPL-2.0 section 3.3) |
| The system clock after V16's boot loader: `firmware/hal/fm1_clock.h` | [felucca-bsp](https://github.com/hugelton/felucca-bsp) (`chip/fm1_clock.h`), Copyright (C) 2026 Charles Vestal; the order of its steps and the register values after [m-bootloader](https://github.com/jvitkauskas/m-bootloader) (MIT) | MPL-2.0 (compatible with the GPL: MPL-2.0 section 3.3) |
| The update handshake's tests: `tests/ota_hs_test.c`, `tests/host/installer_hs_test.mjs` | [felucca-bsp](https://github.com/hugelton/felucca-bsp)'s `tests/ota_test.c` and [fm1-base](https://github.com/charlesvestal/fm1-base)'s `tests/installer_hs_test.mjs`, Copyright (C) 2026 Charles Vestal | MPL-2.0 (compatible with the GPL: MPL-2.0 section 3.3) |
| Everything else in `firmware/src/{app,dsp,seq}`, `host/`, `tests/` | X0X | GPL-3.0-only |

## Felucca Assets

Felucca's non-GPL assets — the icon atlas, the panel photo and the Hügelton drum pack —
are **not** part of this fork and are not used by it. Felucca's section 7 additional
permission concerns those assets only, so it is not needed here.

## Third-party material

| What | Licence | Where |
| --- | --- | --- |
| Barlow Semi Condensed (The Barlow Project Authors), the default UI face | SIL OFL 1.1 | `assets/fonts/BarlowSemiCondensed-*.ttf`, `assets/fonts/Barlow-OFL.txt` |
| Terminus (Dimitar Toshkov Zhekov), the `terminus` font set | SIL OFL 1.1 | `assets/fonts/ter-u*.bdf`, `assets/fonts/Terminus-LICENSE.txt` |
| Fukiai icon font (Hügelton Instruments), web pages only | MIT | `web/fukiai.ttf`, `web/FUKIAI-LICENSE.txt` |
| JieLi AC79 SDK: `uboot.boot`, `cfg_tool.bin`, `eq_cfg_hw.bin` are read from your SDK checkout at build time and placed in the package; no SDK files are in this tree | Apache-2.0 | <https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK> |

## Trademarks

"Felucca" and "Hügelton Instruments" are names of Hügelton Instruments. "M-VAVE" and
"FM-1" are trademarks of their respective owners. TR-808, TR-909 and TB-303 are
trademarks of Roland Corporation, used only to describe what the parts emulate. X0X is
independent firmware; it is not affiliated with, endorsed by or supported by any of them.

## Radio

ReBorn-1 turns on the hardware's 2.4 GHz radio for Bluetooth LE MIDI (GLO > BLUETOOTH turns it off; X0X never uses
it). There is no Wi-Fi. The device's radio certification was made with its maker's firmware.

| Part | From | Licence |
|---|---|---|
| `firmware/src/ble/` (Bluetooth LE stack), `tests/bt/` | [Optimist](https://github.com/w0ts/optimist), Henri David, by way of [fm1-base](https://github.com/charlesvestal/fm1-base) | GPL-3.0-only OR MPL-2.0 (fm1-base: MPL-2.0) |
| `firmware/hal/fm1_ble*.h`, `fm1_rf_regs.h` (radio driver) | felucca-bsp, by way of fm1-base | as each file's header says |
| `firmware/hal/fm1_rf_cal.h`, `ble_rf_tables_v15.h` (calibration, start-up values) | JieLi AC79 SDK and M-VAVE's FM-1 V15 firmware | Apache-2.0 |
