/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef PI32_PASS_H
#define PI32_PASS_H
/* What the insert effects share, in passes over up to 64 samples for the AC79's cores (pi32v2): a level follower, a
 * compressor's knee, decibels to a gain, the tanh of dsp/curve.h, and what puts them on the sound. Each has all it needs in
 * registers, and the loads and stores go beside the sums (#). Elsewhere the C these are: the same operations in the same
 * order, the same to the bit. They may read one value past the end, never used. Include after curve.h. n > 0. */
#ifdef __PI32V2__
/* o[i] = e, which follows x[i] with ka up, kr down; returns the highest as bits (for x[] and e never below zero) */
static __attribute__((noinline)) int32_t pi32_follow(float *o, const float *x, int n, float *ep, float ka, float kr)
{
    const uint32_t a = *(const uint32_t *)(const void *)&ka, b = a ^ *(const uint32_t *)(const void *)&kr;
    float e = *ep, v, d = *x - e;
    int32_t most = 0, s;
    e += d * (d > 0.0f ? ka : kr);
    v = x[1];
    x += 2;
    n--;
    while (n > 0) {
        int m = n > 31 ? 31 : n;
        n -= m;
        __asm__ volatile("rep %[m] {\n\t%[d] = %[v] - %[e] (f) #\n\t%[v] = [%[x]++=4]\n\t%[y] = smax(%[y], %[e])\n\t%[s] = %[d] >>> 31\n\t%[s] = %[s] & %[b]\n\t%[s] = %[s] ^ %[a]\n\t"
            "%[d] = %[d] * %[s] (f) #\n\t[%[o]++=4] = %[e]\n\t%[e] = %[e] + %[d] (f)\n\t}"
            : [m] "+r"(m), [o] "+w"(o), [x] "+w"(x), [v] "+w"(v), [e] "+w"(e), [d] "=&r"(d), [s] "=&r"(s), [y] "+r"(most) : [a] "r"(a), [b] "r"(b) : "memory");
    }
    *o = *ep = e;
    s = *(const int32_t *)(const void *)ep;
    return most > s ? most : s;
}
/* o[i] = x[i] k */
static __attribute__((noinline)) void pi32_scale(float *o, const float *x, int n, float k)
{
    float v = x[1], z = *x * k;
    x += 2;
    n--;
    while (n > 0) {
        int m = n > 31 ? 31 : n;
        n -= m;
        __asm__ volatile("rep %[m] {\n\t[%[o]++=4] = %[z]\n\t%[z] = %[v] * %[k] (f) #\n\t%[v] = [%[x]++=4]\n\t}"
            : [m] "+r"(m), [o] "+w"(o), [x] "+w"(x), [v] "+w"(v), [z] "+w"(z) : [k] "r"(k) : "memory");
    }
    *o = z;
}
/* o[i] = what a compressor takes from a level of x[i] octaves (log2), in dB: 0 or less. k: {6.0205999, thr, -slope, knee / 2, -knee / 2, 2 knee}.
 * Two at a time: with an odd n one more is written */
static __attribute__((noinline)) void pi32_knee(float *o, const float *x, int n, const float *k)
{
    float v = *x++, t, u, r;
    __asm__ volatile(".Ltxkn%=l:\n\t"
        "%[t] = %[v] * %[k0] (f) #\n\t"
        "%[v] = [%[x]++=4]\n\t"
        "%[t] = %[t] - %[k1] (f)\n\t"
        "%[r] = %[t] * %[k2] (f)\n\t"
        "iff (%[t] < %[k3]) goto .Ltxkn%=u\n\t"
        ".Ltxkn%=s:\n\t[%[o]++=4] = %[r]\n\t"
        "%[t] = %[v] * %[k0] (f) #\n\t"
        "%[v] = [%[x]++=4]\n\t"
        "%[t] = %[t] - %[k1] (f)\n\t"
        "%[r] = %[t] * %[k2] (f)\n\t"
        "iff (%[t] < %[k3]) goto .Ltxkn%=v\n\t"
        ".Ltxkn%=t:\n\t%[n] = %[n] + -2\n\t[%[o]++=4] = %[r]\n\tifs (%[n] > 0) goto .Ltxkn%=l\n\tgoto .Ltxkn%=e\n"
        ".Ltxkn%=u:\n\t%[u] = [%[k]+16]\n\t%[r] = 0\n\tiff (%[t] <= %[u]) goto .Ltxkn%=s\n\t%[t] = %[t] + %[k3] (f)\n\t%[r] = %[k2] * %[t] (f) #\n\t%[u] = [%[k]+20]\n\t%[r] = %[r] * %[t] (f)\n\t%[r] = %[r] / %[u] (f)\n\tgoto .Ltxkn%=s\n"
        ".Ltxkn%=v:\n\t%[u] = [%[k]+16]\n\t%[r] = 0\n\tiff (%[t] <= %[u]) goto .Ltxkn%=t\n\t%[t] = %[t] + %[k3] (f)\n\t%[r] = %[k2] * %[t] (f) #\n\t%[u] = [%[k]+20]\n\t%[r] = %[r] * %[t] (f)\n\t%[r] = %[r] / %[u] (f)\n\tgoto .Ltxkn%=t\n.Ltxkn%=e:\n\t"
        : [n] "+r"(n), [o] "+w"(o), [x] "+w"(x), [v] "+w"(v), [t] "=&r"(t), [u] "=&w"(u), [r] "=&w"(r)
        : [k] "w"(k), [k0] "r"(k[0]), [k1] "r"(k[1]), [k2] "r"(k[2]), [k3] "r"(k[3]) : "memory");
}
/* o[i] = 2^(x[i] c) m, by ce_qexp2's table, for x[i] c <= 0. Two at a time, each begun while the one before it ends: with an odd
 * n one more is written */
