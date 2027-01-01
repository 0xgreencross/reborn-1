/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef PI32_DSP_H
#define PI32_DSP_H
#include <stdint.h>
/* Instructions of the AC79's cores (pi32v2) that its compiler makes too seldom or not at all, for the loops that run for every
 * sample. No registers of the chip, no memory but what is passed in. Elsewhere (the tests, the online version) the same
 * sums in plain C: the samples are the same to the bit. */
/* Two 16 x 16 products added to two sums, with the next word loaded beside them
 * (#; the loaded word and its pointer must be in r0..r7: "w"). */
#ifdef __PI32V2__
#define PI32_MACL(s, a, cc, c) __asm__("%0 += %3.h,%3.l *|* %1.h,%1.l (ssat) #\n\t%1 = [%2++=4]" : "+r"(s), "+w"(cc), "+w"(c) : "r"(a))
#define PI32_MAC1L(s, a, cc, c) __asm__("%0 += %3.l * %1.l (ssat) #\n\t%1 = [%2++=4]" : "+r"(s), "+w"(cc), "+w"(c) : "r"(a))
#define PI32_SAT(o, v) __asm__("%0 = sat16(%1) (s)" : "=r"(o) : "r"(v))
#define PI32_HIGH(o, v) __asm__("%0 <= insert(%1, p:16, l:16)" : "+r"(o) : "r"(v))   /* v's low half as o's high one */
#else
static inline int64_t pi32_mac(int64_t s, uint32_t a, uint32_t b)
{
    const uint32_t lo = (uint32_t)s + (uint32_t)((int16_t)a * (int16_t)b);
    const uint32_t hi = (uint32_t)((uint64_t)s >> 32) + (uint32_t)((int16_t)(a >> 16) * (int16_t)(b >> 16));
    return (int64_t)((uint64_t)hi << 32 | lo);
}
#define PI32_MACL(s, a, cc, c) (s = pi32_mac(s, a, cc), cc = *c++)
#define PI32_MAC1L(s, a, cc, c) (s = (int32_t)((uint32_t)s + (uint32_t)((int16_t)(a) * (int16_t)(cc))), cc = *c++)
#define PI32_HIGH(o, v) (o = ((uint32_t)(o) & 0xffffu) | (uint32_t)(v) << 16)
#define PI32_SAT(o, v) (o = (v) > 32767 ? 32767 : (v) < -32768 ? -32768 : (v))
#endif
#ifdef __PI32V2__
/* Two samples of a linear interpolation times a gain, interleaved so that nothing waits */
#define PI32_LERP2(f, o, g, i0, i1, f1, a0, a1, b0, b1, w, step, gm) \
    __asm__ volatile( \
    "%[_i0] = %[_f] >> 8\n\t" \
    "%[_f1] = %[_f] + %[_st]\n\t" \
    "%[_i0] = %[_i0] << 1\n\t" \
    "%[_i1] = %[_f1] >> 8\n\t" \
    "%[_f] = uextra(%[_f], p:0, l:8)\n\t" \
    "%[_a0] = h[++%[_i0]=%[_w]] (s)\n\t" \
    "%[_i1] = %[_i1] << 1\n\t" \
    "%[_b0] = h[%[_i0]+2] (s)\n\t" \
    "%[_a1] = h[++%[_i1]=%[_w]] (s)\n\t" \
    "%[_b0] = %[_b0] - %[_a0]\n\t" \
    "%[_b1] = h[%[_i1]+2] (s)\n\t" \
    "%[_b0] = %[_b0] * %[_f]\n\t" \
    "%[_b1] = %[_b1] - %[_a1]\n\t" \
    "%[_f] = uextra(%[_f1], p:0, l:8)\n\t" \
    "%[_b0] = %[_b0] >>> 8\n\t" \
    "%[_b1] = %[_b1] * %[_f]\n\t" \
    "%[_a0] = %[_a0] + %[_b0]\n\t" \
    "%[_f] = %[_f1] + %[_st]\n\t" \
    "%[_b1] = %[_b1] >>> 8\n\t" \
    "%[_a0] = itof(%[_a0])\n\t" \
    "%[_a1] = %[_a1] + %[_b1]\n\t" \
    "%[_a0] = %[_a0] * %[_g] (f)\n\t" \
    "%[_a1] = itof(%[_a1])\n\t" \
    "%[_a1] = %[_a1] * %[_g] (f) #\n\t" \
    "[%[_o]++=4] = %[_a0]\n\t" \
    "%[_g] = %[_g] * %[_gm] (f) #\n\t" \
    "[%[_o]++=4] = %[_a1]" \
    : [_f] "+r"(f), [_o] "+w"(o), [_g] "+r"(g), [_i0] "=&r"(i0), [_i1] "=&r"(i1), [_f1] "=&r"(f1), \
    [_a0] "=&w"(a0), [_a1] "=&w"(a1), [_b0] "=&r"(b0), [_b1] "=&r"(b1) \
    : [_w] "r"(w), [_st] "r"(step), [_gm] "r"(gm) : "memory")
