/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef PI32_FXCOMP_H
#define PI32_FXCOMP_H
/* fm_log2f and fm_exp2f over a run of samples, their own operations in their order (so the same to the bit), for the AC79's
 * cores (pi32v2); elsewhere the C these are. Include after fastmath.h. n > 0. They may read one value past the end, never used. */
#ifdef __PI32V2__
static float pi32_fxk[10] __attribute__((section(".data"))) = {4.115337810e-01f, 5.770866525e-01f, 9.617966483e-01f, 2.885390082e+00f,
    1.534580891e-04f, 1.339993158e-03f, 9.618488972e-03f, 5.550328776e-02f, 2.402264689e-01f, 6.931472057e-01f};
/* o[i] = fm_log2f(x[i]); x > 0 */
static __attribute__((noinline)) void pi32_fxlog2(float *o, const float *x, int n)
{
    const float *k = pi32_fxk;
    float b = *x++, m, t, u, p, q;
    int32_t e;
    do {
        __asm__ volatile(
            "%[e] = uextra(%[b], p:23, l:8)\n\t%[m] = uextra(%[b], p:0, l:23)\n\t%[m] = %[m] | %[one]\n\t%[e] = %[e] + -127\n\t"
            "ifs (%[m] > %[lim]) {\n\t%[m] = %[m] - %[ex]\n\t%[e] = %[e] + 1\n\t}\n\t"
            "%[t] = %[m] - %[one] (f)\n\t%[u] = %[m] + %[one] (f)\n\t%[t] = %[t] / %[u] (f)\n\t%[e] = itof(%[e])\n\t"
            "%[u] = %[t] * %[t] (f) #\n\t%[b] = [%[x]++=4]\n\t%[p] = %[u] * %[c0] (f) #\n\t%[q] = [%[k]+0]\n\t"
            "%[p] = %[p] + %[q] (f)\n\t%[p] = %[p] * %[u] (f) #\n\t%[q] = [%[k]+4]\n\t%[p] = %[p] + %[q] (f)\n\t"
            "%[p] = %[p] * %[u] (f) #\n\t%[q] = [%[k]+8]\n\t%[p] = %[p] + %[q] (f)\n\t%[p] = %[p] * %[u] (f) #\n\t%[q] = [%[k]+12]\n\t"
            "%[p] = %[p] + %[q] (f)\n\t%[p] = %[p] * %[t] (f)\n\t%[p] = %[e] + %[p] (f)\n\t[%[o]++=4] = %[p]"
            : [o] "+w"(o), [x] "+w"(x), [b] "+w"(b), [m] "=&r"(m), [t] "=&r"(t), [u] "=&r"(u), [p] "=&w"(p), [q] "=&w"(q), [e] "=&r"(e)
            : [k] "w"(k), [one] "r"(1.0f), [lim] "r"(1.41421356f), [ex] "r"(0x00800000), [c0] "r"(3.428278367e-01f) : "memory");
    } while (--n);
}
/* l[i] and r[i] times fm_exp2f(x[i]), then times v; -126 < x < 126 */
static __attribute__((noinline)) void pi32_fxgain(float *l, float *r, const float *x, int n, float v)
{
    const float *k = pi32_fxk;
    float a, t, u, p, q;
    int32_t i;
    do {
        __asm__ volatile(
            "%[a] = [%[x]++=4]\n\t%[u] = %[a] + %[half] (f)\n\t%[i] = ftoi(%[u]) (trunc)\n\t%[t] = itof(%[i])\n\t"
            "iff (%[t] > %[u]) {\n\t%[t] = %[t] - %[one] (f)\n\t%[i] = %[i] + -1\n\t}\n\t"
            "%[t] = %[a] - %[t] (f) #\n\t%[q] = [%[k]+16]\n\t%[p] = %[t] * %[q] (f) #\n\t%[q] = [%[k]+20]\n\t%[p] = %[p] + %[q] (f)\n\t"
            "%[p] = %[p] * %[t] (f) #\n\t%[q] = [%[k]+24]\n\t%[p] = %[p] + %[q] (f)\n\t%[p] = %[p] * %[t] (f) #\n\t%[q] = [%[k]+28]\n\t"
            "%[p] = %[p] + %[q] (f)\n\t%[p] = %[p] * %[t] (f) #\n\t%[q] = [%[k]+32]\n\t%[p] = %[p] + %[q] (f)\n\t"
            "%[p] = %[p] * %[t] (f) #\n\t%[q] = [%[k]+36]\n\t%[p] = %[p] + %[q] (f)\n\t%[p] = %[p] * %[t] (f) #\n\t%[q] = [%[l]+0]\n\t"
            "%[p] = %[p] + %[one] (f) #\n\t%[a] = [%[r]+0]\n\t%[i] = %[i] << 23\n\t%[p] = %[p] + %[i]\n\t"
            "%[q] = %[q] * %[p] (f)\n\t%[a] = %[a] * %[p] (f)\n\t%[q] = %[q] * %[v] (f)\n\t%[a] = %[a] * %[v] (f) #\n\t[%[l]++=4] = %[q]\n\t[%[r]++=4] = %[a]"
            : [l] "+w"(l), [r] "+w"(r), [x] "+w"(x), [a] "=&w"(a), [t] "=&r"(t), [u] "=&r"(u), [p] "=&r"(p), [q] "=&w"(q), [i] "=&r"(i)
            : [k] "w"(k), [one] "r"(1.0f), [half] "r"(0.5f), [v] "r"(v) : "memory");
    } while (--n);
}
/* the comp's ear: o[i] = d, the louder of |l| and |r| where that is over the last d, else the last d times rel; *top: the most of
 * them. Returns the last. No d is below zero, and such floats compare as whole numbers */