static __attribute__((noinline)) void pi32_exp2(float *o, const float *x, int n, float k, float m, const float *tb)
{
    float b = *x++, u, u2, c, t, f, f2;
    int32_t i, p, e;
    k *= 16.0f;
    n = (n + 1) >> 1;
#define PI32_EX1(u, f, u2, f2, S) \
        "%[" u "] = %[" u "] * %[" f "] (f) #\n\t%[c] = [%[p]+4]\n\t%[t] = %[b] * %[k] (f)\n\t%[" u "] = %[" u "] + %[c] (f) #\n\t%[c] = [%[p]+0]\n\t" \
        "%[i] = ftoi(%[t]) (trunc)\n\t%[" u "] = %[" u "] * %[" f "] (f)" S "\n\t%[i] = %[i] + -1\n\t%[p] = %[i] & 15\n\t%[p] = %[p] << 4\n\t%[p] = %[p] + %[tb]\n\t" \
        "%[" u "] = %[" u "] + %[c] (f) #\n\t%[b] = [%[x]++=4]\n\t%[" f2 "] = itof(%[i])\n\t%[" u "] = %[" u "] + %[e]\n\t" \
        "%[e] = %[i] >>> 4\n\t%[" f2 "] = %[t] - %[" f2 "] (f) #\n\t%[" u2 "] = [%[p]+8]\n\t%[e] = %[e] << 23\n\t%[" u "] = %[" u "] * %[m] (f)\n\t"
    __asm__ volatile("%[t] = %[b] * %[k] (f)\n\t%[i] = ftoi(%[t]) (trunc)\n\t%[i] = %[i] + -1\n\t%[p] = %[i] & 15\n\t%[p] = %[p] << 4\n\t%[p] = %[p] + %[tb]\n\t"
        "%[f] = itof(%[i])\n\t%[e] = %[i] >>> 4\n\t%[f] = %[t] - %[f] (f)\n\t%[b] = [%[x]++=4]\n\t%[e] = %[e] << 23\n\t%[u] = [%[p]+8]\n"
        ".Ltxex%=l:\n\t" PI32_EX1("u", "f", "u2", "f2", "")
        PI32_EX1("u2", "f2", "u", "f", " #\n\t[%[o]++=4] = %[u]") "%[n] = %[n] + -1\n\t[%[o]++=4] = %[u2]\n\tif (%[n] != 0) goto .Ltxex%=l"
        : [n] "+r"(n), [o] "+w"(o), [x] "+w"(x), [p] "=&w"(p), [u] "=&w"(u), [u2] "=&w"(u2), [b] "+w"(b), [c] "=&w"(c), [t] "=&r"(t), [f] "=&r"(f), [f2] "=&r"(f2),
          [i] "=&r"(i), [e] "=&r"(e)
        : [k] "r"(k), [m] "r"(m), [tb] "r"(tb) : "memory");
}
/* x[i] += (x[i] g[i] - x[i]) w */
static __attribute__((noinline)) void pi32_put_gain(float *x, const float *g, int n, float w)
{
    float v = x[1], q = g[1], y, z = *x + (*x * *g - *x) * w, *o = x;
    x += 2;
    g += 2;
    n--;
    while (n > 0) {
        int m = n > 31 ? 31 : n;
        n -= m;
        __asm__ volatile("rep %[m] {\n\t%[y] = %[v] * %[q] (f) #\n\t%[q] = [%[g]++=4]\n\t%[y] = %[y] - %[v] (f) #\n\t[%[o]++=4] = %[z]\n\t%[y] = %[y] * %[w] (f)\n\t"
            "%[z] = %[v] + %[y] (f) #\n\t%[v] = [%[x]++=4]\n\t}"
            : [m] "+r"(m), [o] "+w"(o), [x] "+w"(x), [g] "+w"(g), [v] "+w"(v), [q] "+w"(q), [y] "=&w"(y), [z] "+w"(z) : [w] "r"(w) : "memory");
    }
    *o = z;
}
/* y[i] = tanh(y[i] / 16) by ce_qtanh's table. Two at a time, each begun while the one before it ends: with an odd n one more is written */
static __attribute__((noinline)) void pi32_ctanh(float *y, int n, const float *tb)
{
    float b = *y, u, u2, c, a, a2, *o = y++;
    int32_t p, s, s2;
    n = (n + 1) >> 1;
#define PI32_CT1(u, a, s, u2, a2, s2, S) \
        "%[" u "] = %[" u "] * %[" a "] (f) #\n\t%[c] = [%[p]+4]\n\t%[" a2 "] = uextra(%[b], p:0, l:31)\n\t%[" u "] = %[" u "] + %[c] (f) #\n\t%[c] = [%[p]+0]\n\t" \
        "%[p] = ftoi(%[" a2 "]) (trunc)\n\t%[" s2 "] = %[b] & 0x80000000\n\t%[p] = smin(%[p], %[top])\n\t%[" u "] = %[" u "] * %[" a "] (f)" S "\n\t" \
        "%[p] = %[p] << 4\n\t%[p] = %[p] + %[tb]\n\t%[" u "] = %[" u "] + %[c] (f) #\n\t%[b] = [%[x]++=4]\n\t%[" u "] = %[" u "] | %[" s "]\n\t%[" u2 "] = [%[p]+8]\n\t"
    __asm__ volatile("%[a] = uextra(%[b], p:0, l:31)\n\t%[p] = ftoi(%[a]) (trunc)\n\t%[s] = %[b] & 0x80000000\n\t%[p] = smin(%[p], %[top])\n\t"
        "%[b] = [%[x]++=4]\n\t%[p] = %[p] << 4\n\t%[p] = %[p] + %[tb]\n\t%[u] = [%[p]+8]\n"
        ".Ltxct%=l:\n\t" PI32_CT1("u", "a", "s", "u2", "a2", "s2", "") "%[n] = %[n] + -1\n\t"
        PI32_CT1("u2", "a2", "s2", "u", "a", "s", " #\n\t[%[o]++=4] = %[u]") "[%[o]++=4] = %[u2]\n\tif (%[n] != 0) goto .Ltxct%=l"
        : [n] "+r"(n), [o] "+w"(o), [x] "+w"(y), [p] "=&w"(p), [u] "=&w"(u), [u2] "=&w"(u2), [b] "+w"(b), [c] "=&w"(c), [a] "=&r"(a), [a2] "=&r"(a2), [s] "=&r"(s), [s2] "=&r"(s2)
        : [top] "r"(CE_QN), [tb] "r"(tb) : "memory");
}
/* y[i] = x[i] g[i] k + b */
static __attribute__((noinline)) void pi32_arg(float *y, const float *x, const float *g, int n, float k, float b)
{
    float v = x[1], q = g[1], t, z = *x * *g * k + b;
    x += 2;
    g += 2;
    n--;
    while (n > 0) {
        int m = n > 31 ? 31 : n;
        n -= m;
        __asm__ volatile("rep %[m] {\n\t%[t] = %[v] * %[q] (f) #\n\t%[v] = [%[x]++=4]\n\t%[t] = %[t] * %[k] (f) #\n\t%[q] = [%[g]++=4]\n\t"
            "%[z] = %[t] + %[b] (f) #\n\t[%[y]++=4] = %[z]\n\t}"
            : [m] "+r"(m), [y] "+w"(y), [x] "+w"(x), [g] "+w"(g), [v] "+w"(v), [q] "+w"(q), [z] "+w"(z), [t] "=&r"(t) : [k] "r"(k), [b] "r"(b) : "memory");
    }
    *y = z;
}
/* x[i] += ((y[i] - b) k - x[i]) w */
static __attribute__((noinline)) void pi32_put(float *x, const float *y, int n, float b, float k, float w)
{
    float v = x[1], q = y[1], t, z = *x + ((*y - b) * k - *x) * w, *o = x;
    x += 2;
    y += 2;
    n--;
    while (n > 0) {
        int m = n > 31 ? 31 : n;
        n -= m;
        __asm__ volatile("rep %[m] {\n\t%[t] = %[q] - %[b] (f) #\n\t%[q] = [%[y]++=4]\n\t%[t] = %[t] * %[k] (f) #\n\t[%[o]++=4] = %[z]\n\t%[t] = %[t] - %[v] (f)\n\t"
            "%[t] = %[t] * %[w] (f)\n\t%[z] = %[v] + %[t] (f) #\n\t%[v] = [%[x]++=4]\n\t}"
            : [m] "+r"(m), [o] "+w"(o), [x] "+w"(x), [y] "+w"(y), [v] "+w"(v), [q] "+w"(q), [t] "=&w"(t), [z] "+w"(z) : [b] "r"(b), [k] "r"(k), [w] "r"(w) : "memory");
    }
    *o = z;
}
/* o[i] = x[i] k + b */
static __attribute__((noinline)) void pi32_lin(float *o, const float *x, int n, float k, float b)
{
    float v = x[1], z = *x * k + b, t;
    x += 2;
    n--;
    while (n > 0) {
        int m = n > 31 ? 31 : n;
        n -= m;
        __asm__ volatile("rep %[m] {\n\t"
            "%[t] = %[v] * %[k] (f) #\n\t"
            "%[v] = [%[x]++=4]\n\t"
            "%[z] = %[t] + %[b] (f) #\n\t"
            "[%[o]++=4] = %[z]\n\t"
            "}"
            : [m] "+r"(m), [o] "+w"(o), [x] "+w"(x), [v] "+w"(v), [z] "+w"(z), [t] "=&r"(t) : [k] "r"(k), [b] "r"(b) : "memory");
    }
    *o = z;
}
/* o[i] = s, which follows x[i] by k (one pole, low-pass) */
static __attribute__((noinline)) void pi32_lp(float *o, const float *x, int n, float *s, float k)
{
    float v = x[1], e = *s, d;
    e += (*x - e) * k;
    x += 2;
    n--;
    while (n > 0) {
        int m = n > 31 ? 31 : n;
        n -= m;
        __asm__ volatile("rep %[m] {\n\t"
            "%[d] = %[v] - %[e] (f) #\n\t"
            "%[v] = [%[x]++=4]\n\t"
            "%[d] = %[d] * %[k] (f) #\n\t"
            "[%[o]++=4] = %[e]\n\t"
            "%[e] = %[e] + %[d] (f)\n\t"
            "}"
            : [m] "+r"(m), [o] "+w"(o), [x] "+w"(x), [v] "+w"(v), [e] "+w"(e), [d] "=&r"(d) : [k] "r"(k) : "memory");
    }
    *o = *s = e;
}
/* o[i] = (x[i] - s) g, s as above (one pole, high-pass) */
static __attribute__((noinline)) void pi32_hp(float *o, const float *x, int n, float *s, float k, float g)
{
    float v = x[1], e = *s, d, z;
    e += (*x - e) * k;
    z = (*x - e) * g;
    x += 2;
    n--;
    while (n > 0) {
        int m = n > 31 ? 31 : n;
        n -= m;
        __asm__ volatile("rep %[m] {\n\t"
            "%[d] = %[v] - %[e] (f)\n\t"
            "%[d] = %[d] * %[k] (f) #\n\t"
            "[%[o]++=4] = %[z]\n\t"
            "%[e] = %[e] + %[d] (f)\n\t"
            "%[z] = %[v] - %[e] (f) #\n\t"
            "%[v] = [%[x]++=4]\n\t"
            "%[z] = %[z] * %[g] (f)\n\t"
            "}"
            : [m] "+r"(m), [o] "+w"(o), [x] "+w"(x), [v] "+w"(v), [z] "+w"(z), [e] "+r"(e), [d] "=&r"(d) : [k] "r"(k), [g] "r"(g) : "memory");
    }
    *o = z;
    *s = e;
}
/* o[i] = (a[i] ka + b[i] kb) k */
static __attribute__((noinline)) void pi32_mix2(float *o, const float *a, const float *b, int n, float ka, float kb, float k)
{
    float u = a[1], v = b[1], z = (*a * ka + *b * kb) * k, t, y;
    a += 2;
    b += 2;
    n--;
    while (n > 0) {
        int m = n > 31 ? 31 : n;
        n -= m;
        __asm__ volatile("rep %[m] {\n\t"
            "%[t] = %[u] * %[ka] (f) #\n\t"
            "%[u] = [%[a]++=4]\n\t"
            "%[y] = %[v] * %[kb] (f) #\n\t"
            "%[v] = [%[b]++=4]\n\t"
            "%[t] = %[t] + %[y] (f) #\n\t"
            "[%[o]++=4] = %[z]\n\t"
            "%[z] = %[t] * %[k] (f)\n\t"
            "}"
            : [m] "+r"(m), [o] "+w"(o), [a] "+w"(a), [b] "+w"(b), [u] "+w"(u), [v] "+w"(v), [z] "+w"(z), [t] "=&r"(t), [y] "=&r"(y) : [ka] "r"(ka), [kb] "r"(kb), [k] "r"(k) : "memory");
    }
    *o = z;
}
/* o[i] = y[i] + c ((t[i] - b) k - y[i]) */
static __attribute__((noinline)) void pi32_towards(float *o, const float *y, const float *t, int n, float c, float b, float k)
{
    float u = t[1], v = y[1], z = *y + c * ((*t - b) * k - *y), d;
    t += 2;
    y += 2;
    n--;
    while (n > 0) {
        int m = n > 31 ? 31 : n;
        n -= m;
        __asm__ volatile("rep %[m] {\n\t"
            "%[d] = %[u] - %[b] (f) #\n\t"
            "%[u] = [%[t]++=4]\n\t"
            "%[d] = %[d] * %[k] (f) #\n\t"
            "[%[o]++=4] = %[z]\n\t"
            "%[d] = %[d] - %[v] (f)\n\t"
            "%[d] = %[d] * %[c] (f)\n\t"
            "%[z] = %[v] + %[d] (f) #\n\t"
            "%[v] = [%[y]++=4]\n\t"
            "}"
            : [m] "+r"(m), [o] "+w"(o), [t] "+w"(t), [y] "+w"(y), [u] "+w"(u), [v] "+w"(v), [z] "+w"(z), [d] "=&r"(d) : [b] "r"(b), [k] "r"(k), [c] "r"(c) : "memory");
    }
    *o = z;
}
/* o[i] = x[i] g[i], p[i] = o[i] k + b */
static __attribute__((noinline)) void pi32_mul_arg(float *o, float *p, const float *x, const float *g, int n, float k, float b)
{
    float u = x[1], v = g[1], z = *x * *g, y = z * k + b, t;
    x += 2;
    g += 2;
    n--;
    while (n > 0) {
        int m = n > 31 ? 31 : n;
        n -= m;
        __asm__ volatile("rep %[m] {\n\t[%[o]++=4] = %[z]\n\t%[z] = %[u] * %[v] (f) #\n\t%[u] = [%[x]++=4]\n\t%[t] = %[z] * %[k] (f) #\n\t"
            "%[v] = [%[g]++=4]\n\t%[y] = %[t] + %[b] (f) #\n\t[%[p]++=4] = %[y]\n\t}"
            : [m] "+r"(m), [o] "+w"(o), [p] "+w"(p), [x] "+w"(x), [g] "+w"(g), [u] "+w"(u), [v] "+w"(v), [z] "+w"(z), [y] "+w"(y), [t] "=&r"(t)
            : [k] "r"(k), [b] "r"(b) : "memory");
    }
    *o = z;
    *p = y;
}
/* TRASH's first curve: v[] = y[] / 16, z = tanh v + v held to +-1; x[i] = x[i] w + z k. As pi32_ctanh, each begun while the one before ends */
static __attribute__((noinline)) void pi32_both(float *x, const float *y, int n, float k, float w, const float *tb)
{
    const float q = 0.0625f, one = 16.0f;
    float a, u = *y++, t, c, v, d;
    int32_t p, s;
#define PI32_THIN "%[a] = uextra(%[u], p:0, l:31)\n\t%[p] = ftoi(%[a]) (trunc)\n\t%[s] = %[u] & 0x80000000\n\tifs (%[p] >= 112) {\n\t%[p] = 112\n\t}\n\t%[p] = %[p] << 4\n\t%[p] = %[p] + %[tb]\n\t"
    __asm__ volatile(PI32_THIN "%[t] = [%[p]+8]\n"
        ".Ltxbo%=l:\n\t%[t] = %[t] * %[a] (f) #\n\t%[c] = [%[p]+4]\n\t%[d] = smin(%[a], %[one])\n\t%[t] = %[t] + %[c] (f) #\n\t%[c] = [%[p]+0]\n\t"
        "%[d] = %[d] * %[q] (f)\n\t%[t] = %[t] * %[a] (f)\n\t%[t] = %[t] + %[c] (f) #\n\t%[u] = [%[y]++=4]\n\t%[t] = %[t] + %[d] (f) #\n\t%[v] = [%[x]+0]\n\t"
        "%[t] = %[t] | %[s]\n\t%[a] = uextra(%[u], p:0, l:31)\n\t%[t] = %[t] * %[k] (f)\n\t%[p] = ftoi(%[a]) (trunc)\n\t%[v] = %[v] * %[w] (f)\n\t"
        "%[s] = %[u] & 0x80000000\n\tifs (%[p] >= 112) {\n\t%[p] = 112\n\t}\n\t%[t] = %[v] + %[t] (f)\n\t%[p] = %[p] << 4\n\t%[p] = %[p] + %[tb]\n\t"
        "[%[x]++=4] = %[t]\n\t%[n] = %[n] + -1\n\t%[t] = [%[p]+8]\n\tif (%[n] != 0) goto .Ltxbo%=l"
        : [x] "+w"(x), [y] "+w"(y), [n] "+r"(n), [u] "+w"(u), [t] "=&w"(t), [c] "=&w"(c), [v] "=&w"(v), [p] "=&w"(p), [a] "=&r"(a), [s] "=&r"(s), [d] "=&r"(d)
        : [k] "r"(k), [w] "r"(w), [q] "r"(q), [one] "r"(one), [tb] "r"(tb) : "memory");
}
/* the FET's grit: z = x[i] g[i], z += e[i] (tanh z - z); x[i] = x[i] w + z k. e[]: the grit of each */
static __attribute__((noinline)) void pi32_grit(float *x, const float *g, const float *e, int n, float k, float w, const float *tb)
{
    const float six = 16.0f;
    float v = *x, z = v * *g++, a = z * six, t, c;
    int32_t p, s;
    __asm__ volatile("%[s] = %[a] & 0x80000000\n\t%[a] = uextra(%[a], p:0, l:31)\n\t%[p] = ftoi(%[a]) (trunc)\n\tifs (%[p] >= 112) {\n\t%[p] = 112\n\t}\n\t"
        "%[p] = %[p] << 4\n\t%[p] = %[p] + %[tb]\n\t%[t] = [%[p]+8]\n"
        ".Ltxgr%=l:\n\t%[t] = %[t] * %[a] (f) #\n\t%[c] = [%[p]+4]\n\t%[v] = %[v] * %[w] (f)\n\t%[t] = %[t] + %[c] (f) #\n\t%[c] = [%[p]+0]\n\t"
        "%[t] = %[t] * %[a] (f)\n\t%[t] = %[t] + %[c] (f) #\n\t%[c] = [%[e]++=4]\n\t%[t] = %[t] | %[s]\n\t%[t] = %[t] - %[z] (f) #\n\t%[a] = [%[g]++=4]\n\t"
        "%[t] = %[t] * %[c] (f) #\n\t%[c] = [%[x]+4]\n\t%[t] = %[z] + %[t] (f)\n\t%[z] = %[c] * %[a] (f)\n\t%[t] = %[t] * %[k] (f)\n\t%[a] = %[z] * %[six] (f)\n\t"
        "%[t] = %[v] + %[t] (f)\n\t%[s] = %[a] & 0x80000000\n\t%[a] = uextra(%[a], p:0, l:31)\n\t%[p] = ftoi(%[a]) (trunc)\n\t[%[x]++=4] = %[t]\n\t"
        "ifs (%[p] >= 112) {\n\t%[p] = 112\n\t}\n\t%[p] = %[p] << 4\n\t%[p] = %[p] + %[tb]\n\t%[v] = %[c]\n\t%[n] = %[n] + -1\n\t%[t] = [%[p]+8]\n\tif (%[n] != 0) goto .Ltxgr%=l"
        : [x] "+w"(x), [g] "+w"(g), [e] "+w"(e), [n] "+r"(n), [a] "+w"(a), [z] "+r"(z), [v] "+r"(v), [t] "=&w"(t), [c] "=&w"(c), [p] "=&w"(p), [s] "=&r"(s)
        : [k] "r"(k), [w] "r"(w), [six] "r"(six), [tb] "r"(tb) : "memory");
}
/* TUBE EQ's network (fxins.c, tube_process), a part at a time: 4 sums a sample each */
/* o[i] = x[i] d0 + (the x before) d1 + b */
static __attribute__((noinline)) void pi32_two(float *o, const float *x, int n, const float *k, float x1)
{
    const float d0 = k[0], d1 = k[1], b = k[2];
    float v = x[1], t = *x * d1, y, z = *x * d0 + x1 * d1 + b;
    x += 2;
    if (--n > 0)
        PI32_PASS(n, m, "%[y] = %[v] * %[d0] (f) #\n\t[%[o]++=4] = %[z]\n\t%[y] = %[y] + %[t] (f)\n\t%[t] = %[v] * %[d1] (f) #\n\t%[v] = [%[x]++=4]\n\t%[z] = %[y] + %[b] (f)\n\t",
                  [o] "+w"(o), [x] "+w"(x), [v] "+w"(v), [z] "+w"(z), [t] "+r"(t), [y] "=&r"(y) : [d0] "r"(d0), [d1] "r"(d1), [b] "r"(b));
    *o = z;
}
/* o[i] += s g, then s = s a + x[i]; returns s */
static __attribute__((noinline)) float pi32_pole(float *o, const float *x, int n, float s, float a, float g)
{
    float t, u, v;
    if (n > 0)
        PI32_PASS(n, m, "%[t] = %[s] * %[g] (f) #\n\t%[u] = [%[o]+0]\n\t%[s] = %[s] * %[a] (f) #\n\t%[v] = [%[x]++=4]\n\t%[u] = %[u] + %[t] (f)\n\t%[s] = %[s] + %[v] (f) #\n\t[%[o]++=4] = %[u]\n\t",
                  [o] "+w"(o), [x] "+w"(x), [s] "+r"(s), [t] "=&r"(t), [u] "=&w"(u), [v] "=&w"(v) : [a] "r"(a), [g] "r"(g));
    return s;
}
/* v = x[i] + p1 (the v before) + p2 (the one before that), into o; z: the last of these two sums, and of p2's */
static __attribute__((noinline)) void pi32_ring(float *o, const float *x, int n, float *z, float p1, float p2)
{
    float a = *x++, v, z1 = z[0], z2 = z[1];
    if (n > 0)
        PI32_PASS(n, m, "%[v] = %[a] + %[z1] (f) #\n\t%[a] = [%[x]++=4]\n\t%[z1] = %[v] * %[p1] (f) #\n\t[%[o]++=4] = %[v]\n\t%[z1] = %[z1] + %[z2] (f)\n\t%[z2] = %[v] * %[p2] (f)\n\t",
                  [o] "+w"(o), [x] "+w"(x), [a] "+w"(a), [v] "=&w"(v), [z1] "+r"(z1), [z2] "+r"(z2) : [p1] "r"(p1), [p2] "r"(p2));
}
/* o[i] += v[i + 1] h1 + v[i] h2 */
static __attribute__((noinline)) void pi32_taps(float *o, const float *v, int n, float h1, float h2)
{
    float b = v[2], t = v[1] * h2, y, z = v[1] * h1 + v[0] * h2 + *o, u, *q = o + 1;
    v += 3;
    if (--n > 0)
        PI32_PASS(n, m, "%[y] = %[b] * %[h1] (f) #\n\t%[u] = [%[q]++=4]\n\t%[y] = %[y] + %[t] (f) #\n\t[%[o]++=4] = %[z]\n\t%[t] = %[b] * %[h2] (f) #\n\t%[b] = [%[v]++=4]\n\t%[z] = %[y] + %[u] (f)\n\t",
                  [o] "+w"(o), [q] "+w"(q), [v] "+w"(v), [b] "+w"(b), [z] "+w"(z), [u] "=&w"(u), [t] "+r"(t), [y] "=&r"(y) : [h1] "r"(h1), [h2] "r"(h2));
    *o = z;
}
#else
static inline int32_t pi32_follow(float *o, const float *x, int n, float *ep, float ka, float kr)
{
    float e = *ep;
    int32_t most = 0;
    for (; n > 0; n--) {
        fm_bits_t b;
        const float v = *x++;
        b.f = e += (v - e) * (v > e ? ka : kr);
        most = b.i > most ? b.i : most;
        *o++ = e;
    }
    *ep = e;
    return most;
}
static inline void pi32_scale(float *o, const float *x, int n, float k)
{
    while (n-- > 0)
        *o++ = *x++ * k;
}
static inline void pi32_knee(float *o, const float *x, int n, const float *k)
{
    for (; n > 0; n--) {
        float t = *x++ * k[0] - k[1], r = t * k[2];
        if (t < k[3]) {
            r = 0.0f;
            if (t > k[4]) {
                t += k[3];
                r = k[2] * t * t / k[5];
            }
        }
        *o++ = r;
    }
}
static inline void pi32_exp2(float *o, const float *x, int n, float c, float m, const float *tb)
{
    (void)tb;
    while (n-- > 0)
        *o++ = ce_qexp2(*x++ * c) * m;
}
static inline void pi32_put_gain(float *x, const float *g, int n, float w)
{
    for (; n > 0; n--, x++)
        *x += (*x * *g++ - *x) * w;
}
static inline void pi32_ctanh(float *y, int n, const float *tb)
{
    (void)tb;
    for (; n > 0; n--, y++)
        *y = ce_qtanh(*y);
}
static inline void pi32_arg(float *y, const float *x, const float *g, int n, float k, float b)
{
    while (n-- > 0)
        *y++ = *x++ * *g++ * k + b;
}
static inline void pi32_put(float *x, const float *y, int n, float b, float k, float w)
{
    for (; n > 0; n--, x++)
        *x += ((*y++ - b) * k - *x) * w;
}
static inline void pi32_lin(float *o, const float *x, int n, float k, float b)
{
    while (n-- > 0)
        *o++ = *x++ * k + b;
}
static inline void pi32_lp(float *o, const float *x, int n, float *s, float k)
{
    float e = *s;
    for (; n > 0; n--)
        *o++ = e += (*x++ - e) * k;
    *s = e;
}
static inline void pi32_hp(float *o, const float *x, int n, float *s, float k, float g)
{
    float e = *s;
    for (; n > 0; n--) {
        const float v = *x++;
        e += (v - e) * k;
        *o++ = (v - e) * g;
    }
    *s = e;
}
static inline void pi32_mix2(float *o, const float *a, const float *b, int n, float ka, float kb, float k)
{
    while (n-- > 0)
        *o++ = (*a++ * ka + *b++ * kb) * k;
}
static inline void pi32_towards(float *o, const float *y, const float *t, int n, float c, float b, float k)
{
    for (; n > 0; n--, y++)
        *o++ = *y + c * ((*t++ - b) * k - *y);
}
static inline void pi32_mul_arg(float *o, float *p, const float *x, const float *g, int n, float k, float b)
{
    for (; n > 0; n--) {
        const float z = *x++ * *g++;
        *o++ = z;
        *p++ = z * k + b;
    }
}
static inline void pi32_both(float *x, const float *y, int n, float k, float w, const float *tb)
{
    (void)tb;
    for (; n > 0; n--, x++) {
        const float v = *y++;
        *x = *x * w + (ce_qtanh(v) + fm_clampf(v, -16.0f, 16.0f) * 0.0625f) * k;
    }
}
static inline void pi32_grit(float *x, const float *g, const float *e, int n, float k, float w, const float *tb)
{
    (void)tb;
    for (; n > 0; n--, x++) {
        const float z = *x * *g++;
        *x = *x * w + (z + *e++ * (ce_qtanh(z * 16.0f) - z)) * k;
    }
}
static inline void pi32_two(float *o, const float *x, int n, const float *k, float x1)
{
    for (; n > 0; n--) {
        *o++ = *x * k[0] + x1 * k[1] + k[2];
        x1 = *x++;
    }
}
static inline float pi32_pole(float *o, const float *x, int n, float s, float a, float g)
{
    for (; n > 0; n--) {
        *o++ += s * g;
        s = s * a + *x++;
    }
    return s;
}
static inline void pi32_ring(float *o, const float *x, int n, float *z, float p1, float p2)
{
    float z1 = z[0], z2 = z[1];
    for (; n > 0; n--) {
        const float v = *x++ + z1;
        *o++ = v;
        z1 = v * p1 + z2;
        z2 = v * p2;
    }
}
static inline void pi32_taps(float *o, const float *v, int n, float h1, float h2)
{
    for (; n > 0; n--, v++)
        *o++ += v[1] * h1 + v[0] * h2;
}
#endif
#endif
