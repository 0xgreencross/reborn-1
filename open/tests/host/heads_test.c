/* SPDX-License-Identifier: GPL-3.0-only */
/* The drums' first moments unpacked ahead (rbdrum.h RBD_HEAD), and the drums cocked (rbd_cock_t): the same to the bit as without them, whatever the pots, the pitch, the
 * lengths rendered, a hit's place, a new hit inside the last one's head, or a sample changed while its place is read or filled. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "drum808.h"
#include "drum909.h"
#define ROUNDS 400
#define LEN 60
static drum808_t d8;
static drum909_t d9;
static rbd_head_t mem[RBD_HEADS];
static uint32_t cocks[RBD_HEADS * RBD_COCK / 4];
static uint32_t sd;
static uint32_t rn(uint32_t n) { sd ^= sd << 13; sd ^= sd >> 17; sd ^= sd << 5; return sd % n; }
static uint32_t out_of, cocked;                   /* hits that began in a head; out of a cocked drum */
static uint64_t play(uint32_t seed, int ahead)
{
    static float l[256], r[256], a[256], b[256];
    uint64_t h = 1469598103934665603ull;
    int i, k, n, t, v = 0, half = 0;
    sd = seed * 2654435761u | 1u;
    memset(&d8, 0, sizeof d8);
    memset(&d9, 0, sizeof d9);
    drum808_init(&d8);
    drum909_init(&d9);
    rbd_heads_in(ahead ? mem : 0, ahead ? cocks : 0);
    for (t = 0; t < LEN; t++) {
        uint32_t x;
        k = (v = (v + 1) % RBD_HEADS) < RBD_HEADS / 2 ? drum808_next(&d8, v) : drum909_next(&d9, v - RBD_HEADS / 2);
        rbd_heads_step(rbd_heads_want(v, k) && !rbd_head_used(v < RBD_HEADS / 2 ? d8.v : d9.v, RBD_HEADS / 2, v) ? v : -1, k);
        if (v < RBD_HEADS / 2)
            drum808_cock(&d8, v);
        else
            drum909_cock(&d9, v - RBD_HEADS / 2);
        if (!(t & 7))
            for (i = (int)rn(12); i > 0; i--) {
                k = (int)rn(D8_NUM);
                if (drum808_nparams(k))
                    drum808_set(&d8, k, (int)rn((uint32_t)drum808_nparams(k)), (int)rn(128));
                k = (int)rn(DR_NUM);
                if (drum909_nparams(k))
                    drum909_set(&d9, k, (int)rn((uint32_t)drum909_nparams(k)), (int)rn(128));
            }
        half = rn(3) ? 256 : 1 + (int)rn(256);
        for (i = 0; i < 2; i++) {                 /* hits at the block's start and inside it */
            n = i ? 256 - half : half;
            for (x = rn(4) ? rn(3) : 22; x > 0; x--) {
                k = (int)rn(22);
                d8.semis = d9.semis = rn(4) ? 0.0f : (float)(int)rn(25) - 12.0f;
                cocked += rbd_cock_ok[k < 11 ? k : k + 1] && d8.semis == 0.0f;
                if (k < 11)
                    drum808_trigger(&d8, k, 0.3f + 0.1f * (float)rn(8));
                else
                    drum909_trigger(&d9, k - 11, 0.3f + 0.1f * (float)rn(8));
                if (ahead)
                    out_of += (k < 11 ? d8.v[k].a.dec.left : d9.v[k - 11].a.dec.left) == RBD_IN_HEAD;
            }
            if (!n)
                continue;
            memset(l, 0, sizeof l); memset(r, 0, sizeof r); memset(a, 0, sizeof a); memset(b, 0, sizeof b);
            drum808_render_st(&d8, l, r, a, b, n);
            drum909_render_st(&d9, l, r, a, b, n);
            for (k = 0; k < n; k++) {
                uint32_t w[4];
                memcpy(w, &l[k], 4); memcpy(w + 1, &r[k], 4); memcpy(w + 2, &a[k], 4); memcpy(w + 3, &b[k], 4);
                h = (h ^ w[0] ^ (uint64_t)w[1] << 32) * 1099511628211ull;
                h = (h ^ w[2] ^ (uint64_t)w[3] << 32) * 1099511628211ull;
            }
        }
    }
    return h;
}
int main(void)
{
    uint32_t s, bad = 0;
    for (s = 1; s <= ROUNDS; s++)
        if (play(s, 0) != play(s, 1)) {
            printf("  FAIL: round %u sounds different with the drums' first moments unpacked ahead\n", (unsigned)s);
            bad++;
        }
    printf("heads: %u rounds, %u hits out of a head, %u out of a cocked drum, %u different\n", ROUNDS, (unsigned)out_of, (unsigned)cocked, (unsigned)bad);
    return bad || out_of < 1000u || cocked < 1000u;
}
