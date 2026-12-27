/* SPDX-License-Identifier: GPL-3.0-only */
/* The shared effects memory (fxmem.c): layout, alignment, the flex remainder, refusal of a plan that
 * does not fit (the old plan stays), and which regions a new plan reports as moved. */
#include <stdio.h>
#include "../../firmware/src/dsp/fxmem.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("  FAIL: "); } else printf("  ok   "); printf(__VA_ARGS__); printf("\n"); } while (0)

static uint8_t area[176403];

int main(void)
{
    fxmem_t m;
    uint32_t mv = 0, a[4] = {53000, 0, 24001, 10000}, b[4] = {53000, 44000, 24001, 10000}, big[2] = {170000, 10000};
    int i, ok = 1;
    fxmem_init(&m, area + 3, sizeof area - 3);
    CHECK(((uintptr_t)m.base & 7u) == 0 && m.size % 8u == 0 && m.size <= sizeof area - 3, "aligned base and size (%u B)", (unsigned)m.size);
    CHECK(m.flex_len == m.size, "empty plan: all of it is flex");
    CHECK(fxmem_plan(&m, a, 4, 0, &mv) == 0, "a plan that fits is taken");
    for (i = 0; i < 4; i++)
        ok &= (m.off[i] % 8u) == 0 && m.len[i] >= a[i] && m.len[i] < a[i] + 8u;
    CHECK(ok, "regions aligned, sized to their request");
    CHECK(m.len[1] == 0 && fxmem_ptr(&m, 1) == 0, "an absent user has no region");
    CHECK(m.off[3] >= m.off[2] + m.len[2] && m.flex_off >= m.off[3] + m.len[3], "regions don't overlap; flex after them");
    CHECK(mv == (1u | 4u | 8u | (1u << FXMEM_MAX)), "first plan: every region moved (0x%x)", (unsigned)mv);
    CHECK(fxmem_plan(&m, b, 4, 0, &mv) == 0, "adding user 1");
    CHECK(mv == (2u | 4u | 8u | (1u << FXMEM_MAX)), "user 0 keeps its place (and tail); 1, 2, 3 and flex move (0x%x)", (unsigned)mv);
    CHECK(fxmem_plan(&m, b, 4, 0, &mv) == 0 && mv == 0, "the same plan again moves nothing");
    {
        uint32_t off3 = m.off[3];
        CHECK(fxmem_plan(&m, big, 2, 0, &mv) == -1 && m.off[3] == off3, "a plan that doesn't fit is refused; the old one stays");
    }
    CHECK(fxmem_plan(&m, b, 4, m.size, &mv) == -1, "refused when the flex user can't get its minimum");
    { uint32_t d = fxmem_delay_bytes(0.6f, 22050.0f, 2); CHECK(d >= (13230u + 4u) * 4u && d <= (13231u + 4u) * 4u, "delay bytes: 0.6 s at 22.05 kHz stereo (%u)", (unsigned)d); }
    printf(fails ? "fxmem: %d FAILED\n" : "fxmem: all ok\n", fails);
    return fails != 0;
}
