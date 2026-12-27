# WALNUT & WIRE

The firmware's interface since BETA 8, by GLYPHWOLF (`ui/glyphwolf/rb.md` is the proposal). It replaced the look that came with
X0X and the five others of BETA 6. For its use, see MANUAL.md.

- **`app/ui.c` decides, `app/walnut.c` draws.** `GROUP[]` is a button's pages, `build_pages()` the one table of what each knob
  does on each page, `key_down()` what the keys do. `walnut.c` reads the same tables, so the screen can't name a control wrongly.
- **No frame buffer.** `app/walnut_px.c` draws shapes into the strip on its way to the display; the tile engine sends only tiles
  that changed. Drawing must stay cheap to clip, and stacks are small.
- **Letters are shapes**, not a font file: `tools/walnut_font.py` samples them at five sizes. The 0 is one open ring, the 8 two.
- **The order of the parts** on the screen and under the keys is `ORDER[]`: 303A, 303B, 808, 909. Saved projects, MIDI and the
  control page keep the old numbers (909 is 0).
- **Look at a page, let go, be back**: a held button is a peek (`ui.hb`). Held 0.7 s with nothing else pressed, its card shows.
- `proj.set.iface` holds the skin (below).

The rules, from the user: it looks like nobody else's and not at all like X0X; big pictures rather than small letters and small
details; a zero that is never an 8; what you do live is one key or one knob.

Tests: `tests/scenarios/` (every page and control), `tests/stress.c` (random use; it also checks that no text is cut off and the
whole screen is redrawn), `tests/host/reach_test.c` (every setting has a knob), `tests/host/spectrum_test.c`.

# The skins

WALNUT & WIRE is one of four. LEVEL ONE, SECOND SUMMER and SIXTEEN TEETH are pixel art, designed in `ui/pixel-faces`. They change
only the look: `ui.c` decides for all of them, and `w_page()` (end of `pixel.c`) hands the screen to the chosen one.

- **Choosing**: GLO held (`ui.skins`): black keys 1-4 the skin, white keys the colour, black key 5 LEVEL ONE dark on light. Also
  SETUP's SKIN (its last line) and COLOUR (WALNUT & WIRE calls it DIGITS). `skin_now()`, `hue_now()`, `skin_set()`, `skin_hue()`.
- **Saved** in `proj.set.iface`: bit 7 marks it as valid (older projects hold other numbers: WALNUT & WIRE), bits 0-1 the skin,
  2-5 its colour, 6 dark on light. A choice is also kept at once, with the other skins' colours, as
  a mark beside the saved settings (`project_skin_keep`, storage.c `st_mark`): eight bytes, no erase, so also while it plays.
- **`pixel.c`** draws on 120 x 120, doubled, through `walnut_px.c`'s tiles, and has the screens the three share. A skin is a
  `skin_t`: colours, fonts, and a function for each thing that looks its own (`pixel_lv.c`, `pixel_sm.c`, `pixel_gr.c`).
- **A picture under `psee()`** must name everything it depends on, as finely as it is drawn, or it stays stale on the screen.
- `pixel_data.h` is made by `node ui/pixel-faces/tofw.mjs`; don't edit it.
- **Room**: `build.py small_functions()` compiles the interface for size, and `gen_rb_samples.py` keeps drum samples in the flash's
  two free places, 0xE5000 and 0xF7000. If a link fails for want of flash, the build says what each unit takes.

Tests: `tests/host/skins_test.c` (every value of every knob fits in every skin), `tests/scenarios/skins.x0x` (the choice),
`tests/stress.c` (a skin per seed). `X0X_SKIN=0x81` (0x82, 0x83) runs any scenario in a skin.
