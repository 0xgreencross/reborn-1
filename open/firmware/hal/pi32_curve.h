/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef PI32_CURVE_H
#define PI32_CURVE_H
#include "pi32_dsp.h"
#include "pi32_mix.h"
/* Loops of the effects and the channel strip for the AC79's cores (pi32v2): the chip's float unit kept busy, each load and
 * store beside a sum (#). Elsewhere the same sums in C, the same samples to the bit. They may read two values past the
 * end, never used. The curves: dsp/curve.h, which goes before this. */
/* The strip's DRIVE: x (1 - d) + d out tanh(x in / 16), the tanh by ce_qtanh's table: 9 sums a sample */
static inline __attribute__((unused)) float shape_1(float v, float in, float od, float w)
{
    return ce_qtanh(v * in) * od + v * w;
}
#ifdef __PI32V2__
/* o[i] = log2(x[i]) by ce_qlog2's table. Two at a time, each begun while the one before it ends: with an odd n one more is written */
#ifndef PI32_ONE
void pi32_log2(float *o, const float *x, int n, const float *tb);
#else
PI32_ONE void pi32_log2(float *o, const float *x, int n, const float *tb)
{
    float h = 1.0f, h2 = 1.0f, u, u2, c;
    uint32_t b = *(const uint32_t *)(const void *)x, p, e, e2;
    x++;
    n = (n + 1) >> 1;
#define PI32_LGIN(h, e) "%[p] = uextra(%[b], p:19, l:4)\n\t%[" h "] <= insert(%[b], p:0, l:23)\n\t%[p] = %[p] << 4\n\t%[" e "] = %[b] >> 23\n\t%[p] = %[p] + %[tb]\n\t"
#define PI32_LG1(u, h, e, u2, h2, e2, S) \
        "%[" u "] = %[" u "] * %[" h "] (f) #\n\t%[c] = [%[p]+4]\n\t%[" e "] = %[" e "] + -127\n\t%[" u "] = %[" u "] + %[c] (f) #\n\t%[c] = [%[p]+0]\n\t" \
        "%[" e "] = itof(%[" e "])\n\t%[" u "] = %[" u "] * %[" h "] (f)" S "\n\t" PI32_LGIN(h2, e2) "%[" u "] = %[" u "] + %[c] (f)\n\t" \
        "%[" u "] = %[" u "] + %[" e "] (f) #\n\t%[b] = [%[x]++=4]\n\t%[" u2 "] = [%[p]+8]\n\t"
    __asm__ volatile(PI32_LGIN("h", "e") "%[b] = [%[x]++=4]\n\tnop\n\t%[u] = [%[p]+8]\n"
        ".Ltxlg%=l:\n\t" PI32_LG1("u", "h", "e", "u2", "h2", "e2", "") "%[n] = %[n] + -1\n\t"
        PI32_LG1("u2", "h2", "e2", "u", "h", "e", " #\n\t[%[o]++=4] = %[u]") "[%[o]++=4] = %[u2]\n\tif (%[n] != 0) goto .Ltxlg%=l"
        : [n] "+r"(n), [o] "+w"(o), [x] "+w"(x), [p] "=&w"(p), [u] "=&w"(u), [u2] "=&w"(u2), [b] "+w"(b), [c] "=&w"(c), [h] "+&r"(h), [h2] "+&r"(h2),
          [e] "=&r"(e), [e2] "=&r"(e2)
        : [tb] "r"(tb) : "memory");
}
#endif
/* o[i] = the louder of |l| and |r| (at least 2^-126); returns the loudest as bits (floats above zero compare as whole numbers) */
static __attribute__((noinline)) int32_t pi32_peak2(float *o, const float *l, const float *r, int n)
{
    int32_t any = 0, a, b;
    const int32_t lo = 0x00800000;
    while (n > 0) {
        int m = n > 30 ? 30 : n;
        n -= m;
        __asm__ volatile("rep %[m] {\n\t%[a] = [%[l]++=4]\n\t%[b] = [%[r]++=4]\n\t%[a] = uextra(%[a], p:0, l:31)\n\t%[b] = uextra(%[b], p:0, l:31)\n\t"
            "%[a] = smax(%[a], %[b])\n\t%[any] = smax(%[any], %[a])\n\t%[a] = smax(%[a], %[lo])\n\t[%[o]++=4] = %[a]\n\t}"
            : [m] "+r"(m), [l] "+w"(l), [r] "+w"(r), [o] "+w"(o), [a] "=&w"(a), [b] "=&w"(b), [any] "+r"(any) : [lo] "r"(lo) : "memory");
    }
    return any;
}
/* l and r times g[] */
static __attribute__((noinline, unused)) void pi32_mul2(float *l, float *r, const float *g, int n)
{
    while (n > 0) {
        float a, b, q, t;
        int m = n > 30 ? 30 : n;
        n -= m;
        a = *l;
        q = *g++;
        __asm__ volatile("rep %[m] {\n\t%[t] = %[a] * %[q] (f) #\n\t%[b] = [%[r]+0]\n\t%[a] = [%[l]+4]\n\t%[b] = %[b] * %[q] (f) #\n\t%[q] = [%[g]++=4]\n\t"
            "[%[l]++=4] = %[t]\n\t[%[r]++=4] = %[b]\n\t}"
            : [m] "+r"(m), [l] "+w"(l), [r] "+w"(r), [g] "+w"(g), [a] "+w"(a), [b] "=&w"(b), [q] "+w"(q), [t] "=&w"(t) : : "memory");
        g--;
    }
}
/* l times g[] */
static __attribute__((noinline, unused)) void pi32_mul1(float *l, const float *g, int n)
{
    while (n > 0) {
        float a = *l, q, t;
        int m = n > 30 ? 30 : n;
        n -= m;
        __asm__ volatile("rep %[m] {\n\t%[q] = [%[g]++=4]\n\tnop\n\t%[t] = %[a] * %[q] (f) #\n\t%[a] = [%[l]+4]\n\t[%[l]++=4] = %[t]\n\t}"
            : [m] "+r"(m), [l] "+w"(l), [g] "+w"(g), [a] "+w"(a), [q] "=&w"(q), [t] "=&w"(t) : : "memory");
    }
}
/* a 2:1 compressor's gain, for q[] = log2 of the level, in place: towards (q A - B), or 0, in steps of 1 / (C0 - C1 d) of the
 * way d up (d at most lim), of rel down; the gain follows its own small steps (e^2s = 1 - 2 s + 2 s^2) */
