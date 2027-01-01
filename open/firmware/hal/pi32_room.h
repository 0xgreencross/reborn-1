/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef PI32_ROOM_H
#define PI32_ROOM_H
/* The reverb's inner loops (dsp/fxbus.c) with the chip's paired instructions (see pi32_dsp.h): the sums of the C beside each
 * use, in the same order, so the samples are the same to the bit. A register stored in the line after the one that makes
 * it, or a turn later, is on purpose: nothing waits. "w": r0..r7, which a paired load or store needs. */
#ifdef __PI32V2__
/* p = the largest of p and n samples' bits without their signs. x: the first, loaded. 3 cycles a sample */
#define PI32_PEAK(n, v, x, t, p, k) __asm__ volatile("rep %[_n] {\n\t" \
    "%[_t] = %[_x] & %[_k] #\n\t%[_x] = [%[_v]++=4]\n\t%[_p] = umax(%[_p], %[_t])\n\t}" \
    : [_n] "+r"(n), [_v] "+w"(v), [_x] "+w"(x), [_t] "=&r"(t), [_p] "+r"(p) : [_k] "r"(k) : "memory")
/* n samples plus g, the sums' low bytes to m. 4 cycles a sample */
#define PI32_LOW8(n, v, x, q, m, g) __asm__ volatile("rep %[_n] {\n\t" \
    "%[_q] = %[_x] + %[_g] (f) #\n\t%[_x] = [%[_v]++=4]\n\tb[%[_m]++=1] = %[_q]\n\t}" \
    : [_n] "+r"(n), [_v] "+w"(v), [_x] "+w"(x), [_q] "=&w"(q), [_m] "+w"(m) : [_g] "r"(g) : "memory")
/* n bytes as floats times k. b: the first, loaded; o: the sample before, stored first. 5 cycles a sample */
#define PI32_BYTES(n, m, b, t, o, d, k) __asm__ volatile("rep %[_n] {\n\t" \
    "%[_t] = itof(%[_b]) #\n\t%[_b] = b[%[_m]++=1] (u)\n\t%[_o] = %[_t] * %[_k] (f) #\n\t[%[_d]++=4] = %[_o]\n\t" \
    "%[_b] = %[_b].b0 (s)\n\t}" \
    : [_n] "+r"(n), [_m] "+w"(m), [_b] "+w"(b), [_t] "=&r"(t), [_o] "+w"(o), [_d] "+w"(d) : [_k] "r"(k) : "memory")
/* One sample through two of the diffusers: 30 cycles. h: the first one's oldest, loaded; q, o: what the sample before leaves
 * to store in the second one's line (at p1) and in x (at X); x: the sample, loaded */
#define PI32_AP2(X, x, o, p0, p1, h, q, c, d, t, v, g, lo, hi) __asm__ volatile( \
    "%[_d] = itof(%[_h]) #\n\th[%[_p1]++=2] = %[_q]\n\t" \
    "%[_t] = %[_d] * %[_g] (f) #\n\t[%[_X]++=4] = %[_o]\n\t" \
    "%[_v] = %[_x] + %[_t] (f) #\n\t%[_x] = [%[_X]+4]\n\t" \
    "%[_q] = ftoi(%[_v]) (trunc)\n\t" \
    "%[_q] = smax(%[_q], %[_lo])\n\t" \
    "%[_t] = %[_v] * %[_g] (f) #\n\t%[_h] = h[%[_p1]+0] (u)\n\t" \
    "%[_q] = smin(%[_q], %[_hi])\n\t" \
    "%[_h] = %[_h].l (s)\n\t" \
    "%[_c] = %[_d] - %[_t] (f)\n\t" \
    "%[_d] = itof(%[_h]) #\n\th[%[_p0]++=2] = %[_q]\n\t" \
    "%[_t] = %[_d] * %[_g] (f) #\n\t%[_h] = h[%[_p0]+0] (u)\n\t" \
    "%[_v] = %[_c] + %[_t] (f)\n\t" \
    "%[_q] = ftoi(%[_v]) (trunc)\n\t" \
    "%[_q] = smax(%[_q], %[_lo])\n\t" \
    "%[_t] = %[_v] * %[_g] (f)\n\t" \
    "%[_q] = smin(%[_q], %[_hi])\n\t" \
    "%[_h] = %[_h].l (s)\n\t" \
    "%[_o] = %[_d] - %[_t] (f)" \
    : [_X] "+w"(X), [_x] "+w"(x), [_o] "+w"(o), [_p0] "+w"(p0), [_p1] "+w"(p1), [_h] "+w"(h), [_q] "+w"(q), \
    [_c] "=&r"(c), [_d] "=&r"(d), [_t] "=&r"(t), [_v] "=&r"(v) : [_g] "r"(g), [_lo] "r"(lo), [_hi] "r"(hi) : "memory")
