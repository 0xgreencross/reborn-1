/* SPDX-License-Identifier: GPL-3.0-only */
/* firmware/src/unpack.h on what tools/pack16.py made: as it was; and packed code that is damaged (a bit, a run, the flash's
 * erased 0xFF, noise): it always ends, writes nothing outside, and is never taken for good (the sum fm1_cstart checks) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "unpack.h"
static uint32_t crc(const void *p, size_t n)
{
    const uint8_t *b = p;
    uint32_t c = ~0u;
    int k;
    while (n--)
        for (c ^= *b++, k = 0; k < 8; k++)
            c = c >> 1 ^ (c & 1u ? 0xEDB88320u : 0u);
    return ~c;
}
static size_t rd(const char *f, void *b, size_t n)
{
    FILE *h = fopen(f, "rb");
    size_t r = h ? fread(b, 1, n, h) : 0;
    if (h)
        fclose(h);
    return r;
}
int main(int c, char **v)
{
    enum { MAX = 65536 };
    static uint8_t raw[MAX], in[MAX];
    uint32_t sum, seed = 1, taken = 0, gave_up = 0;
    size_t n, m;
    int t;
    if (c < 3 || !(n = rd(v[1], raw, MAX)) || !(m = rd(v[2], in, MAX)))
        return 2;
    sum = crc(raw, n);
    for (t = 0; t < 3000; t++) {
        /* each run with its own copies, so that the sanitizer sees one place too far; the stream: what follows in the flash */
        const size_t room = m + 2u * n * 10u;
        uint16_t *s = malloc(room), *d = malloc(n);
        int r;
        uint32_t k, at = (seed = seed * 1103515245u + 12345u) >> 8;
        memset(s, t & 1 ? 0xFF : 0, room);
        memcpy(s, in, m);
        if (t) {
            uint8_t *b = (uint8_t *)s;
            const uint32_t len = t % 4 == 0 ? 1u : t % 4 == 1 ? 64u : t % 4 == 2 ? 4096u : (uint32_t)m;
            at %= (uint32_t)m;
            for (k = 0; k < len && at + k < m; k++)
                b[at + k] = t % 4 == 0 ? (uint8_t)(b[at + k] ^ 1u << (t >> 2 & 7)) : t % 8 < 4 ? 0xFF : (uint8_t)((seed = seed * 1103515245u + 12345u) >> 16);
        }
        r = unpack16(s, d, d + n / 2);
        if (!t && (r || memcmp(d, raw, n))) {
            printf("FAIL: it does not come back as it was\n");
            return 1;
        }
        if (t && !memcmp(s, in, m))
            continue;                                     /* (nothing was changed) */
        gave_up += t && r;
        if (t && !r && crc(d, n) == sum) {
            taken++;
            if (memcmp(d, raw, n)) {
                printf("FAIL: damaged code taken for good\n");
                return 1;
            }
        }
        free(s);
        free(d);
    }
    printf("unpack: %u B from %u; 2999 damaged ones: %u given up, %u the same after all, none taken for good\n", (unsigned)n, (unsigned)m, gave_up, taken);
    return 0;
}
