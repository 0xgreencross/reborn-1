# Graphics outside the synth world: rules and eight languages

**[S]** = sourced (link). **[J]** = our judgement. **[T]** = tested here on rendered glyphs. Px are screen px of 240x240.

**How big is a pixel?** Panel size is not confirmed here. If it is 1.3-1.54" (common for 240x240) a pixel is about 0.10-0.115 mm. Car-display guidance asks 20 arcmin for critical changing text, 30 for titles, 16 for static [S: [FHWA](https://www.fhwa.dot.gov/publications/research/safety/98057/ch03.cfm)]. At 50 cm that works out to **25-30 px, 38-45 px and 20-24 px**. So the brief's 20 px is a floor, and 10 px is for things read by leaning in. Live values: 28 px or more.

## 1. One-bit rules (m1)
- Playdate asks for 12-14 px caps for dialogue, 10 for HUD, strokes at least 2 px, sprites from about 32x32 [S: [Playdate](https://help.play.date/developer/designing-for-playdate/)]. Go bigger here: strokes 4 px or more on live things, never under 2; smallest gap 3 px; live pictograms 48-96 px, a row of 11 drums about 20 px each. [J]
- One black mass per screen, about 25-40 % ink; leave a quiet margin of 8 px. Squint test: the silhouette must survive. [J]
- Lucas Pope uses 1 bit as a style of its own, not fake greyscale, and calls edges key to Obra Dinn's legibility [S: [Working in One Bit](https://dukope.itch.io/mars-after-midnight/devlog/285964/working-in-one-bit)]. So: silhouette first, pattern second.
- Only four fills: paper, ink, 50 % and 25 %, with cells of 2 px dots or 3 px stripes. A fill has ONE meaning (e.g. 50 % = muted). Keep pattern at least 3 px from any text and never inside it. [J]
- Checkerboard moving 1 px at a time flashes; move patterned things in multiples of 2 px [S: Playdate, above; [forum tests](https://devforum.play.date/t/an-exploration-of-dithering-and-flashing/10272)]. Better: lock the pattern to the SCREEN and move only the shape's mask, so only edge pixels change. [J]
- Selection = invert the whole shape. [J]

## 2. Light on dark, one ink (m2)
- At a glance in a dim room, black on white needed about 39 % less viewing time than white on black. Going from 4 to 3 mm caps cost 26 % with an open humanist face, 62 % with a squared grotesque [S: [Dobres et al.](https://pmc.ncbi.nlm.nih.gov/articles/PMC5213401)]. So m2 text runs about 15-20 % larger than m1's, and squared sci-fi type is out. [J]
- Light strokes spread. Stroke:height 1:8-1:10 light on dark, 1:6-1:8 dark on light; letter gap 0.1-0.25 of height [S: FHWA, above]. At 28 px: 3 px in m2, 4 px in m1, gap 3-6 px.
- Line ladder [J]: 4 px full = live now; 3 px at 60 % = set but idle; 2 px at 30 % = structure. No 1 px lines except inside the spectrum.
- Glow = 1 px flank at 35 % each side, no blur.
- Phosphor decay = redraw the last 3 positions at 60/30/12 %, then erase. Limit it to one object.
- Anti-alias diagonals and curves with 2-bit coverage.
- Where lines cross, break the lower one by 3 px.

## 3. Numerals, with the zero solved
In a 20-typeface study, height mattered most to how legible a 0 is [S: [Embry-Riddle](https://portfolio.erau.edu/en/publications/examining-the-onscreen-legibility-of-the-number-0-and-1/)]; B/8 and S/5 are known confusions, and open forms help at small size [S: [Vermaer](https://medium.com/@pvermaer/down-the-font-legibility-rabbit-hole-481f207a6013)]. DIN 1450 is paywalled; **not read**.

**Why ours fails:** same outer box for 0 and 8, and the only difference is a thin bar in the middle. Fix it by changing the OUTLINE of the 8, not by decorating the 0.

Recipe on a 20x28 cell, stroke 5 (bolder than section 2 on purpose; use 4 in m2) [T; S, 1, I, 7 are J]:
- **0**: rounded box 20x28, outer radius 8, straight sides, ONE hole 10x18 (radius 4). Nothing inside. Hole at least 50 % of width, 60 % of height.
- **8**: two bowls of different size. Top 16 wide, bottom 20, a visible WAIST (notch 2-3 px each side), holes 6x6 and 8x8, 5 px of ink between them.
- **6 / 9**: straight diagonal stem over a closed bowl, no curl back; the top right stays empty. 9 is the 6 turned round.
- **3**: flat top and a diagonal into an open bowl; left side fully open.
- **5**: flat top, square top-left corner, open bowl. **S**: no straight stem and no corners.
- **B**: full straight stem, square left corners, flat left edge; 8 is round there.
- **1**: flag and no foot in numbers; **I**: two serifs; **7**: no crossbar.
- Digits all the same width; minus at least 10 px long; decimal point 5x5 px. Print P01 as "1".

Test: 0 8 6 3 B 5 9 rendered, blurred (2.5 px) and halved to 14 px, judged by eye. The 0 stays a clear ring; it differs from the new 8 by 144 px, from a boxy 8 by 100. Closest pairs left are 3/5 (85) and B/8 (110), so keep 3's diagonal and B's corners. Stroke 4 was not tested. Below 14 px do not halve: redraw by hand with 2 px stroke.

At 40 px and more, scale the outline, never the bitmap.

## 4. Eight visual languages
15 % = 8,640 px a frame; a solid 96 px disc is 7,240. Drawings and redraw estimates are [J], not measured.

**A. Pictogram theatre** (Aicher, Arntz, Kare). *m1, first choice.* Aicher built on grids [S: [Wikipedia](https://en.wikipedia.org/wiki/Otl_Aicher)]. One 8 px stroke, 0/45/90 degrees.
Kick: 72 px disc with a foot, squashes 6 px. Hat: two 48x8 bars, gap 3 closed, 14 open. Bass: a figure at pitch height; slide = its leg becomes a 45 degree ramp to the next note. Mute: figure lies down in 50 % pattern. Steps: 4x4 tiles of 44 px. Filter: a door closes from right or left. Reverb: 3 stepped shadows. Redraw: hit figure + 2 tiles, 2-5 %.

**B. Op-art field** (Riley, Vasarely). *m1, second.* *Movement in Squares* [S: [Google Arts](https://artsandculture.google.com/asset/movement-in-squares/dwGpQ5o3Dc4FrQ)] folds space by narrowing squares. Here: 16 black bars = 16 steps, thick = on.
Kick: 5 bars swell 6 to 14 px. Hat: a bar splits. Bass: a kink at pitch height; slide = kink runs diagonally. Mute: bars go even. Filter: bars narrow from one side. Reverb: the bulge repeats, smaller. Redraw: bar edges, 4-8 %. Tiring: bars over 6 px, half the screen at most.

**C. Game & Watch plate.** *m1, alternative.* Fixed poses that only switch on or off; off = 2 px outline.
Kick: hammer up/down. Hat: jaws. Bass: ball at 8 heights; slide = in-between pose lights. Mute: shutter. Steps: 16 lamps round the edge. Filter: gate in 8 positions. Reverb: 1-4 ghosts. Redraw: 1-3 %, cheapest. Overused as nostalgia: take the principle, not the look.

**D. Vector beam** (Vectrex, oscilloscope). *m2, first choice.* One glowing line crosses the bar and bends into each event.
Kick: 90 px V that rings twice. Hat: comb of five 12 px teeth. Bass: plateau at pitch height; slide = S-curve, otherwise a vertical jump. Mute: flat line at 30 %. Steps: 16 bends; empty = 8 px tick. Filter: corners round off (low-pass) or only spikes stay (high-pass). Reverb: 3 fading copies, 6 px apart. Redraw: one 15 px column + trail, 5-7 %. A plain scope trace is overused; draw events, not audio.

**E. Contour map / HUD.** *m2, second.* Four parts = four hills seen from above; HUD habit: fixed scale, moving pointer, number beside it.
Kick: ring grows one contour. Hat: ticks on the rim. Bass: marker climbs pitch rungs; slide = curved track. Mute: one dashed ring. Steps: 16 marks on the summit ring. Filter: water hides low or high contours. Reverb: wider rings. Redraw: 3-8 %. Overused: the Joy Division ridge plot.

**F. Necklace machine** (Toussaint). *xx or m2.* Onsets joined on a circle show evenness and gaps; rotations are the same necklace [S: [Toussaint](https://cgm.cs.mcgill.ca/~godfried/publications/banff.pdf)]. Four 104 px wheels, or one of 220.
Kick: filled polygon, corners punch 6 px. Hat: thin polygon. Bass: radius = pitch; slide = curved side. Mute: bare ring. Steps: 16 beads of 20 px. Filter: bite from rim or hub. Reverb: larger faint echo. Redraw: 2 beads + hand, 2-4 %; never rotate the wheel. Overused as a plain ring, and the white keys are a straight row: unroll it to write.

**G. Living listening score** (Wehinger, Xenakis). *xx, first choice.* Wehinger: colour, dots for impulses, combs for noise [S: [Artikulation](https://en.wikipedia.org/wiki/Artikulation_(Ligeti))]; UPIC: time across, pitch up [S: [UPIC](https://en.wikipedia.org/wiki/UPIC)]. One bar = one flat-colour poster shared by all four parts; the pattern makes its own cover art.
Kick: 40 px half-disc on the floor. Hat: comb near the top, longer teeth = open. Bass: 12 px ribbon at pitch height; slide = it bends into the next note; accent = thicker. Mute: hollow outline. Steps: 16 columns of 15 px, in the order of the 16 white keys. Filter: a curtain cuts from top (low-pass) or bottom (high-pass). Reverb: flat tinted tail in 3 bands. Redraw: shape under the playhead pops, last one settles, 3-7 %. Keep zones: kicks low, bass middle, metal top.

**H. Rave signage** (The Designers Republic). *Accent for xx only.* Repeated lines and arrows, dense symbols, strict grid [S: [Eye](https://eyemagazine.com/feature/article/go-faster-graphics)]. Four 120 px badges.
Kick: badge fills. Hat: chevrons double. Bass: arrow at pitch height; slide = bent arrow. Mute: 10 px bar through it. Steps: 16-chevron road. Filter: stripes thin. Reverb: 3 offset outlines. Redraw: 4-10 %. **Most overused** (Y2K revival), and its micro-type breaks our text rule.

**Pick:** m1 = A, m2 = D with E's pointer for values, xx = G with F as the song overview. A, D and G share no shape, ground or motion.

## 5. Pitfalls [J]
1. Decoration that is not data: if a mute does not change the picture, delete the picture.
2. Pictures only we understand: while a key is held, its picture grows and gets one word.
3. Animating everything: one hero motion per beat.
4. Moving fine pattern or flashing the whole screen on the beat.
5. Colour as the only difference in xx: shape must differ too.
6. Late pictures: draw the hit at the hit, ease only the release (80-150 ms).
7. m1's white ground in a dark club: make the paper warm and dimmable.
8. Copying a source: redraw every figure ourselves.
9. Judging on a monitor: check at real size, 50 cm, in the dark.