/* s[] = (x[t] - e x[t - 1]) k, n samples. x: the first, loaded; t: e x[-1]; y: the sample before, stored first. 6 cycles */
#define PI32_EMPH(n, X, S, x, t, d, y, e, k) __asm__ volatile("rep %[_n] {\n\t" \
    "%[_d] = %[_x] - %[_t] (f) #\n\t[%[_S]++=4] = %[_y]\n\t" \
    "%[_t] = %[_x] * %[_e] (f) #\n\t%[_x] = [%[_X]++=4]\n\t" \
    "%[_y] = %[_d] * %[_k] (f)\n\t}" \
    : [_n] "+r"(n), [_X] "+w"(X), [_S] "+w"(S), [_x] "+w"(x), [_t] "+r"(t), [_d] "=&r"(d), [_y] "+w"(y) \
    : [_e] "r"(e), [_k] "r"(k) : "memory")
/* One sample of two lines through their dampers (z = c z + in) and the mix's first stage, in place: 12 cycles. a, b: the
 * lines' samples, loaded; d: what the sample before leaves to store at B */
#define PI32_DAMP2() \
    "%[_z0] = %[_z0] * %[_c0] (f) #\n\t[%[_B]++=4] = %[_d]\n\t" \
    "%[_z1] = %[_z1] * %[_c1] (f)\n\t" \
    "%[_z0] = %[_z0] + %[_a] (f) #\n\t%[_a] = [%[_A]+4]\n\t" \
    "%[_z1] = %[_z1] + %[_b] (f) #\n\t%[_b] = [%[_B]+4]\n\t" \
    "%[_s] = %[_z0] + %[_z1] (f)\n\t" \
    "%[_d] = %[_z0] - %[_z1] (f) #\n\t[%[_A]++=4] = %[_s]\n\t"
#define PI32_DAMP2X4(A, B, a, b, s, d, z0, z1, c0, c1) __asm__ volatile( \
    PI32_DAMP2() PI32_DAMP2() PI32_DAMP2() PI32_DAMP2() \
    : [_A] "+w"(A), [_B] "+w"(B), [_a] "+w"(a), [_b] "+w"(b), [_s] "=&w"(s), [_d] "+w"(d), [_z0] "+r"(z0), [_z1] "+r"(z1) \
    : [_c0] "r"(c0), [_c1] "r"(c1) : "memory")
/* One sample of the mix's last two stages over four lines, in place, the input added: 26 cycles. u, v: two of the lines'
 * samples, loaded. The names of the lines' places are what goes there: S and D the sum and difference of b0 and b4, Q and T
 * those of b2 and b6, and T also to R, before the input. D and Q come a sample late. The two groups differ in the signs and
 * in which line is which: EVEN and ODD. 16 samples: X begins on 64 bytes, which ends the loop (no register is left to count) */
