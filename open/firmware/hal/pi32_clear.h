/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef PI32_CLEAR_H
#define PI32_CLEAR_H
#include <stdint.h>
/* p[0..bytes) = 0. An effect's or the delay's memory is up to 176 KB, cleared in the block that lays it out: a byte or a sample at
 * a time that took half of the block, thirty-two bytes at a time it takes a thirtieth. */
static __attribute__((noinline, unused)) void pi32_clear(void *p, uint32_t bytes)
{
    uint8_t *b = (uint8_t *)p;
    while (bytes && ((uintptr_t)b & 3u)) {
        *b++ = 0;
        bytes--;
    }
#ifdef __PI32V2__
    while (bytes >= 32u) {
        uint32_t m = bytes >> 5;
        m = m > 30u ? 30u : m;
        bytes -= m << 5;
        __asm__ volatile("rep %[m] {\n\t[%[b]++=4] = %[z]\n\t[%[b]++=4] = %[z]\n\t[%[b]++=4] = %[z]\n\t[%[b]++=4] = %[z]\n\t"
            "[%[b]++=4] = %[z]\n\t[%[b]++=4] = %[z]\n\t[%[b]++=4] = %[z]\n\t[%[b]++=4] = %[z]\n\t}"
            : [m] "+r"(m), [b] "+w"(b) : [z] "w"(0) : "memory");
    }
#endif
    while (bytes--)
        *b++ = 0;
}
/* memcpy: a word at a time where both ends lie on words */
static __attribute__((noinline, unused)) void pi32_copy(void *p, const void *q, uint32_t bytes)
{
    uint8_t *d = (uint8_t *)p;
    const uint8_t *s = (const uint8_t *)q;
#ifdef __PI32V2__
    if (!(((uintptr_t)d | (uintptr_t)s) & 3u))
        while (bytes >= 4u) {
            uint32_t m = bytes >> 2, t;
            m = m > 30u ? 30u : m;
            bytes -= m << 2;
            __asm__ volatile("rep %[m] {\n\t%[t] = [%[s]++=4]\n\t[%[d]++=4] = %[t]\n\t}"
                : [m] "+r"(m), [d] "+w"(d), [s] "+w"(s), [t] "=&w"(t) : : "memory");
        }
#endif
    while (bytes--)
        *d++ = *s++;
}
#endif
