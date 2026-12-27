/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* Groovebox panel and screen for the FM-1, first device version:
 * a rack overview of the four machines with running step lights.
 * PLAY starts/stops, the keys play Bass 1 live, the encoders edit tempo,
 * the Bass 1 filter and the delay, and the volume knob sets the level. */
#include "fm1.h"
#include "fm1_device.h"
#include "groove_fm1.h"
#include "dsp.h"

enum { B_OCT_DOWN, B_OCT_UP, B_FX, B_SCL, B_ENV, B_LFO, B_EDIT, B_GLO, B_HOME, B_SAVE,
       B_ARP, B_SEQ, B_PLAY, B_REC };
#define RGB(r, g, b) (uint16_t)((((r) & 0xf8) << 8) | (((g) & 0xfc) << 3) | ((b) >> 3))
#define C_BG    RGB(18, 20, 22)
#define C_HEAD  RGB(8, 9, 10)
#define C_INK   RGB(233, 236, 239)
#define C_DIM   RGB(110, 118, 126)
#define C_OFF   RGB(44, 48, 52)
#define C_ACID  RGB(255, 90, 31)
#define C_808   RGB(232, 163, 60)
#define C_909   RGB(79, 179, 232)
#define C_STEEL RGB(190, 197, 203)
#define C_NOW   RGB(255, 255, 255)