#define PI32_MIX4_EVEN "+", "-", "[%[_D]+0]", "[%[_T]+0]", "[%[_S]+4]", "[%[_Q]+4]"
#define PI32_MIX4_ODD "-", "+", "[%[_Q]+4]", "[%[_D]+0]", "[%[_T]+4]", "[%[_S]+4]"
#define PI32_MIX4_(P, M, L4, L6, L0, L2) \
    "%[_b4] = %[_b2] " P " %[_b6] (f) #\n\t[%[_D]++=4] = %[_y]\n\t" \
    "%[_b0] = %[_u] " P " %[_v] (f)\n\t" \
    "%[_b2] = %[_u] " M " %[_v] (f) #\n\t%[_u] = " L4 "\n\t" \
    "%[_y] = %[_b4] - %[_x] (f) #\n\t%[_v] = " L6 "\n\t" \
    "%[_x] = [%[_X]++=4]\n\t" \
    "%[_b4] = %[_u] " P " %[_v] (f) #\n\t[%[_Q]++=4] = %[_y]\n\t" \
    "%[_b6] = %[_u] " M " %[_v] (f) #\n\t%[_u] = " L0 "\n\t" \
    "%[_y] = %[_b0] + %[_b4] (f) #\n\t%[_v] = " L2 "\n\t" \
    "%[_b0] = %[_b0] - %[_b4] (f)\n\t" \
    "%[_y] = %[_y] + %[_x] (f)\n\t" \
    "%[_y] = %[_b2] " M " %[_b6] (f) #\n\t[%[_S]++=4] = %[_y]\n\t" \
    "%[_y] = %[_y] " M " %[_x] (f) #\n\t[%[_R]++=4] = %[_y]\n\t" \
    "%[_y] = %[_b0] + %[_x] (f) #\n\t[%[_T]++=4] = %[_y]\n\t"
#define PI32_MIX4_X(...) PI32_MIX4_(__VA_ARGS__)
#define PI32_MIX4X16(G, S, D, Q, T, R, X, u, v, y, x, b0, b2, b4, b6) __asm__ volatile(".Lmix%=:\n\t" PI32_MIX4_X(G) PI32_MIX4_X(G) "if ((%[_X] & 63) != 0) goto .Lmix%=" \
    : [_S] "+w"(S), [_D] "+w"(D), [_Q] "+w"(Q), [_T] "+w"(T), [_R] "+w"(R), [_u] "+w"(u), [_v] "+w"(v), [_y] "+w"(y), [_X] "+r"(X), \
    [_x] "+r"(x), [_b0] "=&r"(b0), [_b2] "+r"(b2), [_b4] "=&r"(b4), [_b6] "+r"(b6) : : "memory")
/* Three samples of e = (s - ta s[-1]) + em e, e times lv added to O[]: 12 cycles each. Begins and ends with e made, s and u
 * (O's) loaded for the sample at O */
#define PI32_OUT_ "%[_t] = %[_e] * %[_lv] (f)\n\t%[_u] = %[_u] + %[_t] (f)\n\t" \
    "%[_t] = %[_s] * %[_ta] (f) #\n\t%[_s] = [%[_R]++=4]\n\t" \
    "%[_e] = %[_e] * %[_em] (f) #\n\t[%[_O]++=4] = %[_u]\n\t" \
    "%[_t] = %[_s] - %[_t] (f) #\n\t%[_u] = [%[_O]+0]\n\t%[_e] = %[_t] + %[_e] (f)\n\t"
#define PI32_OUT3(R, O, s, u, e, t, ta, em, lv) __asm__ volatile(PI32_OUT_ PI32_OUT_ PI32_OUT_ \
    : [_R] "+w"(R), [_O] "+w"(O), [_s] "+w"(s), [_u] "+w"(u), [_e] "+r"(e), [_t] "=&r"(t) \
    : [_ta] "r"(ta), [_em] "r"(em), [_lv] "r"(lv) : "memory")
#endif
#endif