/* o[] times pre, times gl onto l[] and times gr onto r[]: m (1..31) samples, no jump, each load and store beside a sum */
#define PI32_MIX2(m, l, r, o, x, a, b, t, u, gl, gr, pre) \
    __asm__ volatile("rep %[_m] {\n\t" \
    "%[_t] = %[_x] * %[_gl] (f) #\n\t%[_a] = [%[_l]+0]\n\t" \
    "%[_u] = %[_x] * %[_gr] (f) #\n\t%[_b] = [%[_r]+0]\n\t" \
    "%[_a] = %[_a] + %[_t] (f) #\n\t%[_x] = [%[_o]++=4]\n\t" \
    "%[_b] = %[_b] + %[_u] (f) #\n\t[%[_l]++=4] = %[_a]\n\t" \
    "%[_x] = %[_x] * %[_pre] (f) #\n\t[%[_r]++=4] = %[_b]\n\t}" \
    : [_m] "+r"(m), [_l] "+w"(l), [_r] "+w"(r), [_o] "+w"(o), [_x] "+w"(x), [_a] "=&w"(a), [_b] "=&w"(b), [_t] "=&r"(t), [_u] "=&r"(u) \
    : [_gl] "r"(gl), [_gr] "r"(gr), [_pre] "r"(pre) : "memory")
/* the drums' predictor, m pairs of samples from w on, which holds their codes: q: the coefficients (rbs_lay), two words of them
 * loaded ahead; k: what both sums start from. Two sums in turn, so that neither waits for its own last product. The last eight
 * samples: h0..h3, a word each; two pairs of samples a turn, the second with h1 h2 h3 h0 for h0 h1 h2 h3, so that three moves of
 * two words are enough for both. A sum is two halves that come together at the end: they start as the coefficients' address and
 * k less that (r7, r6), one move for both. r2: w, r3, r4: the next coefficients, r5: the codes, r14: turns left */
#define PI32_TAP(s, h, c) s " += " h ".h," h ".l *|* " c ".h," c ".l (ssat) #\n\t" c " = [r7++=4]\n\t"
#define PI32_PREDICT1(h0, h1, h2, h3, gap) \
    PI32_TAP("r13_r12", h0, "r3") PI32_TAP("r11_r10", h0, "r4") PI32_TAP("r13_r12", h1, "r3") PI32_TAP("r11_r10", h1, "r4") \
    PI32_TAP("r13_r12", h2, "r3") PI32_TAP("r11_r10", h2, "r4") PI32_TAP("r13_r12", h3, "r3") PI32_TAP("r11_r10", h3, "r4") \
    "r12 = r13 + r12 #\n\tr5 = [r2+0]\n\t" \
    "r7 += -32\n\t" \
    "r12 = r12 >>> 12\n\t" \
    "r12 += r5.l * r3.h (ssat)\n\t" \
    "r10 = r11 + r10\n\t" \
    "r12 = sat16(r12) (s)\n\t" \
    "r10 += r12.l * r3.l (ssat)\n\t" \
    h0 " = r12.l (u)\n\t" \
    "r10 = r10 >>> 12\n\t" \
    "r10 += r5.h * r3.h (ssat) #\n\tr3 = [r7+-8]\n\t" \
    gap "\n\t" \
    "r10 = sat16(r10) (s)\n\t" \
    h0 " <= insert(r10, p:16, l:16)\n\t"
