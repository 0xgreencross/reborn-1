# ReBirth RB-338 v2.0.1: anatomy for proposal `rb`

Marks: **[M]** measured by me on real screenshots; **[R]** read (source given); **[E]** judged by eye; **[mem]** memory; **[D]** design advice.
Main sources: two captures of the real program, and OpenRB-338's `docs/ui_spec.md`, whose coordinates come from the original program. Rectangles below are `x,y w×h` inside their section, all [R] from that file; I viewed them against the capture.

## 1. The whole window: 624 × 510 px [M]
Wood cheek 16 px | rack 592 px | wood cheek 16 px. A 50 px transport on top, then **four identical 115 px rows**: 303, 303, 808, 909. Every row reads left to right:

| Pattern 70 | Focus bar 4 | Instrument faceplate 366 | Mix 70 | Effects column 82 (not per row) |
|---|---|---|---|---|

Effects column, top to bottom: MASTER 98, PCF 111, DELAY 93, DIST 65, COMP 93. Share of window: 303s 26 %, 808 13 %, 909 13 %, slate metal (transport+pattern+mix+effects) 41 %, wood 5 %.

## 2. Sections

**Transport** (592×50, slate). SHUFFLE knob; Sync and MIDI lamps; Tempo, 3 red digits + ▲▼; bat toggle "Pattern / Song mode"; five joined metal keys 32×25: play, stop, rewind, forward, record; Bar; Loop bat toggle, Start, Length (3 digits each + ▲▼); the raised metal wordmark in the right quarter. *At a glance: one silver bar of five keys between red digit windows.*

**Pattern selector** (70×115, one per row). Maroon band with green lamp + "PATTERN"; keys 1-8 in 4×2, one glowing red-pink; "BANK:" keys A-D; SHUFFLE key; STEPS, 2 digits + ▲▼. 8 × 4 = 32 patterns, exactly our count. *At a glance: maroon band, pale square keycaps in a black well, one glowing.*

**Focus bar** (4×115). Bright red beside the selected row, dark red on the others. A complete "which part am I on" device.

**303** (366×115, white). Upper plate: WAVEFORM saw/square slide switch 16×12; six knobs 30×30 at 33 px pitch: TUNE, CUTOFF, RESO, ENV.MOD, DECAY, ACCENT; EDIT STEP digits. Lower inset plate: black PITCH MODE block, CLEAR; 13-note keyboard (8 white, 5 black), each key holding a small grey button and red LED; note lamp, rest lamp + button; DOWN, UP, ACCENT, SLIDE; BACK, STEP. *At a glance: white slab, row of silver knobs with sun-ray ticks, piano keys with buttons inside.*

**808** (366×115, olive-black). 12 columns at 22 px: AC BD SD LT MT HT RS CP CB CY OH CH. Row 1 LEVEL red knobs 13×13; row 2 white TONE/TUNE; row 3 white DECAY/SNAPPY, or black slide switches (LT/LC, MT/MC, HT/HC, RS/CL, CP/MA); cream name chips; 16 step buttons 16 px pitch, 17 high; right, a black selector dial ringed by 12 chips. *At a glance: the red-orange-yellow-white strip on near-black.*

**909** (366×115, warm off-white). Charcoal header bar with orange names: AC, BD, SD, LT, MT, HT, RS CP, CH OH, CC RC. Knobs 12×12: BD tune/level/attack/decay; SD tune/level/tone/snap; toms tune/level/decay; RS, CP level; hats shared level + two decays; cymbals level + tune. FLAM knob + button. Small outlined name tabs with LED; 16 grey keys, 21 px pitch, LED window at the top; charcoal strip with 1-16. *At a glance: pale plate, dark header with orange letters, grey keys with red windows.* LED: dim = low accent, bright = high accent, green = flam [R: Sound on Sound; ui_spec].

**Mixer strip** (70×115). Olive band: green lamp (= mute), "MIX", 3-lamp meter. PAN knob; vertical fader 15×54; DIST, PCF, COMP small keys with amber lamps; DELAY send knob.

**Master** (82×98). Olive band; fader between two 10-segment meters (Clip, -6, -12, -24, -36); COMP key.
**PCF** (82×111). Blue band; PATTERN 2 digits; BP/LP slide switch; **four faders FREQ Q AMT DEC**.
**Delay** (82×93). Blue band; STEPS digits; triplet/16th switch; PAN, F.BACK knobs.
**Distortion** (82×65). Blue band; AMOUNT, SHAPE.
**Compressor** (82×93). Blue band; nine-LED gain-reduction row (green, amber, red; -40…+40); RATIO, THRES.
**Song controls**: only the transport's toggles and Bar/Loop digits. The panel has no song grid or pattern matrix, so ours must be invented in these materials.

## 3. Palette [M]
Taken from the true-colour capture (44,609 colours). The clean native capture has only 256 colours and **falsifies the 808's orange and yellow**: use it for geometry, not colour. Both derive from JPEG art, so allow a few levels either way.