static __attribute__((noinline, unused)) float pi32_comp21(float *q, int n, const float *k, float *w, float g)
{
    const float A = k[0], B = k[1], rel = k[2], C0 = k[3], C1 = k[4], lim = k[5], one = 1.0f;
    const int32_t z = 0;
    float gr = *w, t = *q, d, s;
#define PI32_FOLLOW1(ST) "%[t] = %[t] * %[A] (f)" ST "%[t] = %[t] - %[B] (f)\n\t%[t] = smax(%[t], %[z])\n\t%[d] = %[t] - %[gr] (f)\n\t" \
        "%[s] = %[d] * %[rel] (f)\n\tifs (%[d] > 0) {\n\t%[s] = smin(%[d], %[lim])\n\t%[s] = %[s] * %[C1] (f)\n\t%[s] = %[C0] - %[s] (f)\n\t" \
        "%[s] = %[d] / %[s] (f)\n\t}\n\t%[gr] = %[gr] + %[s] (f)\n\t%[d] = %[one] - %[s] (f)\n\t%[d] = %[d] * %[s] (f)\n\t" \
        "%[d] = %[d] * %[g] (f) #\n\t%[t] = [%[q]+4]\n\t%[g] = %[g] - %[d] (f)\n\t%[g] = %[g] - %[d] (f)\n\t"
    int m = n >> 1;
    for (; m; m--)
        __asm__ volatile(PI32_FOLLOW1("\n\t") PI32_FOLLOW1(" #\n\t[%[q]++=4] = %[g]\n\t") "[%[q]++=4] = %[g]\n\t"
            : [q] "+w"(q), [g] "+w"(g), [gr] "+r"(gr), [t] "+w"(t), [d] "=&r"(d), [s] "=&r"(s)
            : [A] "r"(A), [B] "r"(B), [rel] "r"(rel), [C0] "r"(C0), [C1] "r"(C1), [lim] "r"(lim), [one] "r"(one), [z] "r"(z) : "memory");
    if (n & 1) {
        t = t * A - B;
        d = (t > 0.0f ? t : 0.0f) - gr;
        s = d > 0.0f ? d / (C0 - (d < lim ? d : lim) * C1) : d * rel;
        gr += s;
        d = (1.0f - s) * s * g;
        g -= d;
        g -= d;
        *q = g;
    }
    *w = gr;
    return g;
}
/* x += d (tanh(x in / 16) out - x) by ce_tanh's table */
static __attribute__((noinline, unused)) void pi32_shape(float *x, int n, float d, float in, float out, const float *tb)
{
    const int32_t top = CE_QN;
    const float w = 1.0f - d, od = out * d;
    if (n & 1) {
        *x = shape_1(*x, in, od, w);
        x++;
    }
    n >>= 1;
    if (n) {
        float v = *x++, v2 = *x, a, a2, u, u2, c;             /* (x: the second of two from here on) */
        int32_t p, s;
        /* one sample, and the next one's row found meanwhile: S goes beside the next one's size */
#define PI32_SHAPE(v, a, u, v2, a2, u2, S, V) \
        "%[" u "] = %[" u "] * %[" a "] (f) #\n\t%[c] = [%[p]+4]\n\t%[" a2 "] = uextra(%[" v2 "], p:0, l:31)\n\t" \
        "%[" u "] = %[" u "] + %[c] (f) #\n\t%[c] = [%[p]+0]\n\t%[" a2 "] = %[" a2 "] * %[in] (f)" S "\n\t" \
        "%[" u "] = %[" u "] * %[" a "] (f)\n\t%[" u "] = %[" u "] + %[c] (f)\n\t%[p] = ftoi(%[" a2 "]) (trunc)\n\t" \
        "%[s] = %[" v "] & 0x80000000\n\t%[p] = smin(%[p], %[top])\n\t%[" u "] = %[" u "] | %[s]\n\t%[p] = %[p] << 4\n\t" \
        "%[p] = %[p] + %[tb]\n\t%[s] = %[" v "] * %[w] (f)\n\t%[" u "] = %[" u "] * %[od] (f) #\n\t%[" v "] = [%[x]+" V "]\n\t" \
        "%[" u "] = %[" u "] + %[s] (f) #\n\t%[" u2 "] = [%[p]+8]\n\t"
        __asm__ volatile(
            "%[a] = uextra(%[v], p:0, l:31)\n\t%[a] = %[a] * %[in] (f)\n\t%[p] = ftoi(%[a]) (trunc)\n\t%[p] = smin(%[p], %[top])\n\t"
            "%[p] = %[p] << 4\n\t%[p] = %[p] + %[tb]\n\t%[u] = [%[p]+8]\n"
            ".Ltxsh%=l:\n\t" PI32_SHAPE("v", "a", "u", "v2", "a2", "u2", "", "4") "%[n] = %[n] + -1\n\t"
            PI32_SHAPE("v2", "a2", "u2", "v", "a", "u", " #\n\t[%[x]+-4] = %[u]", "8") "[%[x]++=8] = %[u2]\n\tif (%[n] != 0) goto .Ltxsh%=l"
            : [x] "+w"(x), [n] "+r"(n), [v] "+w"(v), [v2] "+w"(v2), [a] "=&r"(a), [a2] "=&r"(a2), [u] "=&w"(u), [u2] "=&w"(u2), [c] "=&w"(c),
              [p] "=&w"(p), [s] "=&r"(s)
            : [od] "r"(od), [w] "r"(w), [in] "r"(in), [tb] "r"(tb), [top] "r"(top) : "memory");
    }
}
/* the bus compressor's own loop (mixer.c, bus_run): e[]: the louder side of its side chain; the gain comes back there. w: its two
 * charges, what it is held at, the most. The numbers it needs come out of k beside the sums.
 * pi32_busg: the same while what it is held at glides: that lies behind e[], PI32_BUSG further */
