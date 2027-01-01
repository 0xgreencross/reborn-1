/* SPDX-License-Identifier: GPL-3.0-only */
/* The code that runs from RAM (.hot_text), packed in the image by tools/pack16.py and unpacked once at the start: a quarter
 * less flash. Halfwords, for the chip's instructions are one to three of them. A stream of halfwords, read as bits from the
 * lowest on: 0, then the next halfword is one of the code as it is; 1, a length (gamma) and a distance (gamma - 1, five
 * low bits) to the same halfwords earlier on. A gamma number: from 1, while a 1 comes, the bit behind it is its next. */
#pragma once
#include <stdint.h>

/* 0: done. Whatever the stream holds, it ends, and writes and reads back only between d and end */
static int unpack16(const uint16_t *s, uint16_t *d, const uint16_t *end)
{
    const uint16_t *const start = d;
    uint32_t acc = 1u;                          /* the bits left, a 1 above them */
#define UNPACK_BIT (acc == 1u ? (void)(acc = *s++ | 1u << 16) : (void)0, b = acc & 1u, acc >>= 1, b)
    uint32_t b;
    while (d < end) {
        uint32_t x, l = 0, k;
        if (!UNPACK_BIT) {
            *d++ = *s++;
            continue;
        }
        for (k = 0;; k++) {
            x = 1u;
            while (UNPACK_BIT) {
                const uint32_t y = UNPACK_BIT;
                x = x << 1 | y;
                if (x >> 16)
                    return -1;
            }
            if (k)
                break;
            l = x;
        }
        for (x--, k = 0; k < 5u; k++) {
            const uint32_t y = UNPACK_BIT;
            x = x << 1 | y;
        }
        if (x >= (uint32_t)(d - start) || l > (uint32_t)(end - d))
            return -1;
        for (; l; l--, d++)
            *d = *(d - x - 1);
    }
    return 0;
#undef UNPACK_BIT
}