#define PI32_PREDICT(m, w, q, k) \
    do { \
        register uint32_t *w_ __asm__("r2") = (w); \
        register const uint32_t *c_ __asm__("r7") = (q) + 2; \
        register uint32_t k_ __asm__("r6") = (uint32_t)(k) - (uint32_t)c_; \
        register int m_ __asm__("r14") = (m); \
        __asm__ volatile("r0 = [r2+-16]\n\tr1 = [r2+-12]\n\tr8 = [r2+-8]\n\tr9 = [r2+-4]\n\tr3 = [r7+-8]\n\tr4 = [r7+-4]\n\t" \
        "r5 = r14 & 1\n\tr14 = r14 + r5\n\tr14 = r14 >> 1\n\t" \
        "r11_r10 = r7_r6\n\t" \
        "if (r5 == 0) goto .Ltxpred%=\n\t" \
        "r5 = r9\n\tr9 = r8\n\tr8 = r1\n\tr1 = r0\n\tr0 = r5\n\tr13_r12 = r7_r6\n\tgoto .Ltxodd%=\n" \
        ".Ltxpred%=:\n\tr13_r12 = r7_r6\n\t" \
        PI32_PREDICT1("r0", "r1", "r8", "r9", "r13_r12 = r7_r6") \
        "r11_r10 = r7_r6 #\n\t[r2++=4] = r0\n" \
        ".Ltxodd%=:\n\t" \
        PI32_PREDICT1("r1", "r8", "r9", "r0", "r13_r12 = r9_r8") \
        "r9_r8 = r1_r0 #\n\t[r2++=4] = r1\n\t" \
        "r1_r0 = r13_r12\n\t" \
        "r11_r10 = r7_r6\n\t" \
        "if (--r14 != 0) goto .Ltxpred%=" \
        : "+r"(w_), "+r"(c_), "+r"(k_), "+r"(m_) : : "memory", "r0", "r1", "r3", "r4", "r5", "r8", "r9", "r10", "r11", "r12", "r13"); \
    } while (0)
/* two places between two slow samples at once (dsp/rbsmp.h, rbs_slow), one from each end until they meet: thirteen pairs of products a
 * turn, each beside the load of the next tap, two sums in turn that never wait for each other */
#define PI32_SL(A, H, C) A " += %[" H "].h,%[" H "].l *|* %[" C "].h,%[" C "].l (ssat) #\n\t%[" C "] = [%[_t]++=4]\n\t"
#define PI32_SLOW2(o, q, t, ca, cb, h0, h1, h2, h3, h4, h5, h6) \
    __asm__ volatile("r12 = 8192\n\tr13 = 0\n\tr10 = 8192\n\tr11 = 0\n.Ltxslow%=:\n\t" \
    PI32_SL("r13_r12", "_h0", "_ca") PI32_SL("r11_r10", "_h1", "_cb") PI32_SL("r13_r12", "_h1", "_ca") PI32_SL("r11_r10", "_h2", "_cb") PI32_SL("r13_r12", "_h2", "_ca") PI32_SL("r11_r10", "_h3", "_cb") PI32_SL("r13_r12", "_h3", "_ca") \
    PI32_SL("r11_r10", "_h4", "_cb") PI32_SL("r13_r12", "_h4", "_ca") PI32_SL("r11_r10", "_h5", "_cb") PI32_SL("r13_r12", "_h5", "_ca") \
    "r11_r10 += %[_h6].h,%[_h6].l *|* %[_cb].h,%[_cb].l (ssat)\n\t" PI32_SL("r13_r12", "_h6", "_ca") \
    "r10 = r11 + r10 #\n\t%[_cb] = [%[_t]++=4]\n\tr12 = r13 + r12\n\tr10 = r10 >>> 14\n\tr12 = r12 >>> 14\n\tr10 = sat16(r10) (s)\n\tr12 = sat16(r12) (s)\n\t" \
    "r11 = 0\n\th[%[_q]++=-2] = r10\n\tr13 = 0\n\th[%[_o]++=2] = r12\n\tr12 = 8192\n\tr10 = 8192\n\t" \
    "if (%[_o] != %[_q]) goto .Ltxslow%=" \
    : [_o] "+w"(o), [_q] "+w"(q), [_t] "+w"(t), [_ca] "+w"(ca), [_cb] "+w"(cb) \
    : [_h0] "r"(h0), [_h1] "r"(h1), [_h2] "r"(h2), [_h3] "r"(h3), [_h4] "r"(h4), [_h5] "r"(h5), [_h6] "r"(h6) \
    : "memory", "r10", "r11", "r12", "r13")
