/* SPDX-License-Identifier: GPL-3.0-only */
/* rb303 (firmware/src/dsp/rb303.c, the port of openrb-338's TB-303) on random note and knob
 * sequences. Built twice by tests/host/run_rb303.sh:
 *  - exact (-DRB303_REAL=double -DRB303_HOST_LIBM): the original's arithmetic. Its output hashes
 *    are in tests/host/rb303.golden, which were checked bit for bit against openrb-338's own
 *    Tb303 (crates/orb-engine, 17625d8) driven by the same scripts; `script N` prints scenario N's
 *    script for that driver (tools/rb303_orb_dump.rs).
 *  - device (float, fastmath, no libm): `compare REF` checks it against the exact build's
 *    renders, per scenario, as a null test.
 * Usage: rb303_test golden FILE | write FILE [regen] | compare FILE | script N | render N */
#include "rb303.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define NSCEN 100
#define MAXBLK 4096
#define MIN_NULL_DB 80.0

static uint32_t rng;
static uint32_t rnd(void) { rng = rng * 1664525u + 1013904223u; return rng >> 8; }
static int rr(int lo, int hi) { return lo + (int)(rnd() % (uint32_t)(hi - lo + 1)); }
static int chance(int pct) { return (int)(rnd() % 100u) < pct; }

/* scenario n as a script: K knob value | ON semis accent slide | OFF | R blocks */
static int script(int n, char *buf, size_t cap)
{
    size_t len = 0;
    int k, step;
#define EMIT(...) (len += (size_t)snprintf(buf + len, cap - len, __VA_ARGS__))
    rng = 0x5eed0000u + (uint32_t)n;
    for (k = 0; k < (RB303_WAVE + 1); k++)
        EMIT("K %d %d\n", k, k == RB303_WAVE ? rr(0, 1) : rr(0, 127));
    for (step = 0; step < 40; step++) {
        if (chance(15)) {
            k = rr(0, (RB303_WAVE + 1) - 1);
            EMIT("K %d %d\n", k, k == RB303_WAVE ? rr(0, 1) : rr(0, 127));
        }
        if (chance(80))
            EMIT("ON %d %d %d\n", rr(-24, 30), chance(30), chance(25));
        EMIT("R %d\n", rr(1, 8));
        if (chance(85))
            EMIT("OFF\n");
        EMIT("R %d\n", rr(1, 12));
    }
    EMIT("R 100\n");
#undef EMIT
    return len < cap;
}

/* runs scenario n; returns the number of samples written to out */
static int render(int n, float *out)
{
    static char buf[8192];
    char *line, *save = NULL;
    int total = 0, a, b, c, i;
    rb303_t v;
    if (!script(n, buf, sizeof buf))
        return -1;
    rb303_init(&v);
    for (line = strtok_r(buf, "\n", &save); line; line = strtok_r(NULL, "\n", &save)) {
        if (sscanf(line, "K %d %d", &a, &b) == 2)
            rb303_set(&v, a, b);
        else if (sscanf(line, "ON %d %d %d", &a, &b, &c) == 3)
            rb303_note_on(&v, a, b, c);
        else if (!strcmp(line, "OFF"))
            rb303_note_off(&v);
        else if (sscanf(line, "R %d", &a) == 1)
            for (i = 0; i < a && total / RB303_BLOCK < MAXBLK; i++, total += RB303_BLOCK)
                rb303_render(&v, out + total, RB303_BLOCK);
    }
    return total;
}

static uint64_t fnv(const float *x, int n)
{
    const unsigned char *p = (const unsigned char *)x;
    uint64_t h = 0xcbf29ce484222325ull;
    size_t i;
    for (i = 0; i < (size_t)n * 4u; i++)
        h = (h ^ p[i]) * 0x100000001b3ull;
    return h;
}

static float buf[MAXBLK * RB303_BLOCK], ref[MAXBLK * RB303_BLOCK];