| Surface | Base | Light | Dark |
|---|---|---|---|
| Slate metal (transport, pattern, mix, effects), fine speckle | `#56656B` | bevel `#8E9DA0` | seam `#232E32` |
| Wood cheeks, vertical grain | `#7A5548` | `#967265` | `#45342A` |
| 303 plate | `#E8E8E8` | `#FFFFFF` | plate line `#212121`, shade `#B8B8B8` |
| 303 keys | white `#FFFFFF` | | black `#0F0D0E` |
| 303 key insert | `#ADAEAF` | top edge `#FFFFFF` | outline `#121413` |
| 808 plate | `#3F3E35` | column line `#5D5950` | `#33322B` |
| 909 plate | `#E5DEDA` | `#F4EEEA` | bar `#2E2F2C`-`#4E504F` |
| Cream chip (808 names) | `#FEF7D3` | | ink `#35270D` |
| 909 header letters | `#EE7A53` | | |
| Band PATTERN | `#A81D46` | text `#F0D3D8` | `#92213E` |
| Band MIX, MASTER | `#8F8C36` | text `#FFFBFF` | `#74720D` |
| Band PCF, DELAY, DIST, COMP | `#2C427C` | text `#CADBF7` | `#263B6D` |
| Transport key | `#8E9796` | top edge `#F5FFFF` | foot `#3A3C3B` |
| Keycap off | `#B0B0B0` | `#E4E4E4` | well `#1D1D1D` |
| Keycap lit | `#FFBBBF` | `#FFE9EC` | glow rim `#FF4548` |
| Focus bar | on `#FE2624` | | off `#4F1313` |
| Digits | lit `#FE4547` | | ghost `#691010`, glass `#0D0F0D` |
| Red LED | on `#FE1E38` | halo `#FFBAC4` | off `#601416` |
| Green lamp | on `#2CB928` | core `#B1FEAF` | rim `#0F3B0C` |
| Fader cap | `#252626` | centre line `#666563` | `#101211` |

808 step buttons (three horizontal bands, no gradient needed):

| Steps | Top (LED strip) | Middle (shaded) | Lower (lit) |
|---|---|---|---|
| 1-4 red | `#C22123` | `#911110` | `#E13D43` |
| 5-8 orange | `#FCA532` | `#D86910` | `#FBC252` |
| 9-12 yellow | `#FFFD3C` | `#D1CE10` | `#FEFE67` |
| 13-16 white | `#F4F2F5` | `#D5D3D6` | `#FFFFFF` |

LED in the strip: near-black dot off; on, the whole strip turns red.
909 step key: face `#BABABA`, lower edge `#F1EEEC`, socket `#5B5956`; LED window high `#FF3239`, low `#DA8065`, off about `#4A1518` [E].

## 4. Knobs [M/E]
| Knob | Construction |
|---|---|
| 303, 30 px | About 11 detached black ticks like sun rays; dark outline; grey ring; white cap. **No pointer line: a grey wedge (`#505050`-`#B0B0B0`) on the white cap** shows direction |
| 808 level, 13 px | Flat red disc `#F31716`, near-black collar `#13120E`, black notch cut from the rim. No ticks |
| 808 other, 13 px | The same in white `#FFFFFF` |
| 808 selector, 29×31 px | Black dial, red pointer, short red ticks, chips around |
| 909, 12 px | Charcoal disc `#565950`, stubby orange pointer `#DB6533`, tiny grey ticks, soft shadow lower right |
| Mixer/effects, 18×19 px | Grey cap `#636361` in a thick black ring `#111312`, black pointer, 7 pale ticks, "0" and "10" (or L, R) |

There are **no coloured value arcs anywhere**, so avoiding the X0X ring-arc signature is also more faithful.

**Light** comes from the top left: pale top and left edges, dark bottom and right, shadows falling lower right. Plates have a 1 px light line then a 1 px dark seam. Glow exists only around LEDs, lit keycaps and lamps.

## 5. Typography [E]
Small, bold, wide-set sans capitals. Instrument labels are about 5 px high and band titles about 7 px [M]. Transport and band titles look like Helvetica/Arial; 808 and 909 names are extended grotesque bold. Transport labels are mixed case ("Tempo", "Song mode"); everything else is capitals. Do not draw the wordmark (brief). Chisel the part or page name in the same place and metal instead.

Digits are slightly slanted seven-segment, 9×16 px. **Zero/eight trap:** unlit segments stay visible at 3.7:1 against lit ones, so the ghost middle bar pushes 0 towards 8. **[D]** Omit the ghost middle bar in a 0, blank leading digits fully, and hold any other ghost at `#2A0606` or darker.

## 6. What says "that's ReBirth" from two metres, ranked
I reduced the panel to 78×64 px and noted what survived [M for the test, E for the order]:

1. **The stack**: white, white, black-olive, pale-cream slabs framed in slate.
2. **The red-orange-yellow-white strip** on near-black.
3. **White 303 slab with black piano keys** and silver knobs above.
4. **Wood cheeks** on both sides.
5. **Coloured title bands**: maroon left, olive middle, blue right, each with a green lamp.
6. **Red digit windows** in slate.
7. Glowing red-pink pattern keycap in a pale grid.
8. Cream chips and red knobs on the 808; orange on charcoal on the 909.
9. The selector dial ringed by chips.
Labels, tick numbers, screws and speckle do not survive.

