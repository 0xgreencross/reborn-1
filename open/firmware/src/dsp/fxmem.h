/* SPDX-License-Identifier: GPL-3.0-only */
/* ReBorn-1 shared effects memory (docs/EFFECTS_MIXER_PROPOSAL.md, section 6).
 *
 * The FM-1's RAM is full, so every effect that needs echo memory (the four send slots, chorus and
 * flanger inserts, the mixer's state) takes it from one area: the RAM that was X0X's 2-second delay
 * line. Each user asks for a fixed number of bytes; one user, the "flex" user (the digital delay),
 * gets whatever is left, so its longest time shrinks as other effects take memory.
 *
 * Layout is deterministic: fixed users in their index order, 8-byte aligned, then the flex user. A
 * new plan keeps every region whose place and size did not change (its tail plays on) and reports
 * the ones that moved or grew, which the caller clears. A plan that does not fit is refused and the
 * old one stays: the caller keeps the old model and the screen says the memory is full. */
#pragma once
#include <stdint.h>

#define FXMEM_MAX 20                  /* fixed users (the mixer, 2 send slots, 14 inserts) */
#define FXMEM_ALIGN 8u

typedef struct {
    uint8_t *base;
    uint32_t size;
    uint32_t off[FXMEM_MAX], len[FXMEM_MAX];
    uint32_t flex_off, flex_len;
    uint32_t used;                    /* bytes taken by fixed users (with alignment) */
} fxmem_t;

void fxmem_init(fxmem_t *m, void *buf, uint32_t size);
/* lay out want[0..n-1] bytes (0 = user absent); moved: bit i set if region i must be cleared, bit
 * FXMEM_MAX (16) if the flex region changed. Returns 0, or -1 (nothing changed) if it doesn't fit
 * with at least min_flex bytes left for the flex user. */
int fxmem_plan(fxmem_t *m, const uint32_t *want, int n, uint32_t min_flex, uint32_t *moved);
static inline void *fxmem_ptr(const fxmem_t *m, int i) { return m->len[i] ? m->base + m->off[i] : 0; }
static inline void *fxmem_flex(const fxmem_t *m) { return m->base + m->flex_off; }
/* bytes a delay line of `seconds` at `rate` Hz, `ch` channels of int16 needs */
static inline uint32_t fxmem_delay_bytes(float seconds, float rate, int ch)
{
    return ((uint32_t)(seconds * rate + 0.999f) + 4u) * 2u * (uint32_t)ch;
}