int main(int argc, char **argv)
{
    int n, len, fails = 0;
    if (argc == 2 && !strcmp(argv[1], "knobs")) {        /* ours: SLIDE and ACCENT DECAY, short to long */
        static const int K[] = {0, 10, 21, 40, 80, 127};
        float o[RB303_BLOCK];
        int k, last_g = -1, last_d = -1;
        for (k = 0; k < 6; k++) {
            rb303_t v;
            int g, d;
            rb303_init(&v);
            rb303_set(&v, RB303_SLIDE, K[k]);
            rb303_set(&v, RB303_ACCDEC, K[k]);
            rb303_note_on_legato(&v, 0, 1, 0);
            for (d = 0; d < 9000 && v.env > 0.1f; d++)
                rb303_render(&v, o, RB303_BLOCK);
            rb303_note_on_legato(&v, 12, 0, 1);           /* an octave up: until it is a tenth of a semitone away */
            for (g = 0; g < 9000 && v.pitch + 102u < v.pitch_target; g++)
                rb303_render(&v, o, RB303_BLOCK);
            printf("knobs at %3d: a slide %d blocks, an accent %d\n", K[k], g, d);
            fails += g <= last_g || d <= last_d;
            for (n = 0; n < 9000 && v.pitch != v.pitch_target && K[k] != 21; n++)
                rb303_render(&v, o, RB303_BLOCK);
            fails += K[k] != 21 && v.pitch != v.pitch_target;   /* and it arrives */
            last_g = g;
            last_d = d;
        }
        puts(fails ? "SLIDE and ACCENT DECAY: FAILED" : "SLIDE and ACCENT DECAY: longer all the way up");
        return fails != 0;
    }
    if (argc == 3 && !strcmp(argv[1], "script")) {
        static char s[8192];
        script(atoi(argv[2]), s, sizeof s);
        fputs(s, stdout);
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "render")) {
        len = render(atoi(argv[2]), buf);
        fwrite(buf, 4, (size_t)len, stdout);
        return 0;
    }
    if (argc >= 3 && !strcmp(argv[1], "golden")) {    /* exact build: the hashes */
        FILE *f = fopen(argv[2], "r");
        unsigned long long want;
        if (!f) { perror(argv[2]); return 1; }
        for (n = 0; n < NSCEN; n++) {
            if (fscanf(f, "%llx", &want) != 1) { printf("golden file short at %d\n", n); return 1; }
            len = render(n, buf);
            if (fnv(buf, len) != (uint64_t)want) {
                printf("scenario %d: %016llx, golden %016llx\n", n, (unsigned long long)fnv(buf, len), want);
                fails++;
            }
        }
        fclose(f);
        printf("exact build: %d of %d scenarios as openrb-338, bit for bit\n", NSCEN - fails, NSCEN);
        return fails != 0;
    }
    if (argc >= 3 && !strcmp(argv[1], "write")) {      /* exact build: the renders for compare, or regen the golden */
        FILE *f = fopen(argv[2], "wb");
        if (!f) { perror(argv[2]); return 1; }
        for (n = 0; n < NSCEN; n++) {
            len = render(n, buf);
            if (argc > 3)
                fprintf(f, "%016llx\n", (unsigned long long)fnv(buf, len));
            else {
                fwrite(&len, sizeof len, 1, f);
                fwrite(buf, 4, (size_t)len, f);
            }
        }
        fclose(f);
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "compare")) {    /* device build against the exact renders */
        FILE *f = fopen(argv[2], "rb");
        double worst = 1e9, sum = 0.0;
        if (!f) { perror(argv[2]); return 1; }
        for (n = 0; n < NSCEN; n++) {
            double e = 0.0, s = 0.0, db;
            int rl, i;
            if (fread(&rl, sizeof rl, 1, f) != 1 || rl < 0 || rl > MAXBLK * RB303_BLOCK ||
                fread(ref, 4, (size_t)rl, f) != (size_t)rl) {
                printf("reference file short at %d\n", n);
                return 1;
            }
            len = render(n, buf);
            if (len != rl) { printf("scenario %d: %d samples, reference %d\n", n, len, rl); return 1; }
            for (i = 0; i < len; i++) {
                double d = (double)buf[i] - (double)ref[i];
                e += d * d;
                s += (double)ref[i] * (double)ref[i];
            }
            db = e > 0.0 ? 10.0 * log10(s / e) : 300.0;
            if (db < MIN_NULL_DB) {
                printf("scenario %d: device build nulls to only -%.1f dB\n", n, db);
                fails++;
            }
            worst = db < worst ? db : worst;
            sum += db;
        }
        fclose(f);
        printf("device build against the exact one: null -%.1f dB worst, -%.1f dB mean (limit -%.0f dB)\n",
               worst, sum / NSCEN, MIN_NULL_DB);
        return fails != 0;
    }
    fprintf(stderr, "usage: rb303_test golden FILE | write FILE [regen] | compare FILE | script N | render N\n");
    return 2;
}
