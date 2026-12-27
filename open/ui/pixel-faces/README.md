# Three pixel interfaces for the FM-1

The designs of the firmware's three pixel skins (`firmware/src/app/pixel*.c`, `docs/INTERFACES.md`). `node tofw.mjs > ../../firmware/src/app/pixel_data.h` makes their fonts, letters and colours. `lv` LEVEL ONE (one colour, 16 to choose from), `sm` SECOND SUMMER (acid house), `gr` SIXTEEN TEETH (as if Aphex Twin had made it).

- `sh mkpage.sh`, then serve `page/`. `node shot.js lv script.txt outdir` renders screens (language: top of `shot.js`). `node fuzz.mjs 24000 lv` hammers one interface and reports errors and texts that do not fit.
- `core/kit.js`: everything is drawn on 120 x 120 and doubled; pixel fonts; the shared screens. A skin (`proposals/<id>.js`) brings colours, knobs, keys, creatures and its own main screens.
- `core/hands.js`: the controls, taken from WALNUT & WIRE (`open/ui/glyphwolf/proposals/rb.js`), so only the look differs. New: hold GLO + white key = colour.
- `core/px.js`, `core/model.js`: GLYPHWOLF's drawing kit and pretend groovebox, unchanged.
- No third-party assets. The smiley, the grin and all letters are drawn here; the page loads the fonts Barlow and Jersey 10 (OFL) from Google Fonts. Smiley marks are registered in many countries: check before publishing SECOND SUMMER.

## Start-up splashes

`K.splash(t)` in each proposal draws its splash: 3.0 s at 125 BPM, from black to exactly the first screen. `node splash.mjs lv OUTDIR` renders the frames and a contact sheet. The GIFs are in `page/img/splash-*.gif`; `splash-rb.gif` is what the firmware (`firmware/src/app/splash.c`) plays, rendered with the simulator (`X0X_SPLASH_DIR`). The three are in the firmware too.