/* m (1..31: a register that holds 32 runs a rep once) pairs of 16-bit samples, a word each, times a gain that steps after the second: 12 cycles a pair. w: the first
 * pair, loaded; s moves on (it loads one past the last, never used) */
#define PI32_GAIN2(m, s, o, w, a, b, g, gm) \
    __asm__ volatile("rep %[_m] {\n\t" \
    "%[_b] = %[_w] >>> 16\n\t" \
    "%[_a] = sextra(%[_w], p:0, l:16) #\n\t%[_w] = [%[_s]++=4]\n\t" \
    "%[_a] = itof(%[_a])\n\t" \
    "%[_a] = %[_a] * %[_g] (f)\n\t" \
    "%[_b] = itof(%[_b]) #\n\t[%[_o]++=4] = %[_a]\n\t" \
    "%[_b] = %[_b] * %[_g] (f)\n\t" \
    "%[_g] = %[_g] * %[_gm] (f) #\n\t[%[_o]++=4] = %[_b]\n\t}" \
    : [_m] "+r"(m), [_s] "+w"(s), [_o] "+w"(o), [_w] "+w"(w), [_a] "=&w"(a), [_b] "=&w"(b), [_g] "+r"(g) : [_gm] "r"(gm) : "memory")
/* y = y c + x, m (1..31) samples: 4 cycles each. y: the one before, stored first; x: loaded */
#define PI32_LEAK(m, p, o, x, y, c) \
    __asm__ volatile("rep %[_m] {\n\t" \
    "%[_y] = %[_y] * %[_c] (f) #\n\t[%[_o]++=4] = %[_y]\n\t" \
    "%[_y] = %[_y] + %[_x] (f) #\n\t%[_x] = [%[_p]++=4]\n\t}" \
    : [_m] "+r"(m), [_p] "+w"(p), [_o] "+w"(o), [_x] "+w"(x), [_y] "+w"(y) : [_c] "r"(c) : "memory")
/* o = (o + a) g, a pair of 16-bit samples: 14 cycles. w: the pair, loaded; s: the next (one past the last is loaded) */
#define PI32_ADD2(s, o, w, a, b, x, g) \
    __asm__ volatile("%[_b] = %[_w] >>> 16 #\n\t%[_x] = [%[_o]+0]\n\t" \
    "%[_a] = sextra(%[_w], p:0, l:16) #\n\t%[_w] = [%[_s]++=4]\n\t" \
    "%[_a] = itof(%[_a])\n\t" \
    "%[_a] = %[_a] + %[_x] (f) #\n\t%[_x] = [%[_o]+4]\n\t" \
    "%[_a] = %[_a] * %[_g] (f)\n\t" \
    "%[_b] = itof(%[_b]) #\n\t[%[_o]++=4] = %[_a]\n\t" \
    "%[_b] = %[_b] + %[_x] (f)\n\t" \
    "%[_b] = %[_b] * %[_g] (f)\n\t[%[_o]++=4] = %[_b]" \
    : [_s] "+w"(s), [_o] "+w"(o), [_w] "+w"(w), [_a] "=&w"(a), [_b] "=&w"(b), [_x] "=&w"(x) : [_g] "r"(g) : "memory")
/* Eight samples of a biquad (transposed form II), the same sums in the same order as in C: 19 cycles a sample. x: the
 * first, loaded; p moves on (it loads one past the last, never used) */
#define PI32_BQ1 "%[_y] = %[_x] * %[_b0] (f)\n\t%[_y] = %[_y] + %[_z1] (f)\n\t%[_z1] = %[_x] * %[_b1] (f)\n\t" \
    "%[_t] = %[_y] * %[_a1] (f) #\n\t[%[_p]++=4] = %[_y]\n\t%[_z1] = %[_z1] - %[_t] (f)\n\t%[_z1] = %[_z1] + %[_z2] (f)\n\t" \
    "%[_z2] = %[_x] * %[_b2] (f) #\n\t%[_x] = [%[_p]+0]\n\t%[_t] = %[_y] * %[_a2] (f)\n\t%[_z2] = %[_z2] - %[_t] (f)\n\t"
