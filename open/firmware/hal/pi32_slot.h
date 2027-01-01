/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef PI32_SLOT_H
#define PI32_SLOT_H
/* The send effects' inner loops (dsp/fxslot.c) with the chip's paired instructions (see pi32_dsp.h): the sums of the C beside
 * each use, in the same order, so the samples are the same to the bit. n: 1 to 31, no jump, 32 bytes of code at most.
 * "w": r0..r7, which a paired load or store needs. R: a row's floats */
#ifdef __PI32V2__
#define PI32_REP "rep %[_n] {\n\t"
/* *w++ = x[t], x[t] = *q++. 8 cycles */
#define PI32_LINE(n, w, q, X, x, v, f) __asm__ volatile(PI32_REP \
    "%[_v] = ftoi(%[_x]) (trunc) #\n\t%[_x] = [%[_X]+4]\n\t%[_v] = sat16(%[_v]) (s)\n\th[%[_w]++=2] = %[_v]\n\t%[_v] = h[%[_q]++=2] (s)\n\t" \
    "%[_f] = itof(%[_v])\n\t[%[_X]++=4] = %[_f]\n\t}" \
    : [_n] "+r"(n), [_w] "+w"(w), [_q] "+w"(q), [_X] "+w"(X), [_x] "+w"(x), [_v] "=&w"(v), [_f] "=&w"(f) : : "memory")
/* A line through its damper, z += (h g - z) c, each z to a row of its own: 9 cycles. h: the first, loaded; the first row gets z
 * as it was */
#define PI32_DAMP(n, q, Y, h, t, z, g, c, R) __asm__ volatile(PI32_REP \
    "%[_t] = itof(%[_h]) #\n\t%[_h] = h[%[_q]++=2] (u)\n\t[%[_Y]++=%[_R]] = %[_z]\n\t%[_t] = %[_t] * %[_g] (f)\n\t%[_h] = %[_h].l (s)\n\t" \
    "%[_t] = %[_t] - %[_z] (f)\n\t%[_t] = %[_t] * %[_c] (f)\n\t%[_z] = %[_z] + %[_t] (f)\n\t}" \
    : [_n] "+r"(n), [_q] "+w"(q), [_Y] "+r"(Y), [_h] "+w"(h), [_t] "=&r"(t), [_z] "+r"(z) : [_g] "r"(g), [_c] "r"(c), [_R] "i"(4 * (R)) : "memory")
/* *w++ = y c + x, OP: + or -. 7 cycles. a, x: the first, loaded; p: what the sample before leaves to store */
#define PI32_MIXW(n, w, Y, X, a, x, p, s, c, OP, R) __asm__ volatile(PI32_REP \
    "%[_s] = %[_a] * %[_c] (f)\n\t%[_a] = [%[_Y]++=%[_R]]\n\t%[_s] = %[_s] " OP " %[_x] (f) #\n\th[%[_w]++=2] = %[_p]\n\t" \
    "%[_p] = ftoi(%[_s]) (trunc) #\n\t%[_x] = [%[_X]++=4]\n\t%[_p] = sat16(%[_p]) (s)\n\t}" \
    : [_n] "+r"(n), [_w] "+w"(w), [_Y] "+r"(Y), [_X] "+w"(X), [_a] "+r"(a), [_x] "+w"(x), [_p] "+w"(p), [_s] "=&r"(s) \
    : [_c] "r"(c), [_R] "i"(4 * (R)) : "memory")
/* Y[] = X[] k. x: the first, loaded; y: the sample before, stored first. 2 cycles */
#define PI32_SCALE(n, X, Y, x, y, k) __asm__ volatile(PI32_REP \
    "%[_y] = %[_x] * %[_k] (f) #\n\t[%[_Y]++=4] = %[_y]\n\t%[_x] = [%[_X]++=4]\n\t}" \
    : [_n] "+r"(n), [_X] "+w"(X), [_Y] "+w"(Y), [_x] "+w"(x), [_y] "+w"(y) : [_k] "r"(k) : "memory")
/* From y, a value in each row of ten: each tick's value before it and its sum with it, side by side in Z. b: the first, loaded */
#define PI32_PAIRS(n, y, Z, a, b, u) __asm__ volatile(PI32_REP \
    "%[_u] = %[_a] + %[_b] (f) #\n\t[%[_Z]++=4] = %[_a]\n\t%[_a] = %[_b]\n\t%[_b] = [%[_y]++=40]\n\t[%[_Z]++=4] = %[_u]\n\t}" \
    : [_n] "+r"(n), [_y] "+w"(y), [_Z] "+w"(Z), [_a] "+w"(a), [_b] "+w"(b), [_u] "=&w"(u) : : "memory")
