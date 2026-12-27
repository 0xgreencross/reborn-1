# Small-screen synth UI: what to steal, avoid and invent

Tags: **[S]** sourced, link given (pages read through a summarising fetcher, so re-check a quote before publishing it). **[K]** general product knowledge, not checked today. **[J]** my judgement.

## 1. Screen size and legibility

- The FM-1 sheet lists a **1.54" TFT**, body 161.5 x 96.5 x 28.6 mm. [S](https://m.media-amazon.com/images/I/A1WOydif9HL.pdf) A standard 1.54" 240x240 ST7789 is **27.72 mm square, 0.1155 mm per pixel**. [S](https://www.waveshare.com/1.54inch-lcd-module.htm) That the FM-1 uses this exact glass is inferred; measure one to confirm.
- Handbook figures: **24 arcmin** cap height when speed and accuracy matter, 12 for less critical text, 6 the lower limit. [S](https://deepblue.lib.umich.edu/bitstream/handle/2027.42/790/78865.0001.001.pdf)

My arithmetic from those numbers:

| Cap px | mm | arcmin at 40 cm | 45 cm | 50 cm | Use |
|---|---|---|---|---|---|
| 10 | 1.16 | 9.9 | 8.8 | 7.9 | below "less critical"; avoid |
| 14 | 1.62 | 13.9 | 12.4 | 11.1 | static labels, studio pages |
| 20 | 2.31 | 19.9 | 17.6 | 15.9 | live floor; good at 40 cm, marginal at 50 |
| 28 | 3.23 | 27.8 | 24.7 | 22.2 | **target for live values** |
| 40+ | 4.62 | 39.7 | 35.3 | 31.8 | the one number being turned |

**The brief's 10 px minimum is legal but poor. Use 14 as the real floor, 28 for anything read while playing.**

Glance research (words on a screen at about 69 cm):
- Black on white needed 85 ms, white on black 119 ms. Shrinking light-on-dark caps from 20 to 15 arcmin cost 26% more time in open humanist type, 62% in square grotesque. [S](https://pmc.ncbi.nlm.nih.gov/articles/PMC5213401)
  → `m1` starts with an advantage. `m2` must repay it with bigger, open shapes. Avoid squarish faces at small sizes: that is also how 0 becomes 8.
- Lowercase took 26% longer than caps, condensed 11% longer than regular. [S](https://www.nngroup.com/articles/glanceable-fonts/) → short words, caps, normal or wide width.
- Comparing values on a watch-size screen, older adults needed 312 ms with donuts, 485 ms with bars, 2211 ms with radial bars. [S](https://ar5iv.labs.arxiv.org/html/2403.12343) → never nest concentric arcs as meters.

## 2. Principles to transfer

1. **Hold = mode, let go = home.** A held pedal gave far fewer mode errors than a keyboard toggle; a *latching* pedal lost the benefit. Holding helped more than on-screen feedback did. [S](https://billbuxton.com/ModeErrors.html) FM-1: mutes, scenes, effects and pattern-pick all live under a held button; latch is an explicit second act with its own look.
2. **Teach at the moment of the hold.** Deluge is attacked for "unmarked Konami-Code combinations" found only in the manual. [S](https://people.cs.gmu.edu/~sean/projects/synth/deluge.html) While a button is held, the screen becomes a picture of the keybed: 16 below, 11 above in their true uneven gaps, with pictograms on the live keys. Show it at once, with no delay.
3. **Screen order = knob order.** Polyend Mess puts four values on screen in a different arrangement from the encoders; the reviewer found it confusing. [S](https://www.musicradar.com/guitars/guitar-pedals/polyend-mess-review) KNOB 1-4 are one horizontal row, so four values go left to right, never 2x2 or stacked.
4. **Step held + knob turned = lock on that step.** Praised as intuitive on Ableton Move. [S](https://www.soundonsound.com/node/4932613) FM-1: hold a white key and that step fills the screen; the knobs now bend it.
5. **Reveal the value when it moves, then leave.** OP-1 field pops up a graphic for values that are not obvious. [S](https://www.soundonsound.com/reviews/teenage-engineering-op-1-field) FM-1 encoders cannot sense touch, so the first click must show the current value, big, before much changes. [J]
6. **Pictures must be the state, not decoration.** The OP-1 "Digital" engine is criticised because different pictures can mean the same setting, hiding the synth's state. [S](https://op-101.blogspot.com/2011/09/digital-critique.html) Test: can someone read the value from a still frame? If not, redraw.
7. **No hidden thresholds.** Same critique: turning with no response feels like "fighting the user". For stepped values, show the position moving between stops. [J]
8. **A map beats a menu.** M8's small location map did its job in days, then the reviewer stopped needing it. [S](https://www.soundonsound.com/node/4932356) FM-1: give each screen a fixed place in one space, move between them in that direction, and show the map only while travelling. [J]
9. **One gesture everywhere.** Deluge needs "completely different procedures to do nearly the same thing" across modes. [S](https://people.cs.gmu.edu/~sean/projects/synth/deluge.html) FM-1: black key = drum or part, white key = place in time, on *every* screen. OCT- / OCT+ always page. [J]
10. **Key lights carry the pattern; the screen carries the meaning.** Move and Circuit put steps on lit keys. [K] The FM-1's 16 whites are already a step row about 15 cm wide, against 28 mm of glass. Don't spend the best pixels redrawing a small grid of what the fingers can already see. [J]
11. **Symbols work when few and learnt.** Move can be used in the dark "once you've learned the symbology". [S](https://www.soundonsound.com/node/4932613) EP-133 has 66 fixed icons and a lookup table. [S](https://teenage.engineering/guides/ep-133/screen) FM-1: about 12 pictograms, each 40 px or more, paired with a word when held.
12. **Performance effects are physical and momentary.** EP-133: hold FX, press a pad. [S](https://www.engadget.com/teenage-engineerings-ko-ii-sampler-review-150038528.html) FM-1: 27 keys but 32 effects, so two banks (OCT flips) or 27 plus combos. Draw the effect acting on the sound, not its name in a list. [J]
13. **Don't rely on colour alone.** A user with no colour vision calls Elektron's red active-step lights unusable. [S](https://elektronauts.com/t/request-acsessibility-on-devices/181245) Pair hue with shape or position; the monochrome proposals prove it. The FM-1's key lights have one colour anyway.

## 3. Looks already taken

From product knowledge **[K]** unless linked. Avoid the *combination*, not each ingredient.

- **OP-1:** thin vector lines on black in blue/green/white/orange matched to four encoders; whimsical props (tape reels, cow, boxer). The default "quirky synth screen", so the biggest trap for `xx` and `m2`.
- **OP-Z / Pocket Operators / EP-133:** no screen, or fixed LCD segments with cartoon icons; EP-133 mixes glowing icon segments with big digits on calculator grey.
- **Elektron:** one-colour OLED, 2x4 tiny knob icons, small pixel caps, inverted header strip. The most copied look, and ancestor of X0X's four ring knobs.
- **M8 / trackers / Polyend Tracker:** hex or note text columns on black with coloured cursor row.
- **Polyend Play, Circuit, Deluge:** rainbow pad mosaics; small coloured tiles read as "Play".
- **Same hardware:** Groove OS, Felucca, SLOOP, Lunar Modulator, Baud Girl and X0X all exist for the FM-1. [S](https://www.synthtopia.com/content/2026/10/04/alt-firmware-options-for-the-m-wave-fm-1-pocket-synthesizer/) I did not study their screens. Compare before the final choice.
- **Also tired [J]:** neon synthwave grid, brushed-metal knobs (only `rb`), green phosphor oscilloscope, Game Boy olive, amber VFD digits.

## 4. What users hate

- Menu digging on tiny displays: "I personally find the teeny LCD menu the worst of all paradigms." [S](https://www.elektronauts.com/t/digging-menu-on-a-small-screen-is-a-workflow-like-using-computers/213150?page=2)
- Small fonts: a partially sighted player finds small displays tiring and criticises the Rev2's type. [S](https://www.elektronauts.com/t/screens-yes-or-no/173516)
- Misleading labels: SP-404 MKII, "not always immediately clear which button or knob does what". [S](https://musictech.com/reviews/hardware-instruments/roland-sp-404mkii-review/) **Our largest risk: every printed FM-1 label is wrong.**
- Accidental mode changes: on Polyend Play the slightest touch of another encoder can switch modes. [S](https://www.soundonsound.com/reviews/polyend-play?amp) So turning a knob must never change screen; it may only overlay. [J]
- Hands hiding the screen: Move's encoder hand blocks it. [S](https://www.soundonsound.com/node/4932613) Our knobs 1-4 sit right of the glass, but left-hand encoders sit left: keep the turning value in the upper half. [J]

## 5. Open territory

I know of no shipped groovebox doing these as its *main* interface. That is my knowledge, not a search. **[J]**

1. **The drum is the screen.** One huge silhouette per sound whose geometry is its parameters: tune = size, decay = tail length, snappy = roughness. Four knobs sculpt one shape. A still frame gives every value.
2. **Time as a road or coil.** The bar is one thick continuous ribbon; hits are bulges, ratchets are pleats, swing visibly bends the spacing, micro-timing slides a bulge. Only the area near the playhead redraws.
3. **Four parts as four bodies in one scene.** Size = level, position = pan, distance = reverb. Mute = it lies down or empties to an outline. The mixer and the live view become one picture.
4. **The line as a landscape.** A 303 pattern is a mountain profile: height = pitch, slide = slope, accent = peak, rest = gap. Cutoff is the waterline drowning it.
5. **Poster typography.** The value *is* the picture: "125" fills 240 px, cropped by the edge; the digit fills with the thing it measures. Strong for `m1`.
6. **The keybed mirror as visual identity.** The FM-1's own gap rhythm (3-2-3-2-1 lozenges) becomes the logo, map, help and mute view. No other product can wear it.
7. **Effects done to the picture.** REPEAT tiles the live shape, REVERSE mirrors it, TAPE STOP makes it sag, KILL LOW cuts off its feet. It teaches without names. Use brief geometric changes, not glitch transitions.
8. **Patch-cable FX.** Thick cables from part to effect; thickness = send amount. Reason-inspired, so new on hardware rather than new altogether.

Cheap to draw: 1, 4, 5, 6. Watch the 15% redraw budget on 3 and 7.

**My pairing:** `m1` = 5 + 1; `m2` = 4 or 2; `xx` = 3 + 7, with 6 as the hold-help. `rb` takes principles 2, 3 and 5 but keeps its own look.

**Check on every mock-up:** view it at 28 mm wide, 45 cm away, for half a second. Can you say which part is selected, what is playing, and which value moved?