#define PI32_BQ8(p, x, y, t, z1, z2, b0, b1, b2, a1, a2) \
    __asm__ volatile(PI32_BQ1 PI32_BQ1 PI32_BQ1 PI32_BQ1 PI32_BQ1 PI32_BQ1 PI32_BQ1 PI32_BQ1 \
    : [_p] "+w"(p), [_x] "+w"(x), [_y] "=&w"(y), [_t] "=&r"(t), [_z1] "+r"(z1), [_z2] "+r"(z2) \
    : [_b0] "r"(b0), [_b1] "r"(b1), [_b2] "r"(b2), [_a1] "r"(a1), [_a2] "r"(a2) : "memory")
/* x[] += (y[] - x[]) * w, m (1..31) samples: 7 cycles each. d, a, b: the sample before's result and this one's two values;
 * x to load from and s to store to go on */
#define PI32_BLEND(m, x, y, s, a, b, d, t, w) \
    __asm__ volatile("rep %[_m] {\n\t" \
    "%[_t] = %[_b] - %[_a] (f) #\n\t[%[_s]++=4] = %[_d]\n\t" \
    "%[_t] = %[_t] * %[_w] (f) #\n\t%[_b] = [%[_y]++=4]\n\t" \
    "%[_d] = %[_t] + %[_a] (f) #\n\t%[_a] = [%[_x]++=4]\n\t}" \
    : [_m] "+r"(m), [_x] "+w"(x), [_y] "+w"(y), [_s] "+w"(s), [_a] "+w"(a), [_b] "+w"(b), [_d] "+w"(d), [_t] "=&r"(t) : [_w] "r"(w) : "memory")
/* The 303's ladder filter (dsp/bass303.c ladder_samples), two values a sample: 54 cycles each. C: a sample's control values
 * (step, f, k, g2: 16 bytes), the last one's step made negative, which ends the loop (no register is left to count). x: what
 * stands before X, stored first; g: the first k; p: the feedback highpass's last input, z its output */
#define PI32_LAD1(P, Q, F) \
    "%[" Q "] = %[_g] * %[_y4] (f) #\n\t%[_g] = [%[_C]+12]\n\t%[_v] = %[" Q "] - %[" P "] (f) #\n\t[%[_X]++=4] = %[_x]\n\t" \
    "%[_v] = %[_v] * %[_b0] (f) #\n\t%[_x] = [%[_X]+0]\n\t%[_z] = %[_z] * %[_a1] (f)" F "%[_z] = %[_v] + %[_z] (f)\n\t" \
    "%[_v] = %[_x] - %[_z] (f)\n\t%[_v] = %[_v] - %[_y1] (f)\n\t%[_v] = %[_v] + %[_y2] (f)\n\t%[_v] = %[_v] * %[_f] (f)\n\t" \
    "%[_v] = %[_v] + %[_v] (f)\n\t%[_y1] = %[_y1] + %[_v] (f)\n\t" \
    PI32_LAD2("_y1", "_y2") "%[_v] = %[_v] + %[_y3] (f)\n\t%[_v] = %[_v] * %[_f] (f)\n\t%[_y2] = %[_y2] + %[_v] (f)\n\t" \
    PI32_LAD2("_y2", "_y3") "%[_v] = %[_v] + %[_y4] (f)\n\t%[_v] = %[_v] * %[_f] (f)\n\t%[_y3] = %[_y3] + %[_v] (f)\n\t" \
    PI32_LAD2("_y3", "_y4") "%[_v] = %[_v] * %[_f] (f)\n\t"