/* o[] += z[] g[]. 4 cycles. y, k: the first, loaded */
#define PI32_MULADD(n, o, z, g, y, k, a, t) __asm__ volatile(PI32_REP \
    "%[_t] = %[_y] * %[_k] (f) #\n\t%[_y] = [%[_z]++=4]\n\t%[_a] = [%[_o]+0]\n\t%[_a] = %[_a] + %[_t] (f) #\n\t%[_k] = [%[_g]++=4]\n\t[%[_o]++=4] = %[_a]\n\t}" \
    : [_n] "+r"(n), [_o] "+w"(o), [_z] "+w"(z), [_g] "+w"(g), [_y] "+w"(y), [_k] "+w"(k), [_a] "=&w"(a), [_t] "=&r"(t) : : "memory")
/* HALL's output and its Hadamard for the rows from Y to E, ten floats each: y[0..7] in place, left to y[8], right to y[9].
 * 88 cycles a row. a, b: y[0] and y[2], loaded */
#define PI32_HADAMARD(Y, E, a, b, c, d, e, f, g, p, q, s, t, half) __asm__ volatile(".Lmix%=:\n\t" \
    "%[_p] = %[_a] - %[_b] (f) #\n\t%[_c] = [%[_Y]+4]\n\t%[_q] = %[_a] + %[_c] (f) #\n\t%[_d] = [%[_Y]+12]\n\t" \
    "%[_a] = %[_a] - %[_c] (f) #\n\t%[_e] = [%[_Y]+20]\n\t%[_s] = %[_c] - %[_d] (f) #\n\t%[_f] = [%[_Y]+16]\n\t" \
    "%[_c] = %[_c] - %[_e] (f) #\n\t%[_g] = [%[_Y]+24]\n\t%[_t] = %[_b] + %[_d] (f)\n\t%[_d] = %[_b] - %[_d] (f)\n\t" \
    "%[_b] = %[_b] - %[_g] (f)\n\t%[_p] = %[_p] + %[_f] (f)\n\t%[_p] = %[_p] - %[_g] (f)\n\t%[_c] = %[_c] * %[_h] (f)\n\t" \
    "%[_c] = %[_p] + %[_c] (f)\n\t%[_s] = %[_s] + %[_e] (f) #\n\t[%[_Y]+32] = %[_c]\n\t%[_p] = %[_f] + %[_e] (f) #\n\t%[_c] = [%[_Y]+28]\n\t" \
    "%[_f] = %[_f] - %[_e] (f)\n\t%[_s] = %[_s] - %[_c] (f)\n\t%[_b] = %[_b] * %[_h] (f)\n\t%[_b] = %[_s] + %[_b] (f)\n\t" \
    "%[_s] = %[_g] + %[_c] (f) #\n\t[%[_Y]+36] = %[_b]\n\t%[_g] = %[_g] - %[_c] (f)\n\t" \
    "%[_b] = %[_q] + %[_t] (f)\n\t%[_q] = %[_q] - %[_t] (f)\n\t%[_t] = %[_p] + %[_s] (f)\n\t%[_p] = %[_p] - %[_s] (f)\n\t" \
    "%[_c] = %[_b] + %[_t] (f)\n\t%[_b] = %[_b] - %[_t] (f) #\n\t[%[_Y]+0] = %[_c]\n\t%[_e] = %[_q] + %[_p] (f) #\n\t[%[_Y]+16] = %[_b]\n\t" \
    "%[_c] = %[_q] - %[_p] (f) #\n\t[%[_Y]+8] = %[_e]\n\t%[_b] = %[_a] + %[_d] (f) #\n\t[%[_Y]+24] = %[_c]\n\t%[_a] = %[_a] - %[_d] (f)\n\t" \
    "%[_d] = %[_f] + %[_g] (f)\n\t%[_f] = %[_f] - %[_g] (f)\n\t%[_c] = %[_b] + %[_d] (f)\n\t%[_b] = %[_b] - %[_d] (f) #\n\t[%[_Y]+4] = %[_c]\n\t" \
    "%[_e] = %[_a] + %[_f] (f) #\n\t[%[_Y]+20] = %[_b]\n\t%[_c] = %[_a] - %[_f] (f) #\n\t%[_a] = [%[_Y]+40]\n\t" \
    "[%[_Y]+12] = %[_e]\n\t[%[_Y]+28] = %[_c]\n\t%[_b] = [%[_Y]+48]\n\t%[_Y] = %[_Y] + 40\n\tif (%[_Y] != %[_E]) goto .Lmix%=" \
    : [_Y] "+w"(Y), [_a] "+w"(a), [_b] "+w"(b), [_c] "=&w"(c), [_d] "=&w"(d), [_e] "=&w"(e), [_f] "=&w"(f), [_g] "=&w"(g), \
    [_p] "=&r"(p), [_q] "=&r"(q), [_s] "=&r"(s), [_t] "=&r"(t) : [_E] "r"(E), [_h] "r"(half) : "memory")
