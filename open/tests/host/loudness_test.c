/* SPDX-License-Identifier: GPL-3.0-only */
/* A harder hit is never quieter. Each drum hit through the whole engine into the master, softest to hardest, with
 * the effects off, with the factory mix's on (compressor, pump, makeup into the limiter) and with the compressor
 * pushed: the level of a hit's first 0.4 s may not fall as the velocity rises. (The limiter turned an accented 909
 * kick down for its attack alone and left its body low: 0.5 to 1.3 dB quieter than a plain hit.) */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../../firmware/src/app/engine.h"
#include "../../firmware/src/app/plat.h"
#include "../../firmware/src/dsp/master.h"

/* the platform engine.c needs (nothing plays here) */
int plat_cpu2_on(void) { return 0; }
int plat_cpu2_run(void (*fn)(uint32_t), uint32_t a) { (void)fn; (void)a; return 0; }
int plat_cpu2_wait(void) { return 0; }
void plat_cpu2_mark(void) {}
void plat_cpu2_say(volatile uint32_t *at, uint32_t v) { *at = v; }
int plat_cpu2_take(cpu2_line_t w[2], uint32_t c, uint32_t bit) { const int ok = (w[0].ready | w[1].ready) & bit && !((w[0].mine | w[1].mine) & bit); w[c].mine |= bit; return ok; }
int plat_cpu2_see(const volatile uint32_t *a, const volatile uint32_t *b, uint32_t v) { return *a >= v || *b >= v; }
int plat_cpu2_wait_mark(void) { return 0; }
int plat_eq_start(const void *job) { (void)job; return 0; }
void plat_eq_wait(void) {}
uint32_t plat_cycles(void) { return 0; }
int plat_midi_in(uint32_t *p) { (void)p; return 0; }
uint32_t plat_master(void) { return 4096; }
void plat_usb_stem(uint32_t ch, uint32_t nc, const float *l, const float *r, float g0, float g1, uint32_t n)
{
    (void)ch, (void)nc, (void)l, (void)r, (void)g0, (void)g1, (void)n;
}
void plat_midi_out(uint32_t p) { (void)p; }
void plat_midi_out_main(uint32_t p) { (void)p; }
int plat_midi_out_room(void) { return 64; }

#define SPAN 17664                                   /* 0.4 s, whole blocks */

int main(void)
{
    static const struct { const char *name; int driven, pot, val; } SET[] = {
        {"effects off", 0, -1, 0}, {"effects on", 1, -1, 0}, {"PUMP off", 1, MST_PUMP, 0}, {"PUMP high", 1, MST_PUMP, 90},
        {"MAKEUP full", 1, MST_MAKEUP, 127}, {"slow release", 1, MST_RELEASE, 100}, {"COMP full", 1, MST_COMP1, 127},
    };
    static const struct { int kit, v; const char *name; } HIT[] = {
        {0, 0, "909 BD"}, {0, 1, "909 SD"}, {0, 2, "909 LT"}, {1, 0, "808 BD"}, {1, 1, "808 SD"}};
    static pattern_t pat[NPAT];
    static song_t song;
    static lane_t lanes[NLANE];
    static sound_t snd;
    static int32_t o[256];
    int fails = 0;
    unsigned s, h;
    for (s = 0; s < sizeof SET / sizeof SET[0]; s++)
        for (h = 0; h < sizeof HIT / sizeof HIT[0]; h++) {
            float prev = -200.0f, worst = 0.0f, first = 0.0f, db = 0.0f;
            int vel;
            (SET[s].driven ? engine_sound_driven : engine_sound_defaults)(&snd);
            engine_init(pat, &song, lanes, &snd);
            engine_apply_sound(&snd);
            if (SET[s].pot >= 0)
                engine_set(T_MST, 0, SET[s].pot, SET[s].val);
            for (vel = 37; vel <= 127; vel += 10) {
                double e = 0.0;
                int k, i, j;
                for (k = 0; k < 3; k++)               /* the third at a steady pulse */
                    for (engine_drum(HIT[h].kit, HIT[h].v, (float)vel / 127.0f), i = 0; i < SPAN; i += 128) {
                        engine_render(o, 128);
                        for (j = 0; j < 128 && k == 2; j++)
                            e += (double)o[2 * j] * o[2 * j];
                    }
                db = (float)(10.0 * log10(e / SPAN + 1e-9) - 20.0 * log10(4194304.0));
                if (vel == 37)
                    first = db;
                worst = fmaxf(worst, prev - db);
                prev = db;
            }
            if (worst > 0.1f || db < first + 1.0f) {
                printf("  FAIL %s, %s: %.2f dB quieter on a harder hit (%.1f dB soft, %.1f hard)\n", HIT[h].name,
                       SET[s].name, (double)worst, (double)first, (double)db);
                fails++;
            } else
                printf("  ok   %s, %s: %.1f dB soft, %.1f hard, never falls more than %.2f\n", HIT[h].name, SET[s].name,
                       (double)first, (double)db, (double)worst);
        }
    printf(fails ? "loudness: %d FAILED\n" : "loudness: ok\n", fails);
    return fails != 0;
}
