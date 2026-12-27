/* SPDX-License-Identifier: GPL-3.0-only */
/* ReBorn-1 shared effects memory: see fxmem.h. */
#include "fxmem.h"

void fxmem_init(fxmem_t *m, void *buf, uint32_t size)
{
    int i;
    uintptr_t a = (uintptr_t)buf, b = (a + FXMEM_ALIGN - 1u) & ~(uintptr_t)(FXMEM_ALIGN - 1u);
    m->base = (uint8_t *)b;
    m->size = size > (uint32_t)(b - a) ? size - (uint32_t)(b - a) : 0u;
    m->size &= ~(FXMEM_ALIGN - 1u);
    for (i = 0; i < FXMEM_MAX; i++)
        m->off[i] = m->len[i] = 0;
    m->used = 0;
    m->flex_off = 0;
    m->flex_len = m->size;
}

int fxmem_plan(fxmem_t *m, const uint32_t *want, int n, uint32_t min_flex, uint32_t *moved)
{
    uint32_t off[FXMEM_MAX], len[FXMEM_MAX], at = 0, mv = 0;
    int i;
    if (n > FXMEM_MAX)
        n = FXMEM_MAX;
    for (i = 0; i < FXMEM_MAX; i++) {
        uint32_t w = i < n ? want[i] : 0u;
        w = (w + FXMEM_ALIGN - 1u) & ~(FXMEM_ALIGN - 1u);
        off[i] = w ? at : 0u;
        len[i] = w;
        if (w > m->size - at)
            return -1;
        at += w;
    }
    if (m->size - at < min_flex)
        return -1;
    for (i = 0; i < FXMEM_MAX; i++) {
        /* a region keeps its content only if it stays exactly where it was, with the same size */
        if (len[i] && (off[i] != m->off[i] || len[i] != m->len[i]))
            mv |= 1u << i;
        m->off[i] = off[i];
        m->len[i] = len[i];
    }
    if (at != m->flex_off || m->size - at != m->flex_len)
        mv |= 1u << FXMEM_MAX;
    m->flex_off = at;
    m->flex_len = m->size - at;
    m->used = at;
    if (moved)
        *moved = mv;
    return 0;
}