## 7. Recommendation for 240 × 240 [D]
**Do not shrink the window.** At 240 px wide it is 38 %: 303 knobs become 11 px and labels 2 px. The phone version did this; MusicRadar called it "literally the Mac/PC version shrunk to fit a smaller screen" and "fiddly" [R]. Treat the screen as a **camera close on the rack**: always wood at the edges, slate above, one faceplate filling the view, parts at 1.7-3× native size.

Constant frame: wood 8 px each side (224 usable); focus bar 4 px; slate header 36 px.

| Piece | Native | On our screen |
|---|---|---|
| Header: title band (maroon / olive / blue by page) with lamp | 14 high | 88×28, name with 20 px caps |
| Header: tempo or pattern digits | 9×16 | 16×28 each, 3 digits = 54×34 with glass |
| 303 knobs, four on screen = KNOB 1-4 | 30 | 56×56 cell, 38 px cap, 11 ticks, wedge |
| 303 keyboard | 168×52 | 224×84; white keys 28 wide, black 18×50, LED 8, insert 12×26 |
| 808 step strip | 16 pitch × 17 | **14 pitch × 48**, full width; LED strip 12 high |
| 808 knobs of the chosen drum | 13 | 44 px red (level) and white |
| 808 / 909 drum name | 12 high | one 64×30 chip, 20 px caps |
| 909 step keys | 21 pitch × 16 | 14 pitch × 40, LED window 8×6 |
| 909 knobs | 12 | 44 px charcoal, 6 px orange pointer |
| Pattern keycaps | 17×20 | 52×44, 4×2, 24 px numerals; banks A-D 52×32 |
| Mixer: four faders | 15×54 | 56 px per channel, cap 40×20, travel 110 |
| PCF-style four faders | 15×54 | the same sprite, for filter and EQ |
| GR lamps | 7 px | nine at 22 px, across the plate |

Suggested screens:
- **HOME:** four slabs, each 224×50 under the 36 px header, in ReBirth's order (303A, 303B, 808, 909). Each keeps one emblem: piano keys, coloured strip, grey keys, plus the pattern number on a glowing keycap and a green mute lamp. This is recognition cue 1 at full size.
- **Part screen:** header 36, knob plate about 84, then steps or keys about 112.
- **Patterns:** the 4×2 keycaps + A-D bank row. A 2-by-16 split may fit the 16 white keys better; check that mapping.
- **Mix:** olive band, four faders. **Effects:** blue band, one effect per screen.
- **Spectrum, song grid, scenes:** no original exists. Use the red-digit glass as the window material inside a slate plate.

Drop: tick numbers, SHUFFLE/STEPS captions, PITCH MODE, BACK/STEP, sync lamps, and the 11-drum knob matrix (show the chosen drum only).

**Conflicts to settle.** (a) The brief bans a row of four small ring-arc knobs: these are over twice the size, sit on a plate and have no arc. (b) Four 20 px knob names will not fit in 56 px cells. Use pictograms or no names at rest, and one big name + value for the knob being turned. (c) The team's old look also used faceplates; distance comes from scale, wood, slate and title bands. (d) White on the olive band is only about 3.4:1: darken the olive to about `#6F6C22` (5.4:1) or keep that text large.

**Cost.** Everything here is flat fills, 1 px bevels and 2-3 band shading. Speckle can be a position-based hash at ±4 levels, so partial redraws match. Wood is vertical 1 px stripes from about 6 browns. While playing, only LED strips, digits and meters change.

## 8. Files and sources
In `research/rebirth_ref/`, **reference only, never ship**:
- `rb338_v201_panel_native.png` 624×510: real program, whole panel, 256 colours (geometry)
- `rb338_v201_window_other_song.png` 1054×612: real program, true colour, bottom of the 909 cut off (colour)
- `rb338_v201_transport_song_mode.png` 592×50: real program, digits lit
- `openrb_control_rects_overlay_2x.png`: every control's rectangle drawn on the panel
- `openrb_redraw_2x.png`: OpenRB-338's own redraw, **not the original** (its 303 pointers and mod window differ). Shows how the materials enlarge

All five come from github.com/pingw33n/OpenRB-338 (GPL-3.0; the original's artwork is Propellerhead's). Copy neither bitmaps nor SVG paths.
Read: [Sound on Sound v2 review](https://www.soundonsound.com/reviews/steinbergpropellerhead-rebirth-rb338-v2), [MusicRadar iPhone review](https://www.musicradar.com/reviews/tech/propellerhead-software-rebirth-260054), [Vintage Synth](https://vintagesynth.com/propellerhead-software/rebirth-rb-338). Their pictures, Wikipedia and archive.org were not viewed (direct access is blocked). iPad version and mods not studied visually.
Date note: the v2 review is from November 1998; 1997 is the first version's year [mem].