#define PI32_LAD2(A, B) "%[_v] = %[" B "] + %[" B "] (f)\n\t%[_v] = %[" A "] - %[_v] (f)\n\t"
#define PI32_LADDER(C, X, x, g, f, v, p, q, z, y1, y2, y3, y4, b0, a1) __asm__ volatile(".Lmix%=:\n\t" \
    PI32_LAD1("_p", "_q", " #\n\t%[_f] = [%[_C]+4]\n\t") \
    "%[_y4] = %[_y4] + %[_v] (f)\n\t%[_x] = %[_g] * %[_y4] (f) #\n\t%[_g] = [%[_C]+8]\n\t" \
    PI32_LAD1("_q", "_p", "\n\t") \
    "%[_y4] = %[_y4] + %[_v] (f) #\n\t%[_f] = [%[_C]+0]\n\t%[_x] = %[_g] * %[_y4] (f) #\n\t%[_g] = [%[_C]+24]\n\t" \
    "%[_C] = %[_C] + 16\n\tifs (%[_f] >= 0) goto .Lmix%=" \
    : [_C] "+w"(C), [_X] "+w"(X), [_x] "+w"(x), [_g] "+w"(g), [_f] "=&w"(f), [_v] "=&r"(v), [_p] "+r"(p), [_q] "=&r"(q), [_z] "+r"(z), \
    [_y1] "+r"(y1), [_y2] "+r"(y2), [_y3] "+r"(y3), [_y4] "+r"(y4) : [_b0] "r"(b0), [_a1] "r"(a1) : "memory")
#endif
/* ns all-passes in a row: 10 clocks each, no jump */
static inline __attribute__((always_inline)) float pi32_allpass(float *a, float c, float v, int ns)
{
#ifdef __PI32V2__
    float s = *a, o, t, u;
    __asm__ volatile("rep %[ns] {\n\t%[o] = %[v] * %[c] (f)\n\t%[o] = %[o] + %[s] (f)\n\t%[t] = %[o] * %[c] (f) #\n\t%[s] = [%[a]+4]\n\t"
                     "%[u] = %[v] - %[t] (f)\n\t%[v] = %[o] #\n\t[%[a]++=4] = %[u]\n\t}"
                     : [ns] "+r"(ns), [a] "+w"(a), [s] "+w"(s), [v] "+r"(v), [o] "=&r"(o), [t] "=&r"(t), [u] "=&w"(u) : [c] "r"(c) : "memory");
#else
    int k;
    for (k = 0; k < ns; k++) { float o = c * v + a[k]; a[k] = v - c * o; v = o; }
#endif
    return v;
}
#ifdef __PI32V2__
/* u = 2^x (x: at most 0) as fm_exp2f makes it, to the bit; c: a half, d: the first of its numbers, k: where they stand (A .. D: what is
 * loaded beside its last sums, for later) */
#define PI32_EXPF(A, B, C, D) \
        "%[y] = %[x] + %[c] (f)\n\t%[i] = ftoi(%[y]) (trunc)\n\t%[u] = itof(%[i])\n\tiff (%[y] < %[u]) {\n\t%[i] = %[i] + -1\n\t%[u] = itof(%[i])\n\t}\n\t" \
        "%[x] = %[x] - %[u] (f) #\n\t%[c] = [%[k]+16]\n\t%[u] = %[d] * %[x] (f) #\n\t%[d] = [%[k]+20]\n\t%[u] = %[u] + %[c] (f) #\n\t%[c] = [%[k]+24]\n\t" \
        "%[u] = %[u] * %[x] (f)" A "\n\t%[u] = %[u] + %[d] (f) #\n\t%[d] = [%[k]+28]\n\t%[u] = %[u] * %[x] (f)\n\t%[u] = %[u] + %[c] (f) #\n\t%[c] = [%[k]+32]\n\t" \
        "%[u] = %[u] * %[x] (f)\n\t%[u] = %[u] + %[d] (f) #\n\t%[d] = [%[k]+36]\n\t%[u] = %[u] * %[x] (f)\n\t%[u] = %[u] + %[c] (f) #\n\t%[c] = [%[" B "]\n\t" \
        "%[u] = %[u] * %[x] (f)\n\t" C "%[u] = %[u] + %[d] (f) #\n\t%[d] = [%[" D "]\n\t%[x] = %[i] << 23\n\t%[u] = %[u] + %[x]\n\tifs (%[i] < -126) {\n\t%[u] = 0\n\t}\n\t"
#endif
#endif
