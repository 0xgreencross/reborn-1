/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Host test of firmware/src/storage.c against a simulated NOR flash:
 * erase -> 0xFF, program can only clear bits, page writes must not wrap. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static uint8_t nor[0x100000];
static int fail_after = -1;            /* torn-write injection: stop after N programs */

static int st_read(uint32_t off, void *dst, uint32_t n) { memcpy(dst, nor + off, n); return 0; }
static int st_erase(uint32_t off) { memset(nor + off, 0xFF, 4096); return 0; }
static int st_prog(uint32_t off, const void *src, uint32_t n)
{
    const uint8_t *s = src;
    uint32_t i;
    if (fail_after == 0)
        return -9;
    if (fail_after > 0)
        fail_after--;
    if ((off & 0xFFu) + n > 256u) {
        printf("page wrap at %#x\n", off);
        exit(1);
    }
    for (i = 0; i < n; i++)
        nor[off + i] &= s[i];
    return 0;
}
#include "../firmware/src/app/plat.h"     /* X0X: the object map */
#include "../firmware/src/storage.c"
#define OBJ_PROJECT0 OBJ_SOUND                 /* the test's three data objects: SOUND, PAT0, PAT1 */
#define OBJ_SETTINGS OBJ_SET

static int check(const char *what, int ok)
{
    printf("%-46s %s\n", what, ok ? "ok" : "FAIL");
    return ok ? 0 : 1;
}