/* g += dg, its product with a and then with b, in turn: G[]. n pairs, 9 cycles each. p: what the pair before leaves to store */
#define PI32_GAINS(n, G, g, p, q, dg, ka, kb) __asm__ volatile(PI32_REP \
    "%[_g] = %[_g] + %[_dg] (f) #\n\t[%[_G]++=4] = %[_p]\n\t%[_q] = %[_g] * %[_ka] (f)\n\t" \
    "%[_g] = %[_g] + %[_dg] (f) #\n\t[%[_G]++=4] = %[_q]\n\t%[_p] = %[_g] * %[_kb] (f)\n\t}" \
    : [_n] "+r"(n), [_G] "+w"(G), [_g] "+r"(g), [_p] "+w"(p), [_q] "=&w"(q) : [_dg] "r"(dg), [_ka] "r"(ka), [_kb] "r"(kb) : "memory")
/* X[] = (in[1] + in[0]) k. n ticks, 6 cycles each. a: in[0], loaded; x: the tick before's, stored first */
#define PI32_HALVE(n, in, X, a, b, x, k) __asm__ volatile(PI32_REP \
    "%[_b] = [%[_in]++=4]\n\t%[_b] = %[_b] + %[_a] (f) #\n\t%[_a] = [%[_in]++=4]\n\t%[_x] = %[_b] * %[_k] (f) #\n\t[%[_X]++=4] = %[_x]\n\t}" \
    : [_n] "+r"(n), [_in] "+w"(in), [_X] "+w"(X), [_a] "+w"(a), [_b] "=&w"(b), [_x] "+w"(x) : [_k] "r"(k) : "memory")
/* One sample through n all-passes in a row, u = v - a p, v = a u + p, u kept for p: 8 cycles each. p: the first one's, loaded; P:
 * the second's place; u: what stands before the first */
#define PI32_SPRING(n, P, p, u, t, v, a) __asm__ volatile(PI32_REP \
    "%[_t] = %[_a] * %[_p] (f) #\n\t[%[_P]+-8] = %[_u]\n\t%[_u] = %[_v] - %[_t] (f)\n\t%[_t] = %[_a] * %[_u] (f)\n\t" \
    "%[_v] = %[_t] + %[_p] (f) #\n\t%[_p] = [%[_P]++=4]\n\t}" \
    : [_n] "+r"(n), [_P] "+w"(P), [_p] "+w"(p), [_u] "+w"(u), [_t] "=&r"(t), [_v] "+r"(v) : [_a] "r"(a) : "memory")
/* *w = x[t], x[t] = *w as it was. 9 cycles */
#define PI32_SWAP(n, w, X, x, v, h, f) __asm__ volatile(PI32_REP \
    "%[_v] = ftoi(%[_x]) (trunc) #\n\t%[_x] = [%[_X]+4]\n\t%[_h] = h[%[_w]+0] (s)\n\t%[_v] = sat16(%[_v]) (s)\n\t%[_f] = itof(%[_h]) #\n\th[%[_w]++=2] = %[_v]\n\t" \
    "[%[_X]++=4] = %[_f]\n\t}" \
    : [_n] "+r"(n), [_w] "+w"(w), [_X] "+w"(X), [_x] "+w"(x), [_v] "=&w"(v), [_h] "=&r"(h), [_f] "=&w"(f) : : "memory")
/* x[] = z += (x[] - z) c, then times g: 9 cycles. x: the first, loaded; y: what the sample before leaves to store at X[-1] */
#define PI32_POLE(n, X, x, t, z, y, c, g) __asm__ volatile(PI32_REP \
    "%[_t] = %[_x] - %[_z] (f) #\n\t[%[_X]+-4] = %[_y]\n\t%[_t] = %[_t] * %[_c] (f) #\n\t%[_x] = [%[_X]+4]\n\t%[_z] = %[_z] + %[_t] (f)\n\t" \
    "%[_y] = %[_z] * %[_g] (f)\n\t%[_X] = %[_X] + 4\n\t}" \
    : [_n] "+r"(n), [_X] "+w"(X), [_x] "+w"(x), [_t] "=&r"(t), [_z] "+r"(z), [_y] "+w"(y) : [_c] "r"(c), [_g] "r"(g) : "memory")
/* X[] = *q++ g: 5 cycles. h: the first, loaded */
#define PI32_READ(n, q, X, h, t, y, g) __asm__ volatile(PI32_REP \
    "%[_t] = itof(%[_h]) #\n\t[%[_X]++=4] = %[_y]\n\t%[_h] = h[%[_q]++=2] (s)\n\t%[_y] = %[_t] * %[_g] (f)\n\t}" \
    : [_n] "+r"(n), [_q] "+w"(q), [_X] "+w"(X), [_h] "+r"(h), [_t] "=&r"(t), [_y] "+w"(y) : [_g] "r"(g) : "memory")
#endif
#endif