#define PI32_BUSG 32
#define PI32_BUS(HV) \
    __asm__ volatile(".Ltxbu%=l:\n\t" HV \
        "%[x] = %[v] * %[c] (f) #\n\t%[c] = [%[k]+8]\n\t%[x] = %[x] * %[d] (f) #\n\t%[d] = [%[k]+12]\n\t" \
        PI32_EXPF(" #\n\t%[y] = [%[e]+0]", "k]+40", "%[y] = %[y] * %[c] (f) #\n\t%[c] = [%[k]+44]\n\t", "k]+48") \
        "%[y] = %[y] * %[u] (f)\n\t%[y] = %[y] * %[c] (f) #\n\t%[c] = [%[k]+52]\n\t%[y] = %[y] - %[d] (f) #\n\t%[d] = [%[k]+56]\n\t%[y] = %[y] - %[v] (f)\n\t" \
        "%[y] = fmax(%[y], %[z])\n\t%[y] = %[y] * %[c] (f) #\n\t%[c] = [%[k]+60]\n\t%[u] = %[v] * %[d] (f) #\n\t%[d] = [%[q]+0]\n\t" \
        "%[x] = %[v1] * %[c] (f) #\n\t%[c] = [%[q]+4]\n\t%[x] = %[y] - %[x] (f)\n\t%[y] = %[y] - %[u] (f)\n\t%[x] = %[x] - %[u] (f)\n\t" \
        "%[y] = %[y] * %[d] (f) #\n\t%[d] = [%[q]+8]\n\t%[u] = %[v2] * %[c] (f) #\n\t%[c] = [%[k]+8]\n\t%[v1] = %[v1] + %[x] (f)\n\t%[y] = %[y] - %[u] (f)\n\t" \
        "%[v1] = fmax(%[v1], %[z])\n\t%[v2] = %[v2] + %[y] (f)\n\t%[v2] = fmax(%[v2], %[z])\n\t%[v] = %[v1] + %[v2] (f)\n\t%[x] = fmax(%[v], %[hv])\n\t" \
        "%[pk] = fmax(%[x], %[pk])\n\t%[x] = %[x] * %[d] (f) #\n\t%[d] = [%[k]+12]\n\t" \
        PI32_EXPF("", "q]+12", "", "q]+16") \
        "%[u] = %[u] * %[c] (f) #\n\t%[c] = [%[q]+20]\n\t%[u] = %[u] * %[d] (f) #\n\t%[d] = [%[k]+4]\n\t%[u] = %[u] + %[c] (f) #\n\t%[c] = [%[k]+0]\n\t" \
        "%[n] = %[n] + -1\n\t[%[e]++=4] = %[u]\n\tif (%[n] != 0) goto .Ltxbu%=l" \
        : [e] "+w"(e), [n] "+r"(n), [v] "+r"(v), [v1] "+r"(v1), [v2] "+r"(v2), [pk] "+r"(pk), [hv] "+r"(hv), [x] "=&r"(x), [u] "=&r"(u), [y] "=&w"(y), [i] "=&r"(i), [c] "+w"(c), [d] "+w"(d) \
        : [k] "w"(k), [q] "w"(k + 16), [z] "r"(z) : "memory")