int main(void)
{
    char a[600], b[600], got[600];
    int bad = 0, n;
    memset(nor, 0xFF, sizeof nor);
    memset(a, 'A', sizeof a);
    memset(b, 'B', sizeof b);
    bad += check("empty flash loads nothing", st_load(OBJ_PROJECT0, got, sizeof got) < 0);
    bad += check("save A", st_save(OBJ_PROJECT0, a, sizeof a) == 0);
    n = st_load(OBJ_PROJECT0, got, sizeof got);
    bad += check("load returns A", n == (int)sizeof a && !memcmp(got, a, sizeof a));
    bad += check("save B", st_save(OBJ_PROJECT0, b, sizeof b) == 0);
    n = st_load(OBJ_PROJECT0, got, sizeof got);
    bad += check("load returns B (newer seq)", n == (int)sizeof b && !memcmp(got, b, sizeof b));
    fail_after = 1;                                  /* payload page 1 written, the rest torn */
    st_save(OBJ_PROJECT0, a, sizeof a);
    fail_after = -1;
    n = st_load(OBJ_PROJECT0, got, sizeof got);
    bad += check("torn save keeps B", n == (int)sizeof b && !memcmp(got, b, sizeof b));
    fail_after = 3;                                  /* all payload pages, header torn */
    st_save(OBJ_PROJECT0, a, sizeof a);
    fail_after = -1;
    n = st_load(OBJ_PROJECT0, got, sizeof got);
    bad += check("header not written keeps B", n == (int)sizeof b && !memcmp(got, b, sizeof b));
    bad += check("save A again", st_save(OBJ_PROJECT0, a, sizeof a) == 0);
    n = st_load(OBJ_PROJECT0, got, sizeof got);
    bad += check("load returns A", n == (int)sizeof a && !memcmp(got, a, sizeof a));
    n = st_load_prev(OBJ_PROJECT0, got, sizeof got);
    bad += check("the copy before A is B", n == (int)sizeof b && !memcmp(got, b, sizeof b));
    bad += check("no copy before on an empty object", st_load_prev(OBJ_MOTION, got, sizeof got) < 0);
    nor[st_sector(OBJ_PROJECT0, 0) + ST_PAYLOAD_OFF + 10] ^= 0x01;   /* bit rot in one copy */
    nor[st_sector(OBJ_PROJECT0, 1) + ST_PAYLOAD_OFF + 10] ^= 0x01;
    n = st_load(OBJ_PROJECT0, got, sizeof got);
    bad += check("both copies corrupt -> nothing", n < 0);
    bad += check("other objects untouched", st_load(OBJ_PROJECT0 + 1, got, sizeof got) < 0);
    bad += check("settings save/load",
                 st_save(OBJ_SETTINGS, "hello", 5) == 0 && st_load(OBJ_SETTINGS, got, 5) == 5 && !memcmp(got, "hello", 5));
    bad += check("CRC-32 is zlib's (check value 0xCBF43926)", st_crc32("123456789", 9) == 0xCBF43926u);
    memset(nor, 0xFF, sizeof nor);
    st_save(OBJ_PROJECT0 + 2, a, sizeof a);
    st_save(OBJ_PROJECT0 + 2, b, sizeof b);              /* B is newer, in the other copy */
    {
        st_hdr_t h;
        int cur = st_current(OBJ_PROJECT0 + 2, &h);
        nor[st_sector(OBJ_PROJECT0 + 2, (uint32_t)cur) + ST_PAYLOAD_OFF + 300] ^= 0x10;   /* rot in the newer copy */
    }
    n = st_load(OBJ_PROJECT0 + 2, got, sizeof got);
    bad += check("newer copy rotten -> the older one loads", n == (int)sizeof a && !memcmp(got, a, sizeof a));
    bad += check("save over the rotten copy", st_save(OBJ_PROJECT0 + 2, b, sizeof b) == 0);
    n = st_load(OBJ_PROJECT0 + 2, got, sizeof got);
    bad += check("... loads the new data", n == (int)sizeof b && !memcmp(got, b, sizeof b));
    nor[st_sector(OBJ_PROJECT0 + 2, 0) + 8] ^= 0x01;    /* both headers broken */
    nor[st_sector(OBJ_PROJECT0 + 2, 1) + 8] ^= 0x01;
    bad += check("both headers broken -> nothing", st_load(OBJ_PROJECT0 + 2, got, sizeof got) < 0);
    {   /* marks: words kept beside the current copy, with no erase; a new save has none */
        uint32_t v = 0, i, ok = 1;
        char set[300];
        memset(nor, 0xFF, sizeof nor);
        memset(set, 'S', sizeof set);
        bad += check("no mark without a copy", st_mark(OBJ_SETTINGS, 1) != 0 && st_marked(OBJ_SETTINGS, &v) != 0);
        st_save(OBJ_SETTINGS, set, sizeof set);
        bad += check("none after a save", st_marked(OBJ_SETTINGS, &v) != 0 && st_marks_left(OBJ_SETTINGS) == 256);
        for (i = 0; i < 256u; i++)
            ok &= st_mark(OBJ_SETTINGS, 0x50000000u + i) == 0 && st_marked(OBJ_SETTINGS, &v) == 0 && v == 0x50000000u + i;
        bad += check("256 marks, the last one counts", (int)ok);
        bad += check("no room left", st_marks_left(OBJ_SETTINGS) == 0);
        bad += check("then it is full, and keeps the last", st_mark(OBJ_SETTINGS, 7) != 0 && st_marked(OBJ_SETTINGS, &v) == 0 && v == 0x500000FFu);
        n = st_load(OBJ_SETTINGS, got, sizeof got);
        bad += check("the object is as it was", n == (int)sizeof set && !memcmp(got, set, sizeof set));
        st_save(OBJ_SETTINGS, set, sizeof set);
        bad += check("the next save starts anew", st_marked(OBJ_SETTINGS, &v) != 0 && st_mark(OBJ_SETTINGS, 9) == 0 &&
                     st_marked(OBJ_SETTINGS, &v) == 0 && v == 9);
        {
            st_hdr_t h;
            uint32_t m[2] = {8, 0xFFFFFFFFu}, at = st_sector(OBJ_SETTINGS, (uint32_t)st_current(OBJ_SETTINGS, &h)) + ST_MARKS + 8u;
            st_prog(at, m, sizeof m);                    /* the power went half way through one */
        }
        bad += check("a torn mark: the one before", st_marked(OBJ_SETTINGS, &v) == 0 && v == 9);
        bad += check("... and the next goes behind it", st_mark(OBJ_SETTINGS, 10) == 0 && st_marked(OBJ_SETTINGS, &v) == 0 && v == 10);
        memset(set, 'T', sizeof set);
        st_save(OBJ_SOUND, a, sizeof a);
        bad += check("an object too long for marks: none", st_save(OBJ_SOUND, nor, 1800) == 0 && st_mark(OBJ_SOUND, 1) != 0);
    }
    {   /* X0X map: every object in a data region, none in the sample slots (0xA0000..0xDBFFF), no overlaps */
        uint32_t o, p, ok = 1;
        for (o = 0; o < OBJ_NOBJ; o++) {
            uint32_t c;
            for (c = 0; c < 2; c++) {                    /* each copy a sector of its own (the scenes' two are apart) */
                uint32_t a0 = st_sector(o, c), a1 = a0 + 4096;
                int in_data = (a0 >= 0x97000 && a1 <= 0xA0000) || (a0 >= 0xDC000 && a1 <= 0xE0000) ||
                              (a0 >= 0xFC000 && a1 <= 0xFF000);
                if (!in_data || (a0 & 4095u) || st_sector(o, 0) == st_sector(o, 1))
                    ok = 0;
                for (p = 0; p < OBJ_NOBJ * 2u; p++)
                    if (p != o * 2u + c && st_sector(p / 2u, p & 1u) == a0)
                        ok = 0;
            }
        }
        bad += check("objects in data regions, clear of the sample slots", (int)ok);
    }
    printf("%s\n", bad ? "STORAGE TEST FAILED" : "storage test passed");
    return bad != 0;
}