#define PI32_FXD(D, E) \
    E " = " D " * %[rel] (f) #\n\t%[a] = [%[l]++=4]\n\t%[b] = [%[r]++=4]\n\t%[a] = uextra(%[a], p:0, l:31)\n\t%[b] = uextra(%[b], p:0, l:31)\n\t" \
    "%[a] = smax(%[a], %[b])\n\tifs (%[a] > " D ") {\n\t" E " = %[a]\n\t}\n\t[%[o]++=4] = " E "\n\t%[m] = smax(%[m], " E ")\n\t"
static __attribute__((noinline)) float pi32_fxdet(float *o, const float *l, const float *r, int n, float d, float rel, float *top)
{
    int32_t a, b, m = 0;
    float e;
#define PI32_FXD_ASM(x) __asm__ volatile(x : [o] "+w"(o), [l] "+w"(l), [r] "+w"(r), [d] "+w"(d), [e] "=&w"(e), [a] "=&w"(a), [b] "=&w"(b), [m] "+r"(m) \
            : [rel] "r"(rel) : "memory")
    if (n & 1) {
        PI32_FXD_ASM(PI32_FXD("%[d]", "%[e]"));
        d = e;
    }
    for (n >>= 1; n > 0; n--)
        PI32_FXD_ASM(PI32_FXD("%[d]", "%[e]") PI32_FXD("%[e]", "%[d]"));
    {
        fm_bits_t t;
        t.i = m;
        *top = t.f;
    }
    return d;
}
#else
static inline float pi32_fxdet(float *o, const float *l, const float *r, int n, float d, float rel, float *top)
{
    float m = 0.0f;
    for (; n > 0; n--) {
        const float a = fm_fabsf(*l++), b = fm_fabsf(*r++), c = a > b ? a : b;
        d = c > d ? c : d * rel;
        *o++ = d;
        m = d > m ? d : m;
    }
    *top = m;
    return d;
}
static inline void pi32_fxlog2(float *o, const float *x, int n)
{
    while (n-- > 0)
        *o++ = fm_log2f(*x++);
}
static inline void pi32_fxgain(float *l, float *r, const float *x, int n, float v)
{
    for (; n > 0; n--) {
        const float g = fm_exp2f(*x++);
        *l = *l * g * v;
        *r = *r * g * v;
        l++;
        r++;
    }
}
#endif
#endif