static const uint8_t white_keys[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
static const char glyph_chars[] = " -./0123456789:ABCDEFGHIJKLMNOPQRSTUVWXYZ";
static const uint8_t glyphs[][5] = {
    {0x00,0x00,0x00,0x00,0x00},{0x08,0x08,0x08,0x08,0x08},{0x00,0x60,0x60,0x00,0x00},{0x20,0x10,0x08,0x04,0x02},
    {0x3E,0x51,0x49,0x45,0x3E},{0x00,0x42,0x7F,0x40,0x00},{0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4B,0x31},
    {0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x30},{0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36},{0x06,0x49,0x49,0x29,0x1E},{0x00,0x36,0x36,0x00,0x00},
    {0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},{0x7F,0x41,0x41,0x22,0x1C},
    {0x7F,0x49,0x49,0x49,0x41},{0x7F,0x09,0x09,0x09,0x01},{0x3E,0x41,0x49,0x49,0x7A},{0x7F,0x08,0x08,0x08,0x7F},
    {0x00,0x41,0x7F,0x41,0x00},{0x20,0x40,0x41,0x3F,0x01},{0x7F,0x08,0x14,0x22,0x41},{0x7F,0x40,0x40,0x40,0x40},
    {0x7F,0x02,0x0C,0x02,0x7F},{0x7F,0x04,0x08,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},{0x7F,0x09,0x09,0x09,0x06},
    {0x3E,0x41,0x51,0x21,0x5E},{0x7F,0x09,0x19,0x29,0x46},{0x46,0x49,0x49,0x49,0x31},{0x01,0x01,0x7F,0x01,0x01},
    {0x3F,0x40,0x40,0x40,0x3F},{0x1F,0x20,0x40,0x20,0x1F},{0x3F,0x40,0x38,0x40,0x3F},{0x63,0x14,0x08,0x14,0x63},
    {0x07,0x08,0x70,0x08,0x07},{0x61,0x51,0x49,0x45,0x43}};

static uint16_t glyph_pixels[12 * 16];

/* Draws text at scale 2: each character is a 12x16 cell. Returns the end x. */
static unsigned text(unsigned x, unsigned y, const char *s, uint16_t ink, uint16_t bg)
{
    for (; *s && x + 12 <= FM1_SCREEN_WIDTH; ++s, x += 12) {
        const uint8_t *g = glyphs[0];
        for (unsigned i = 0; glyph_chars[i]; ++i) if (glyph_chars[i] == *s) { g = glyphs[i]; break; }
        for (unsigned row = 0; row < 16; ++row)
            for (unsigned col = 0; col < 12; ++col) {
                unsigned gc = col >> 1, gr = row >> 1;
                glyph_pixels[row * 12 + col] = (gc < 5 && gr < 7 && (g[gc] >> gr) & 1) ? ink : bg;
            }
        fm1_screen_blit(x, y, 12, 16, glyph_pixels, 12 * 16);
    }
    return x;
}

static void number(unsigned x, unsigned y, unsigned value, uint16_t ink, uint16_t bg)
{
    char s[4] = {' ', ' ', ' ', 0};
    for (int i = 2; i >= 0; --i) { s[i] = (char)('0' + value % 10); value /= 10; if (!value) break; }
    text(x, y, s, ink, bg);
}

static const char *const machine_names[GROOVE_MACHINES] = {"BASS 1", "BASS 2", "RHYTHM 808", "RHYTHM 909"};
static const uint16_t machine_colors[GROOVE_MACHINES] = {C_ACID, C_ACID, C_808, C_909};
static uint8_t cell_cache[GROOVE_MACHINES][16];
static unsigned bpm_shown, status_shown, previous_buttons;
static uint32_t previous_keys;
static int octave;
static unsigned row_y(unsigned m) { return 34 + m * 46; }

static unsigned cell_state(unsigned m, unsigned s)
{
    const struct groove *g = &groove_state;
    unsigned on = 0;
    if (m <= M_BASS2) {
        uint8_t f = g->bass_pat[m][s].flags;
        on = (f & STEP_GATE) ? ((f & STEP_ACCENT) ? 2 : 1) : 0;
    } else {
        for (unsigned v = 0; v < DRUM_VOICES; ++v) {
            uint8_t hit = g->drum_pat[m - M_DRUM808][v][s];
            if (hit > on) on = hit;
        }
    }
    if (g->playing && g->current_step[m] == (int8_t)s) on = 3;
    if (s >= g->seq[m].length) on = 4;
    return on;
}

static void draw_cells(int force)
{
    for (unsigned m = 0; m < GROOVE_MACHINES; ++m)
        for (unsigned s = 0; s < 16; ++s) {
            unsigned st = cell_state(m, s);
            if (!force && cell_cache[m][s] == st) continue;
            cell_cache[m][s] = (uint8_t)st;
            uint16_t c = st == 3 ? C_NOW : st == 2 ? machine_colors[m] : st == 1 ? C_STEEL : st == 4 ? C_BG : C_OFF;
            fm1_screen_fill(8 + s * 14, row_y(m) + 18, 12, 14, c);
        }
}

static void draw_status(void)
{
    unsigned status = groove_state.playing ? 1 : 0;
    status = status | (unsigned)(octave + 2) << 1;
    if (status == status_shown) return;
    status_shown = status;
    fm1_screen_fill(0, 220, FM1_SCREEN_WIDTH, 20, C_HEAD);
    text(4, 222, groove_state.playing ? "PLAY" : "STOP", groove_state.playing ? C_ACID : C_DIM, C_HEAD);
    text(72, 222, "KEYS BASS 1", C_DIM, C_HEAD);
    fm1_led_set(B_PLAY, groove_state.playing);
}

void groove_screen_init(void)
{
    groove_fm1_init();
    fm1_controls_init();
    for (unsigned key = 0; key < 41; ++key) fm1_led_set(key, 0);
    fm1_screen_init();
    fm1_screen_fill(0, 0, FM1_SCREEN_WIDTH, FM1_SCREEN_HEIGHT, C_BG);
    fm1_screen_fill(0, 0, FM1_SCREEN_WIDTH, 28, C_HEAD);
    fm1_screen_fill(0, 28, FM1_SCREEN_WIDTH, 2, C_ACID);
    text(4, 6, "GROOVEBOX", C_INK, C_HEAD);
    for (unsigned m = 0; m < GROOVE_MACHINES; ++m) text(8, row_y(m), machine_names[m], machine_colors[m], C_BG);
    bpm_shown = 0; status_shown = ~0u;
    draw_cells(1);
    draw_status();
}

static void with_audio_held(void (*fn)(void *), void *arg)
{
    uint32_t state = fm1_device_irq_save();
    fn(arg);
    fm1_device_irq_restore(state);
}
static void do_play(void *arg) { groove_play(&groove_state, *(int *)arg); }
struct note_cmd { int note, on; };
static void do_note(void *arg)
{
    struct note_cmd *c = arg;
    if (c->on) bass_note_on(&groove_state.bass[0], c->note, 0, groove_state.bass[0].gate);
    else bass_note_off(&groove_state.bass[0]);
}

static void nudge_bass(unsigned param, int detents)
{
    struct bass_voice *v = &groove_state.bass[0];
    bass_set(v, param, v->param[param] + 0.02f * (float)detents);
}

void groove_screen_control(void)
{
    struct fm1_controls c;
    fm1_controls_read(&c);
    unsigned pressed = c.buttons & ~previous_buttons;
    previous_buttons = c.buttons;

    if (pressed & (1u << B_PLAY)) { int on = !groove_state.playing; with_audio_held(do_play, &on); }
    if ((pressed & (1u << B_OCT_DOWN)) && octave > -2) --octave;
    if ((pressed & (1u << B_OCT_UP)) && octave < 2) ++octave;

    /* Keys play Bass 1 live: the newest key wins, legato glides. */
    uint32_t down = c.keys & ~previous_keys, up = previous_keys & ~c.keys;
    previous_keys = c.keys;
    for (unsigned k = 0; k < 27; ++k) if (down & (1u << k)) {
        struct note_cmd n = { 41 + (int)k + 12 * octave, 1 };
        with_audio_held(do_note, &n);
    }
    if (up && !c.keys) { struct note_cmd n = { 0, 0 }; with_audio_held(do_note, &n); }

    if (c.encoders[0]) groove_set_bpm(&groove_state, groove_state.bpm + (float)c.encoders[0]);
    if (c.encoders[1]) nudge_bass(BASS_CUTOFF, c.encoders[1]);
    if (c.encoders[2]) nudge_bass(BASS_RESO, c.encoders[2]);
    if (c.encoders[3]) nudge_bass(BASS_ENVMOD, c.encoders[3]);
    if (c.encoders[4]) nudge_bass(BASS_DECAY, c.encoders[4]);
    if (c.encoders[5]) nudge_bass(BASS_ACCENT, c.encoders[5]);
    if (c.encoders[6]) groove_set_delay(&groove_state, DELAY_FEEDBACK, groove_state.delay_param[DELAY_FEEDBACK] + 0.02f * (float)c.encoders[6]);
    groove_master_gain = (unsigned)c.knob * 128u / 1023u;

    unsigned bpm = (unsigned)(groove_state.bpm + 0.5f);
    if (bpm != bpm_shown) {
        bpm_shown = bpm;
        number(240 - 4 - 7 * 12, 6, bpm, C_INK, C_HEAD);
        text(240 - 4 - 4 * 12, 6, " BPM", C_DIM, C_HEAD);
    }
    draw_cells(0);
    draw_status();

    /* Key LEDs follow Bass 1's step on the white keys. */
    static int lit = -1;
    int step = groove_state.playing ? groove_state.current_step[M_BASS1] : -1;
    if (step != lit) {
        if (lit >= 0 && lit < 16) fm1_led_set(14 + white_keys[lit], 0);
        if (step >= 0 && step < 16) fm1_led_set(14 + white_keys[step], 1);
        lit = step;
    }
}

/* MIDI Machine Control from the transfer layer: 1 = stop, else play. */
void groove_screen_mmc(unsigned command)
{
    int on = command != 1;
    with_audio_held(do_play, &on);
}
void groove_screen_tap(uint32_t now) { (void)now; }
