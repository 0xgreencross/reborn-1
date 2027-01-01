/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef PI32_MIX_H
#define PI32_MIX_H
/* What the mix is made of: sums and gains over n samples, for the AC79's cores (pi32v2) in loops without a jump: 4 to 6 clocks a
 * sample where the compiler's take 13 to 20, for the jump alone is 8. Elsewhere the same in C, the same samples to the bit.
 * They may read one value past the end, never used. The place written may be one of those read, not one shifted from it. */
#include <stdint.h>
#ifdef __PI32V2__
#define PI32_PASS(n, m, BODY, ...) do { int m = (n) > 31 ? 31 : (n); (n) -= m; __asm__ volatile("rep %[m] {\n\t" BODY "}" : [m] "+r"(m), __VA_ARGS__ : "memory"); } while ((n) > 0)
#endif
/* o = x + y */
static __attribute__((noinline, unused)) void pi32_sum(float *o, const float *x, const float *y, int n)
{
#ifdef __PI32V2__
    float a = *x++, b = *y++, s;
    if (n > 0)
        PI32_PASS(n, m, "%[s] = %[a] + %[b] (f) #\n\t%[a] = [%[x]++=4]\n\t%[b] = [%[y]++=4]\n\t[%[o]++=4] = %[s]\n\t",
                  [o] "+w"(o), [x] "+w"(x), [y] "+w"(y), [a] "+w"(a), [b] "+w"(b), [s] "=&w"(s) :);
#else
    while (n-- > 0)
        *o++ = *x++ + *y++;
#endif
}
/* o = (x + y) / 2 */
static __attribute__((noinline, unused)) void pi32_mid(float *o, const float *x, const float *y, int n)
{
#ifdef __PI32V2__
    const float h = 0.5f;
    float a = *x++, b = *y++, s;
    if (n > 0)
        PI32_PASS(n, m, "%[s] = %[a] + %[b] (f) #\n\t%[a] = [%[x]++=4]\n\t%[s] = %[s] * %[h] (f) #\n\t%[b] = [%[y]++=4]\n\t[%[o]++=4] = %[s]\n\t",
                  [o] "+w"(o), [x] "+w"(x), [y] "+w"(y), [a] "+w"(a), [b] "+w"(b), [s] "=&w"(s) : [h] "r"(h));
#else
    while (n-- > 0)
        *o++ = (*x++ + *y++) * 0.5f;
#endif
}
/* d += x k */
static __attribute__((noinline, unused)) void pi32_addk(float *d, const float *x, float k, int n)
{
#ifdef __PI32V2__
    float a = *x++, b = *d, s;
    if (n > 0)
        PI32_PASS(n, m, "%[s] = %[a] * %[k] (f) #\n\t%[a] = [%[x]++=4]\n\t%[s] = %[b] + %[s] (f) #\n\t%[b] = [%[d]+4]\n\t[%[d]++=4] = %[s]\n\t",
                  [d] "+w"(d), [x] "+w"(x), [a] "+w"(a), [b] "+w"(b), [s] "=&w"(s) : [k] "r"(k));
#else
    while (n-- > 0)
        *d++ += *x++ * k;
#endif
}
/* d += x c, c on its way to t by k of what is left a sample; returns c */
static __attribute__((noinline, unused)) float pi32_addg(float *d, const float *x, float c, float t, float k, int n)
{
#ifdef __PI32V2__
    float a, b, u;
    if (n > 0)
        PI32_PASS(n, m, "%[u] = %[t] - %[c] (f) #\n\t%[a] = [%[x]++=4]\n\t%[u] = %[u] * %[k] (f) #\n\t%[b] = [%[d]+0]\n\t"
                  "%[c] = %[c] + %[u] (f)\n\t%[u] = %[a] * %[c] (f)\n\t%[b] = %[b] + %[u] (f)\n\t[%[d]++=4] = %[b]\n\t",
                  [d] "+w"(d), [x] "+w"(x), [a] "=&w"(a), [b] "=&w"(b), [u] "=&r"(u), [c] "+r"(c) : [k] "r"(k), [t] "r"(t));
#else
    while (n-- > 0) {
        c += (t - c) * k;
        *d++ += *x++ * c;
    }
#endif
    return c;
}
/* d *= c, c moving by e a sample after each */
static __attribute__((noinline, unused)) void pi32_mulr(float *d, float c, float e, int n)
{
#ifdef __PI32V2__
    float a = *d, s;
    if (n > 0)
        PI32_PASS(n, m, "%[s] = %[a] * %[c] (f) #\n\t%[a] = [%[d]+4]\n\t%[c] = %[c] + %[e] (f) #\n\t[%[d]++=4] = %[s]\n\t",
                  [d] "+w"(d), [a] "+w"(a), [s] "=&w"(s), [c] "+r"(c) : [e] "r"(e));
#else
    for (; n > 0; n--, c += e)
        *d++ *= c;
#endif
}
/* what several units use is in the FM-1's memory once: in dsp/mixer.c, which says PI32_OWNER */
#ifndef __PI32V2__
#define PI32_ONE static __attribute__((noinline, unused))
#elif defined(PI32_OWNER)
#define PI32_ONE __attribute__((noinline))
#endif
#ifndef PI32_ONE
void pi32_mulk(float *d, float k, int n);
#else
/* d *= k */
PI32_ONE void pi32_mulk(float *d, float k, int n)
{
#ifdef __PI32V2__
    float a = *d, s;
    if (n > 0)
        PI32_PASS(n, m, "%[s] = %[a] * %[k] (f) #\n\t%[a] = [%[d]+4]\n\t[%[d]++=4] = %[s]\n\t",
                  [d] "+w"(d), [a] "+w"(a), [s] "=&w"(s) : [k] "r"(k));
#else
    while (n-- > 0)
        *d++ *= k;
#endif
}
#endif
/* d *= c, c on its way to t by k of what is left a sample; returns c */
static __attribute__((noinline, unused)) float pi32_mulg(float *d, float c, float t, float k, int n)
{
#ifdef __PI32V2__
    float a, u;
    if (n > 0)
        PI32_PASS(n, m, "%[u] = %[t] - %[c] (f) #\n\t%[a] = [%[d]+0]\n\t%[u] = %[u] * %[k] (f)\n\t%[c] = %[c] + %[u] (f)\n\t"
                  "%[a] = %[a] * %[c] (f)\n\t[%[d]++=4] = %[a]\n\t",
                  [d] "+w"(d), [a] "=&w"(a), [u] "=&r"(u), [c] "+r"(c) : [k] "r"(k), [t] "r"(t));
#else
    while (n-- > 0) {
        c += (t - c) * k;
        *d++ *= c;
    }
#endif
    return c;
}
/* d += h, h, -h, -h, h ... */
static __attribute__((noinline, unused)) void pi32_hiss(float *d, float h, int n)
{
#ifdef __PI32V2__
    float a = *d, s;
    const int32_t flip = (int32_t)0x80000000;
    int pairs = n >> 1;
    if (pairs > 0)
        PI32_PASS(pairs, m, "%[s] = %[a] + %[h] (f) #\n\t%[a] = [%[d]+4]\n\t[%[d]++=4] = %[s]\n\t"
                  "%[s] = %[a] + %[h] (f) #\n\t%[a] = [%[d]+4]\n\t[%[d]++=4] = %[s]\n\t%[h] = %[h] ^ %[f]\n\t",
                  [d] "+w"(d), [a] "+w"(a), [s] "=&w"(s), [h] "+r"(h) : [f] "r"(flip));
    if (n & 1)
        *d = a + h;
#else
    int i;
    for (i = 0; i < n; i++)
        d[i] += i & 2 ? -h : h;
#endif
}
/* d = 0 */
static __attribute__((noinline, unused)) void pi32_zero(float *d, int n)
{
#ifdef __PI32V2__
    const float z = 0.0f;
    if (n > 0)
        PI32_PASS(n, m, "[%[d]++=4] = %[z]\n\t", [d] "+w"(d) : [z] "w"(z));
#else
    while (n-- > 0)
        *d++ = 0.0f;
#endif
}
/* the loudest of |x| and |y| (floats above zero compare as whole numbers) */
static __attribute__((noinline, unused)) float pi32_loudest(const float *x, const float *y, int n)
{
    union { int32_t i; float f; } p = {0};
#ifdef __PI32V2__
    int32_t a, b;
    if (n > 0)
        PI32_PASS(n, m, "%[a] = [%[x]++=4]\n\t%[b] = [%[y]++=4]\n\t%[a] = uextra(%[a], p:0, l:31)\n\t%[b] = uextra(%[b], p:0, l:31)\n\t"
                  "%[a] = smax(%[a], %[b])\n\t%[p] = smax(%[p], %[a])\n\t",
                  [x] "+w"(x), [y] "+w"(y), [a] "=&w"(a), [b] "=&w"(b), [p] "+r"(p.i) :);
#else
    for (; n > 0; n--) {                              /* (as whole numbers, as the FM-1 does: an invalid number is the loudest) */
        union { float f; int32_t i; } a, b;
        a.f = __builtin_fabsf(*x++);
        b.f = __builtin_fabsf(*y++);
        p.i = a.i > p.i ? a.i : p.i;
        p.i = b.i > p.i ? b.i : p.i;
    }
#endif
    return p.f;
}
/* o, every second place = x k as a whole number, x held between -lim and lim (x k: under 2^31 by lim) */
static __attribute__((noinline, unused)) void pi32_out(int32_t *o, const float *x, float k, float lim, int n)
{
#ifdef __PI32V2__
    const int32_t top = (int32_t)(lim * k), low = -top;
    float a = *x++;
    int32_t i;
    if (n > 0)                                        /* (what is over stays over: held as whole numbers it is the same) */
        PI32_PASS(n, m, "%[i] = %[a] * %[k] (f) #\n\t%[a] = [%[x]++=4]\n\t%[i] = ftoi(%[i]) (trunc)\n\t%[i] = smin(%[i], %[top])\n\t"
                  "%[i] = smax(%[i], %[low])\n\t[%[o]++=8] = %[i]\n\t",
                  [o] "+w"(o), [x] "+w"(x), [a] "+w"(a), [i] "=&w"(i) : [k] "r"(k), [top] "r"(top), [low] "r"(low));
#else
    for (; n > 0; n--, o += 2) {
        const float a = *x++;
        *o = (int32_t)((a > lim ? lim : a < -lim ? -lim : a) * k);
    }
#endif
}
/* o = x + y as 16 bits, 2 the most, of every second sample; n: how many come out */
static __attribute__((noinline, unused)) void pi32_scope(int16_t *o, const float *x, const float *y, int n)
{
#ifdef __PI32V2__
    const float k = 16383.5f;
    const int32_t top = 32767, low = -32767;
    float a;
    int32_t i;
    if (n > 0)
        PI32_PASS(n, m, "%[i] = [%[y]++=8]\n\t%[a] = [%[x]++=8]\n\t%[i] = %[a] + %[i] (f)\n\t%[i] = %[i] * %[k] (f)\n\t%[i] = ftoi(%[i]) (trunc)\n\t"
                  "%[i] = smin(%[i], %[top])\n\t%[i] = smax(%[i], %[low])\n\th[%[o]++=2] = %[i]\n\t",
                  [o] "+w"(o), [x] "+w"(x), [y] "+w"(y), [a] "=&w"(a), [i] "=&w"(i) : [k] "r"(k), [top] "r"(top), [low] "r"(low));
#else
    for (; n > 0; n--, x += 2, y += 2) {
        const float a = *x + *y;
        *o++ = (int16_t)((a > 2.0f ? 2.0f : a < -2.0f ? -2.0f : a) * 16383.5f);
    }
#endif
}
#endif