static __attribute__((noinline, unused)) void pi32_bus(float *e, int n, const float *k, float *w)
{
    float v1 = w[0], v2 = w[1], hv = w[2], pk = w[3], v = v1 + v2, x, u, y, c = k[0], d = k[1];
    const float z = 0.0f;
    int32_t i;
    PI32_BUS("");
    w[0] = v1;
    w[1] = v2;
    w[3] = pk;
}
static __attribute__((noinline, unused)) void pi32_busg(float *e, int n, const float *k, float *w)
{
    float v1 = w[0], v2 = w[1], hv = w[2], pk = w[3], v = v1 + v2, x, u, y, c = k[0], d = k[1];
    const float z = 0.0f;
    int32_t i;
    PI32_BUS("%[hv] = [%[e]+128]\n\t");
    w[0] = v1;
    w[1] = v2;
    w[3] = pk;
}
#else
static void pi32_log2(float *o, const float *x, int n, const float *tb)
{
    (void)tb;
    while (n-- > 0)
        *o++ = ce_qlog2(*x++);
}
static int32_t pi32_peak2(float *o, const float *l, const float *r, int n)
{
    int32_t any = 0;
    for (; n > 0; n--, l++, r++, o++) {
        fm_bits_t a, b;
        a.f = *l;
        b.f = *r;
        a.i &= 0x7FFFFFFF;
        b.i &= 0x7FFFFFFF;
        a.i = a.i > b.i ? a.i : b.i;
        any = any > a.i ? any : a.i;
        a.i = a.i > 0x00800000 ? a.i : 0x00800000;
        *o = a.f;
    }
    return any;
}
static __attribute__((unused)) void pi32_mul2(float *l, float *r, const float *g, int n)
{
    for (; n > 0; n--, g++) {
        *l++ *= *g;
        *r++ *= *g;
    }
}
static __attribute__((unused)) void pi32_mul1(float *l, const float *g, int n)
{
    while (n-- > 0)
        *l++ *= *g++;
}
static __attribute__((unused)) float pi32_comp21(float *q, int n, const float *k, float *w, float g)
{
    float gr = *w;
    for (; n > 0; n--) {
        float t = *q * k[0] - k[1], d, s;
        d = (t > 0.0f ? t : 0.0f) - gr;
        s = d > 0.0f ? d / (k[3] - (d < k[5] ? d : k[5]) * k[4]) : d * k[2];
        gr += s;
        d = (1.0f - s) * s * g;
        g -= d;
        g -= d;
        *q++ = g;
    }
    *w = gr;
    return g;
}
#define PI32_BUSG 32
static __attribute__((unused)) void pi32_bus(float *e, int n, const float *k, float *w)
{
    float v1 = w[0], v2 = w[1], v = v1 + v2;
    for (; n > 0; n--) {
        float y = *e * k[10] * fm_exp2f(k[0] * v * k[1]) * k[11] - k[12], u, m;
        y = fm_maxf(y - v, 0.0f) * k[13];
        u = v * k[14];
        v1 = fm_maxf(v1 + (y - v1 * k[15] - u), 0.0f);
        v2 = fm_maxf(v2 + ((y - u) * k[16] - v2 * k[17]), 0.0f);
        v = v1 + v2;
        m = fm_maxf(v, w[2]);
        w[3] = fm_maxf(m, w[3]);
        *e++ = fm_exp2f(m * k[18]) * k[19] * k[20] + k[21];
    }
    w[0] = v1;
    w[1] = v2;
}
static __attribute__((unused)) void pi32_busg(float *e, int n, const float *k, float *w)
{
    float v1 = w[0], v2 = w[1], v = v1 + v2;
    for (; n > 0; n--) {
        float y = *e * k[10] * fm_exp2f(k[0] * v * k[1]) * k[11] - k[12], u, m;
        y = fm_maxf(y - v, 0.0f) * k[13];
        u = v * k[14];
        v1 = fm_maxf(v1 + (y - v1 * k[15] - u), 0.0f);
        v2 = fm_maxf(v2 + ((y - u) * k[16] - v2 * k[17]), 0.0f);
        v = v1 + v2;
        m = fm_maxf(v, e[PI32_BUSG]);
        w[3] = fm_maxf(m, w[3]);
        *e++ = fm_exp2f(m * k[18]) * k[19] * k[20] + k[21];
    }
    w[0] = v1;
    w[1] = v2;
}
static __attribute__((unused)) void pi32_shape(float *x, int n, float d, float in, float out, const float *tb)
{
    const float w = 1.0f - d, od = out * d;
    (void)tb;
    for (; n > 0; n--, x++)
        *x = shape_1(*x, in, od, w);
}
#endif
#endif
