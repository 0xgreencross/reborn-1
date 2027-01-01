/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef PI32_MASTER_H
#define PI32_MASTER_H
/* The master's loops for the AC79's cores (pi32v2), while no knob of it glides: the compressor in passes (its level; how far down;
 * that as a gain; the gain, in steps of four samples) and the filter. Elsewhere the same in C, the same samples to the bit. n: a
 * multiple of 4; they may read one value past the end, never used. dsp/fastmath.h goes before this */
#include <stdint.h>
#include "pi32_dsp.h"
/* the mean square of the louder side, at half: ms = ad ms + bd max(l^2, r^2); each fourth of them, the first on, to o. Returns the last */
static __attribute__((noinline)) float pi32_ms(float *o, const float *l, const float *r, int n, float ms, float ad, float bd)
{
#ifdef __PI32V2__
    float a = *l, b = *r, t, u;
    __asm__ volatile(".Ltxml%=l:\n\t"
        "%[t] = %[a] * %[a] (f) #\n\t%[a] = [%[l]+4]\n\t%[u] = %[b] * %[b] (f) #\n\t%[b] = [%[r]+4]\n\t%[t] = fmax(%[t], %[u])\n\t%[t] = %[t] * %[bd] (f)\n\t%[ms] = %[ms] * %[ad] (f)\n\t%[ms] = %[ms] + %[t] (f)\n\t"
        "%[t] = %[a] * %[a] (f) #\n\t%[a] = [%[l]+8]\n\t%[u] = %[b] * %[b] (f) #\n\t%[b] = [%[r]+8]\n\t%[t] = fmax(%[t], %[u])\n\t%[t] = %[t] * %[bd] (f) #\n\t[%[o]++=4] = %[ms]\n\t%[ms] = %[ms] * %[ad] (f)\n\t%[ms] = %[ms] + %[t] (f)\n\t"
        "%[t] = %[a] * %[a] (f) #\n\t%[a] = [%[l]+12]\n\t%[u] = %[b] * %[b] (f) #\n\t%[b] = [%[r]+12]\n\t%[t] = fmax(%[t], %[u])\n\t%[t] = %[t] * %[bd] (f)\n\t%[ms] = %[ms] * %[ad] (f)\n\t%[ms] = %[ms] + %[t] (f)\n\t"
        "%[t] = %[a] * %[a] (f) #\n\t%[a] = [%[l]+16]\n\t%[u] = %[b] * %[b] (f) #\n\t%[b] = [%[r]+16]\n\t%[t] = fmax(%[t], %[u])\n\t%[t] = %[t] * %[bd] (f)\n\t%[ms] = %[ms] * %[ad] (f)\n\t%[ms] = %[ms] + %[t] (f)\n\t"
        "%[l] = %[l] + 16\n\t%[r] = %[r] + 16\n\t%[n] = %[n] + -4\n\tif (%[n] != 0) goto .Ltxml%=l"
        : [l] "+w"(l), [r] "+w"(r), [o] "+w"(o), [n] "+r"(n), [a] "+w"(a), [b] "+w"(b), [t] "=&r"(t), [u] "=&r"(u), [ms] "+w"(ms)
        : [ad] "r"(ad), [bd] "r"(bd) : "memory");
    return ms;
#else
    int i;
    for (i = 0; i < n; i++) {
        ms = ad * ms + bd * fm_maxf(l[i] * l[i], r[i] * r[i]);
        if (!(i & 3))
            *o++ = ms;
    }
    return ms;
#endif
}
/* p[]: for each four samples what the curve asks for, dB; there comes how far down it is at the first of them. k: 1 - aa, 1 - ar (attack and
 * release); w: the reduction, PUMP's, what it is held at, the most */
