/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef PI32_TANHX_H
#define PI32_TANHX_H
/* fm_tanhf over a run of samples, the same operations in the same order (so the same to the bit), for the AC79's cores (pi32v2);
 * elsewhere the C these are. Include after fastmath.h. */
#ifdef __PI32V2__
/* (in RAM: from the flash a constant costs more than its sum) */
static float pi32_txk[17] __attribute__((section(".data"))) = {0.00359212803f, -0.00886323552f, 0.0218694885f, -0.0539682540f, 0.133333333f, -0.333333333f,
    2.0f * FM_LOG2E, 0.5f, 1.534580891e-04f, 1.339993158e-03f, 9.618488972e-03f, 5.550328776e-02f, 2.402264689e-01f,
    6.931472057e-01f, 2.0f, 9.0f, 0.0004f};
/* p = tanh(x); a, t, i, q are spare. N names the copy's labels; what is above 0.5 or under 0.0005 stands out of the way
 * (PI32_TX_HI) */
#define PI32_TX(N) \
    "%[a] = %[x] & 0x7FFFFFFF\n\t%[i] = %[a] >> 23\n\tifs (%[i] > 125) goto .Ltxh" N "\n\tifs (%[i] < 116) goto .Ltxt" N "\n.Ltxm" N ":\n\t" \
    "%[t] = %[x] * %[x] (f) #\n\t%[q] = [%[k]+0]\n\t%[p] = %[t] * %[q] (f) #\n\t%[q] = [%[k]+4]\n\t%[p] = %[p] + %[q] (f)\n\t" \
    "%[p] = %[p] * %[t] (f) #\n\t%[q] = [%[k]+8]\n\t%[p] = %[p] + %[q] (f)\n\t%[p] = %[p] * %[t] (f) #\n\t%[q] = [%[k]+12]\n\t" \
    "%[p] = %[p] + %[q] (f)\n\t%[p] = %[p] * %[t] (f) #\n\t%[q] = [%[k]+16]\n\t%[p] = %[p] + %[q] (f)\n\t" \
    "%[p] = %[p] * %[t] (f) #\n\t%[q] = [%[k]+20]\n\t%[p] = %[p] + %[q] (f)\n\t%[p] = %[p] * %[t] (f)\n\t" \
    "%[p] = %[p] + %[one] (f)\n\t%[p] = %[p] * %[x] (f)\n.Ltxj" N ":\n\t"
#define PI32_TX_HI(N) \
    ".Ltxt" N ":\n\t%[q] = [%[k]+64]\n\tifs (%[a] >= %[q]) goto .Ltxm" N "\n\t%[p] = %[x]\n\tgoto .Ltxj" N "\n.Ltxo" N ":\n\t%[p] = %[one]\n\tgoto .Ltxs" N "\n" \
    ".Ltxh" N ":\n\t%[q] = [%[k]+60]\n\tifs (%[a] > %[q]) goto .Ltxo" N "\n\t%[q] = [%[k]+24]\n\t" \
    "%[a] = %[a] * %[q] (f) #\n\t%[q] = [%[k]+28]\n\t%[t] = %[a] + %[q] (f)\n\t%[i] = ftoi(%[t]) (trunc)\n\t%[t] = itof(%[i])\n\t" \
    "%[a] = %[a] - %[t] (f) #\n\t%[q] = [%[k]+32]\n\t%[p] = %[a] * %[q] (f) #\n\t%[q] = [%[k]+36]\n\t%[p] = %[p] + %[q] (f)\n\t" \
    "%[p] = %[p] * %[a] (f) #\n\t%[q] = [%[k]+40]\n\t%[p] = %[p] + %[q] (f)\n\t%[p] = %[p] * %[a] (f) #\n\t%[q] = [%[k]+44]\n\t" \
    "%[p] = %[p] + %[q] (f)\n\t%[p] = %[p] * %[a] (f) #\n\t%[q] = [%[k]+48]\n\t%[p] = %[p] + %[q] (f)\n\t" \
    "%[p] = %[p] * %[a] (f) #\n\t%[q] = [%[k]+52]\n\t%[p] = %[p] + %[q] (f)\n\t%[p] = %[p] * %[a] (f)\n\t" \
    "%[p] = %[p] + %[one] (f) #\n\t%[q] = [%[k]+56]\n\t%[i] = %[i] << 23\n\t%[p] = %[p] + %[i]\n\t%[p] = %[p] + %[one] (f)\n\t" \
    "%[p] = %[q] / %[p] (f)\n\t%[p] = %[one] - %[p] (f)\n.Ltxs" N ":\n\t%[a] = %[x] & 0x80000000\n\t%[p] = %[p] | %[a]\n\t" \
    "goto .Ltxj" N "\n"
/* two samples a turn (an odd n comes in at the second) */
#define PI32_TX_LOOP(L, PRE, POST, ...) \
    int32_t m = (n + 1) >> 1, i = n & 1; \
    float v = *o, x, a, t, p, q; \
    __asm__ volatile("ifs (%[i] != 0) goto .Ltxz" L "\n.Ltxl" L ":\n\t" PRE PI32_TX(L "0") POST ".Ltxz" L ":\n\t" PRE PI32_TX(L "1") POST \
        "%[m] = %[m] + -1\n\tifs (%[m] > 0) goto .Ltxl" L "\n\tgoto .Ltxe" L "\n" PI32_TX_HI(L "0") PI32_TX_HI(L "1") ".Ltxe" L ":\n\t" \
        : [o] "+w"(o), [v] "+w"(v), [m] "+r"(m), [x] "=&r"(x), [a] "=&r"(a), [t] "=&r"(t), [p] "=&w"(p), [q] "=&w"(q), [i] "+r"(i) \
        : [k] "w"(pi32_txk), [one] "r"(1.0f), __VA_ARGS__ : "memory")
/* o[i] += d (tanh(o[i] in) out - o[i]); n > 0 */
static __attribute__((noinline)) void pi32_drive(float *o, int n, float d, float in, float out)
{
    PI32_TX_LOOP("d", "%[x] = %[v] * %[in] (f)\n\t",
        "%[p] = %[p] * %[g] (f)\n\t%[p] = %[p] - %[v] (f)\n\t%[p] = %[p] * %[d] (f)\n\t%[p] = %[v] + %[p] (f) #\n\t%[v] = [%[o]+4]\n\t"
        "[%[o]++=4] = %[p]\n", [d] "r"(d), [in] "r"(in), [g] "r"(out));
}
/* o[i] = tanh(o[i] + b) - c; n > 0 */
static __attribute__((noinline)) void pi32_tanh_bias(float *o, int n, float b, float c)
{
    PI32_TX_LOOP("b", "%[x] = %[v] + %[b] (f)\n\t", "%[p] = %[p] - %[c] (f) #\n\t%[v] = [%[o]+4]\n\t[%[o]++=4] = %[p]\n",
        [b] "r"(b), [c] "r"(c));
}
#else
static inline void pi32_drive(float *o, int n, float d, float in, float out)
{
    for (; n > 0; n--, o++)
        *o += d * (fm_tanhf(*o * in) * out - *o);
}
static inline void pi32_tanh_bias(float *o, int n, float b, float c)
{
    for (; n > 0; n--, o++)
        *o = fm_tanhf(*o + b) - c;
}
#endif
#endif
