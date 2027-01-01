/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef PI32_TANH_H
#define PI32_TANH_H
/* o[i] = tanh(o[i] * c1 / SCALE) * c2 by the drums' table (drum909_dsp.h d9_shape_run, whose sums in C these are, to the
 * bit) for the AC79's cores (pi32v2). n > 0. It reads one past the end, never used. */
#ifdef __PI32V2__
#define PI32_TANH1(S, V) \
    "%[v] = %[v] * %[c1] (f)" S "\n\t" \
    "%[a] = %[v] & 0x7FFFFFFF\n\t" \
    "%[a] = smin(%[a], %[lim])\n\t" \
    "%[i] = ftoi(%[a]) (trunc)\n\t" \
    "%[t] = itof(%[i])\n\t" \
    "%[p] = [%[tab]+%[i]<<2]\n\t" \
    "%[q] = [%[tab4]+%[i]<<2]\n\t" \
    "%[t] = %[a] - %[t] (f)\n\t" \
    "%[q] = %[q] - %[p] (f)\n\t" \
    "%[v] = %[v] & 0x80000000\n\t" \
    "%[q] = %[q] * %[t] (f)\n\t" \
    "%[p] = %[p] + %[q] (f)\n\t" \
    "ifs (%[a] >= %[lim]) {\n\t" \
    "%[p] = 0x3F800000\n\t" \
    "}\n\t" \
    "%[p] = %[p] | %[v]\n\t" \
    "%[p] = %[p] * %[c2] (f) #\n\t" \
    "%[v] = [%[o]+" V "]\n\t"
static __attribute__((noinline)) void pi32_tanh(float *o, int n, const float *tab, float c1, float c2)
{
    const float lim = (float)X0X_TANH_N;
    float v = *o, a, t, p, q;
    int32_t i;
#define PI32_TANH_ASM(x) __asm__ volatile(x \
            : [o] "+w"(o), [v] "+w"(v), [a] "=&r"(a), [t] "=&r"(t), [p] "=&w"(p), [q] "=&r"(q), [i] "=&r"(i) \
            : [c1] "r"(c1), [c2] "r"(c2), [lim] "r"(lim), [tab] "r"(tab), [tab4] "r"(tab + 1) \
            : "memory")
    if (n & 1)
        PI32_TANH_ASM(PI32_TANH1("", "4") "[%[o]++=4] = %[p]");
    for (n >>= 1; n > 0; n--)
        PI32_TANH_ASM(PI32_TANH1("", "4") PI32_TANH1(" #\n\t[%[o]++=4] = %[p]", "4") "[%[o]++=4] = %[p]");
}
#endif
#endif