static __attribute__((noinline)) void pi32_down(float *p, int n, const float *k, float aa, float ar, float *s)
{
#ifdef __PI32V2__
    float gr = s[0], pump = s[1], pk = s[3], w, x, y, a, b, t;
    const float hd = s[2];
    __asm__ volatile(".Ltxmg%=l:\n\t%[y] = [%[k]+4]\n\t%[w] = [%[p]+0]\n\t%[x] = [%[k]+0]\n\t%[y] = %[w] * %[y] (f)\n\t%[x] = %[w] * %[x] (f)\n\t"
        "%[a] = %[ar]\n\t%[b] = %[y]\n\tiff (%[gr] < %[w]) {\n\t%[a] = %[aa]\n\t%[b] = %[x]\n\t}\n\t%[gr] = %[gr] * %[a] (f)\n\t%[pump] = %[pump] * %[ar] (f)\n\t%[gr] = %[gr] + %[b] (f)\n\t%[t] = %[gr] + %[pump] (f)\n\t%[t] = fmax(%[t], %[hd])\n\t%[pk] = fmax(%[pk], %[t])\n\t[%[p]++=4] = %[t]\n\t"
        "%[a] = %[ar]\n\t%[b] = %[y]\n\tiff (%[gr] < %[w]) {\n\t%[a] = %[aa]\n\t%[b] = %[x]\n\t}\n\t%[gr] = %[gr] * %[a] (f)\n\t%[pump] = %[pump] * %[ar] (f)\n\t%[gr] = %[gr] + %[b] (f)\n\t%[t] = %[gr] + %[pump] (f)\n\t%[t] = fmax(%[t], %[hd])\n\t%[pk] = fmax(%[pk], %[t])\n\t"
        "%[a] = %[ar]\n\t%[b] = %[y]\n\tiff (%[gr] < %[w]) {\n\t%[a] = %[aa]\n\t%[b] = %[x]\n\t}\n\t%[gr] = %[gr] * %[a] (f)\n\t%[pump] = %[pump] * %[ar] (f)\n\t%[gr] = %[gr] + %[b] (f)\n\t%[t] = %[gr] + %[pump] (f)\n\t%[t] = fmax(%[t], %[hd])\n\t%[pk] = fmax(%[pk], %[t])\n\t"
        "%[a] = %[ar]\n\t%[b] = %[y]\n\tiff (%[gr] < %[w]) {\n\t%[a] = %[aa]\n\t%[b] = %[x]\n\t}\n\t%[gr] = %[gr] * %[a] (f)\n\t%[pump] = %[pump] * %[ar] (f)\n\t%[gr] = %[gr] + %[b] (f)\n\t%[t] = %[gr] + %[pump] (f)\n\t%[t] = fmax(%[t], %[hd])\n\t%[pk] = fmax(%[pk], %[t])\n\t"
        "%[n] = %[n] + -4\n\tif (%[n] != 0) goto .Ltxmg%=l"
        : [p] "+w"(p), [n] "+r"(n), [gr] "+r"(gr), [pump] "+r"(pump), [pk] "+r"(pk), [w] "=&w"(w), [x] "=&w"(x), [y] "=&w"(y), [a] "=&r"(a), [b] "=&r"(b), [t] "=&w"(t)
        : [k] "w"(k), [hd] "r"(hd), [aa] "r"(aa), [ar] "r"(ar) : "memory");
    s[0] = gr;
    s[1] = pump;
    s[3] = pk;
#else
    float gr = s[0], pump = s[1], pk = s[3];
    int i;
    for (; n > 0; n -= 4) {
        const float w = *p;
        for (i = 0; i < 4; i++) {
            float t;
            gr = w > gr ? aa * gr + k[0] * w : ar * gr + k[1] * w;
            pump = ar * pump;
            t = fm_maxf(gr + pump, s[2]);
            pk = fm_maxf(t, pk);
            if (!i)
                *p++ = t;
        }
    }
    s[0] = gr;
    s[1] = pump;
    s[3] = pk;
#endif
}
/* p[] = 10^(-p[] / 20) mk, for each four samples; k: fm_exp2f's numbers behind a half and three it leaves alone */
static __attribute__((noinline)) void pi32_undb(float *p, int n, const float *k, float mk)
{
#ifdef __PI32V2__
    const float nk = -0.166096405f;
    float x = *p, u, y, c = k[2], d = k[3];
    int32_t i;
    __asm__ volatile(".Ltxme%=l:\n\t%[x] = %[x] * %[nk] (f)\n\t"
        PI32_EXPF("", "k]+8", "", "k]+12")
        "%[u] = %[u] * %[mk] (f)\n\t%[n] = %[n] + -4\n\t[%[p]++=4] = %[u]\n\t%[x] = [%[p]+0]\n\tif (%[n] != 0) goto .Ltxme%=l"
        : [p] "+w"(p), [n] "+r"(n), [x] "+w"(x), [u] "=&r"(u), [y] "=&r"(y), [i] "=&r"(i), [c] "+w"(c), [d] "+w"(d)
        : [k] "w"(k), [mk] "r"(mk), [nk] "r"(nk) : "memory");
#else
    (void)k;
    for (; n > 0; n -= 4, p++)
        *p = mk * fm_exp2f(-*p * 0.166096405f);
#endif
}
/* both sides through the gain, gl, on its way to the next of p[] in four steps; mix: how much of them. Returns the gain, *st: its last step */
static __attribute__((noinline)) float pi32_ride(float *l, float *r, const float *p, int n, float gl, float mix, float *st)
{
#ifdef __PI32V2__
    const float q = 0.25f;
    float gs, s, t, a, b;
    __asm__ volatile(".Ltxma%=l:\n\t%[gs] = [%[p]++=4]\n\t%[n] = %[n] + -4\n\t%[gs] = %[gs] - %[gl] (f)\n\t%[gs] = %[gs] * %[q] (f)\n\t"
        "%[gl] = %[gl] + %[gs] (f) #\n\t%[s] = [%[l]+0]\n\t%[t] = [%[r]+0]\n\t%[a] = %[s] * %[gl] (f)\n\t%[a] = %[a] - %[s] (f)\n\t%[b] = %[t] * %[gl] (f)\n\t%[a] = %[a] * %[mix] (f)\n\t%[b] = %[b] - %[t] (f)\n\t%[a] = %[a] + %[s] (f)\n\t%[b] = %[b] * %[mix] (f) #\n\t[%[l]+0] = %[a]\n\t"
        "%[gl] = %[gl] + %[gs] (f) #\n\t%[s] = [%[l]+4]\n\t%[b] = %[b] + %[t] (f) #\n\t%[t] = [%[r]+4]\n\t%[a] = %[s] * %[gl] (f) #\n\t[%[r]+0] = %[b]\n\t%[a] = %[a] - %[s] (f)\n\t%[b] = %[t] * %[gl] (f)\n\t%[a] = %[a] * %[mix] (f)\n\t%[b] = %[b] - %[t] (f)\n\t%[a] = %[a] + %[s] (f)\n\t%[b] = %[b] * %[mix] (f) #\n\t[%[l]+4] = %[a]\n\t"
        "%[gl] = %[gl] + %[gs] (f) #\n\t%[s] = [%[l]+8]\n\t%[b] = %[b] + %[t] (f) #\n\t%[t] = [%[r]+8]\n\t%[a] = %[s] * %[gl] (f) #\n\t[%[r]+4] = %[b]\n\t%[a] = %[a] - %[s] (f)\n\t%[b] = %[t] * %[gl] (f)\n\t%[a] = %[a] * %[mix] (f)\n\t%[b] = %[b] - %[t] (f)\n\t%[a] = %[a] + %[s] (f)\n\t%[b] = %[b] * %[mix] (f) #\n\t[%[l]+8] = %[a]\n\t"
        "%[gl] = %[gl] + %[gs] (f) #\n\t%[s] = [%[l]+12]\n\t%[b] = %[b] + %[t] (f) #\n\t%[t] = [%[r]+12]\n\t%[a] = %[s] * %[gl] (f) #\n\t[%[r]+8] = %[b]\n\t%[a] = %[a] - %[s] (f)\n\t%[b] = %[t] * %[gl] (f)\n\t%[a] = %[a] * %[mix] (f)\n\t%[b] = %[b] - %[t] (f)\n\t%[a] = %[a] + %[s] (f)\n\t%[b] = %[b] * %[mix] (f) #\n\t[%[l]+12] = %[a]\n\t"
        "%[l] = %[l] + 16\n\t%[b] = %[b] + %[t] (f)\n\t[%[r]+12] = %[b]\n\t%[r] = %[r] + 16\n\tif (%[n] != 0) goto .Ltxma%=l"
        : [p] "+w"(p), [n] "+r"(n), [l] "+w"(l), [r] "+w"(r), [gl] "+r"(gl), [gs] "=&w"(gs), [s] "=&w"(s), [t] "=&w"(t), [a] "=&w"(a), [b] "=&w"(b)
        : [mix] "r"(mix), [q] "r"(q) : "memory");
    *st = gs;
    return gl;
#else
    int i;
    for (; n > 0; n -= 4) {
        const float gs = (*p++ - gl) * 0.25f;
        for (i = 0; i < 4; i++, l++, r++) {
            gl += gs;
            *l = *l + (*l * gl - *l) * mix;
            *r = *r + (*r * gl - *r) * mix;
        }
        *st = gs;
    }
    return gl;
#endif
}
/* the filter on one side, its cutoff at rest: hp 0 the low-pass, else the high-pass. z: its two places */
static __attribute__((noinline)) void pi32_svf(float *x, int n, float g, float a1, float k, int hp, float *z)
{
    const float ga = g * a1;
    float z1 = z[0], z2 = z[1];
#ifdef __PI32V2__
    float s = *x, t, v, u;
    if (hp)
        __asm__ volatile(".Ltxmf%=h:\n\t"
        "%[t] = %[s] - %[z2] (f)\n\t%[v] = %[z1] * %[a1] (f)\n\t%[t] = %[t] * %[ga] (f)\n\t%[t] = %[t] + %[v] (f)\n\t%[v] = %[t] * %[g] (f)\n\t%[u] = %[t] + %[t] (f)\n\t%[v] = %[v] + %[z2] (f)\n\t%[z1] = %[u] - %[z1] (f)\n\t%[u] = %[v] + %[v] (f)\n\t%[t] = %[t] * %[k] (f)\n\t%[z2] = %[u] - %[z2] (f)\n\t%[t] = %[s] - %[t] (f)\n\t%[t] = %[t] - %[v] (f) #\n\t%[s] = [%[x]+4]\n\t[%[x]+0] = %[t]\n\t"
        "%[t] = %[s] - %[z2] (f)\n\t%[v] = %[z1] * %[a1] (f)\n\t%[t] = %[t] * %[ga] (f)\n\t%[t] = %[t] + %[v] (f)\n\t%[v] = %[t] * %[g] (f)\n\t%[u] = %[t] + %[t] (f)\n\t%[v] = %[v] + %[z2] (f)\n\t%[z1] = %[u] - %[z1] (f)\n\t%[u] = %[v] + %[v] (f)\n\t%[t] = %[t] * %[k] (f)\n\t%[z2] = %[u] - %[z2] (f)\n\t%[t] = %[s] - %[t] (f)\n\t%[t] = %[t] - %[v] (f) #\n\t%[s] = [%[x]+8]\n\t[%[x]+4] = %[t]\n\t"
        "%[x] = %[x] + 8\n\t%[n] = %[n] + -2\n\tif (%[n] != 0) goto .Ltxmf%=h"
            : [x] "+w"(x), [n] "+r"(n), [s] "+w"(s), [z1] "+r"(z1), [z2] "+r"(z2), [t] "=&w"(t), [v] "=&w"(v), [u] "=&r"(u)
            : [ga] "r"(ga), [a1] "r"(a1), [g] "r"(g), [k] "r"(k) : "memory");
    else
        __asm__ volatile(".Ltxmf%=l:\n\t"
        "%[t] = %[s] - %[z2] (f)\n\t%[v] = %[z1] * %[a1] (f)\n\t%[t] = %[t] * %[ga] (f)\n\t%[t] = %[t] + %[v] (f)\n\t%[v] = %[t] * %[g] (f)\n\t%[u] = %[t] + %[t] (f)\n\t%[v] = %[v] + %[z2] (f)\n\t%[z1] = %[u] - %[z1] (f) #\n\t%[s] = [%[x]+4]\n\t%[u] = %[v] + %[v] (f) #\n\t[%[x]+0] = %[v]\n\t%[z2] = %[u] - %[z2] (f)\n\t"
        "%[t] = %[s] - %[z2] (f)\n\t%[v] = %[z1] * %[a1] (f)\n\t%[t] = %[t] * %[ga] (f)\n\t%[t] = %[t] + %[v] (f)\n\t%[v] = %[t] * %[g] (f)\n\t%[u] = %[t] + %[t] (f)\n\t%[v] = %[v] + %[z2] (f)\n\t%[z1] = %[u] - %[z1] (f) #\n\t%[s] = [%[x]+8]\n\t%[u] = %[v] + %[v] (f) #\n\t[%[x]+4] = %[v]\n\t%[z2] = %[u] - %[z2] (f)\n\t"
        "%[x] = %[x] + 8\n\t%[n] = %[n] + -2\n\tif (%[n] != 0) goto .Ltxmf%=l"
            : [x] "+w"(x), [n] "+r"(n), [s] "+w"(s), [z1] "+r"(z1), [z2] "+r"(z2), [t] "=&w"(t), [v] "=&w"(v), [u] "=&r"(u)
            : [ga] "r"(ga), [a1] "r"(a1), [g] "r"(g) : "memory");
#else
    for (; n > 0; n--, x++) {
        const float v1 = a1 * z1 + ga * (*x - z2), v2 = z2 + g * v1;
        z1 = 2.0f * v1 - z1;
        z2 = 2.0f * v2 - z2;
        *x = hp ? *x - k * v1 - v2 : v2;
    }
#endif
    z[0] = fm_flush(z1);
    z[1] = fm_flush(z2);
}
/* the limiter's loops. p[] = the louder of |x| and |y|; returns the most */
static __attribute__((noinline)) float pi32_abs2(float *p, const float *x, const float *y, int n)
{
#ifdef __PI32V2__
    int32_t any = 0, a, b;
    union { int32_t i; float f; } o;
    while (n > 0) {
        int m = n > 30 ? 30 : n;
        n -= m;
        __asm__ volatile("rep %[m] {\n\t%[a] = [%[x]++=4]\n\t%[b] = [%[y]++=4]\n\t%[a] = uextra(%[a], p:0, l:31)\n\t%[b] = uextra(%[b], p:0, l:31)\n\t"
            "%[a] = smax(%[a], %[b])\n\t%[any] = smax(%[any], %[a])\n\t[%[p]++=4] = %[a]\n\t}"
            : [m] "+r"(m), [x] "+w"(x), [y] "+w"(y), [p] "+w"(p), [a] "=&w"(a), [b] "=&w"(b), [any] "+r"(any) : : "memory");
    }
    o.i = any;
    return o.f;
#else
    float any = 0.0f;
    for (; n > 0; n--) {
        const float a = fm_fabsf(*x++), b = fm_fabsf(*y++);
        *p = b > a ? b : a;
        any = fm_maxf(any, *p++);
    }
    return any;
#endif
}
/* x[] through the line d[]: what comes out of it, times g[]; returns its loudest */
static __attribute__((noinline)) float pi32_line(float *x, float *d, const float *g, int n)
{
#ifdef __PI32V2__
    int32_t any = 0, t;
    union { int32_t i; float f; } o;
    float a = *d, q = *g++, s;
    while (n > 0) {
        int m = n > 30 ? 30 : n;
        n -= m;
        __asm__ volatile("rep %[m] {\n\t%[s] = [%[x]+0]\n\t%[t] = %[a] * %[q] (f) #\n\t%[a] = [%[d]+4]\n\t[%[d]++=4] = %[s]\n\t%[q] = [%[g]++=4]\n\t"
            "[%[x]++=4] = %[t]\n\t%[t] = uextra(%[t], p:0, l:31)\n\t%[any] = smax(%[any], %[t])\n\t}"
            : [m] "+r"(m), [x] "+w"(x), [d] "+w"(d), [g] "+w"(g), [a] "+w"(a), [q] "+w"(q), [s] "=&w"(s), [t] "=&w"(t), [any] "+r"(any) : : "memory");
    }
    o.i = any;
    return o.f;
#else
    float any = 0.0f;
    for (; n > 0; n--, d++) {
        const float a = *d * *g++;
        *d = *x;
        *x++ = a;
        any = fm_maxf(any, fm_fabsf(a));
    }
    return any;
#endif
}
#endif
