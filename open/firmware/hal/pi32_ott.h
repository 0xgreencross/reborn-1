/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef PI32_OTT_H
#define PI32_OTT_H
/* OTT's gain for one band over n samples (fxins.c), by hand for the AC79's cores (pi32v2). Elsewhere the same in C, the same
 * samples to the bit. */
/* which core this is */
#ifdef __PI32V2__
static inline uint32_t pi32_core(void) { uint32_t c; __asm__ volatile("%0 = cnum" : "=r"(c)); return c & 1u; }
#else
#define pi32_core() 0u
#endif
#define OTT_LOW 3.16227766e-5f                               /* -90 dB */
typedef struct {
    float kr, ka, t24, lo;                                   /* release, attack, -24 dB, -72 dB */
    fm_bits_t t40;                                           /* -40 dB */
    float rest;
    float dn[32][2], up[32][2], o[32];                       /* a line for the place in an octave; a factor per octave, 2^-12 .. 2^19 */
} ott_t;
/* The gain is a straight line in the level, a + b e, for as long as the level stays in its place of the octave and on its side of
 * the thresholds: the line is worked out only when it leaves that stretch (every 3 to 50 samples), and every sample has its own gain.
 * The bands come in times ka (pi32_ott_split), which the lines take out again: so a rise needs no factor for them */
typedef struct {
    float a, b, hi, ika;                                     /* the line, for levels up to hi; 1 / ka */
    const float (*tab)[2];                                   /* the lines on this side of the thresholds, for levels from rlo up to rhi (none: this one alone, in is 0) */
    const float *oct;                                        /* C->o less the 115 octaves below it */
    int32_t rlo, rhi, in;
    float q2, q4, qa, ka;                                    /* the level's steps (ott_steps) */
    float *end;
    float q1, r1, r2;
    const ott_t *C;
} ott_seg_t;
#ifdef __PI32V2__
__attribute__((minsize))
#endif
static __attribute__((noinline)) void ott_seg(float e, ott_seg_t *S)
{
    const ott_t *const C = S->C;
    const float (*m)[2] = C->up;
    fm_bits_t v, w;
    int32_t from, to;
    if (!(e < 524288.0f))                                    /* (the octaves end there; nor a number at all) */
        e = 524287.0f;
    S->b = 0.0f;
    S->a = C->rest * S->ika;
    v.f = OTT_LOW;
    from = v.i + 1;
    w.f = C->lo;
    to = w.i + 1;
    if (e > C->t24) {
        w.f = C->t24;
        from = w.i + 1;
        to = 0x7F000000;
        m = C->dn;
    } else if (!(e < C->t40.f && e > OTT_LOW)) {             /* as it is: from -40 to -24 dB, and nothing is lifted below -90 dB */
        to = from;
        from = 0;
        if (e > OTT_LOW) {
            w.f = C->t24;
            from = C->t40.i;
            to = w.i + 1;
        }
        m = 0;
    } else if (e <= C->lo) {                                 /* full lift from there down */
        const float *const p = C->up[w.u >> 18 & 31u];
        v.u = (w.u & 0x7FFFFFu) | 0x3F800000u;
        S->a = S->oct[w.u >> 23] * (p[0] + p[1] * v.f) * S->ika;
        m = 0;
    } else {
        from = to;
        to = C->t40.i;
    }
    S->rlo = from;
    S->rhi = to;
    S->tab = m ? m : C->up;                                  /* (never nowhere: the chip reads there before it asks) */
    S->in = m ? -1 : 0;
    if (m) {
        const float *const p = m[(v.f = e, v.u) >> 18 & 31u], o = S->oct[v.u >> 23] * S->ika;
        w.i = (254 << 23) - (v.i & 0x7F800000);              /* 2^-octave */
        S->a = p[0] * o;
        S->b = p[1] * (o * w.f);
        v.i = (v.i & ~0x3FFFF) + 0x40000;
        to = v.i < to ? v.i : to;
    }
    w.i = to;
    S->hi = w.f;
}
#define OTT_N 64
/* what the steps of a stretch's three bands need; returns what the bands are to be multiplied by. Two samples of a fall are e (1 - r)^2 + r (x0 (1 - r) + x1),
 * here e (1 - D) + (x0 + x1) D / 2: the level stays where it would. 1 - D as a float is up to 4e-4 of D off where the release is slow: every fourth pair takes the
 * next one to it (q4) that makes the four right again. ka is what 1 - ka became as a float */
static float ott_steps(ott_seg_t *S, const ott_t *C)
{
    const float r = C->kr > 1e-6f && C->kr < 0.5f ? C->kr : 1e-3f, D = r * (2.0f - r), qa = 1.0f - (C->ka > 1e-6f && C->ka < 0.5f ? C->ka : 1e-2f), ka = 1.0f - qa;
    const float ika = 1.0f / ka, q2 = 1.0f - D, q4 = 1.0f - (4.0f * D - 3.0f * (1.0f - q2));
    int j;
    for (j = 0; j < 3; j++, S++) {
        S->q1 = 1.0f - r;
        S->r1 = r * ika;
        S->q2 = q2;
        S->q4 = q4;
        S->r2 = 0.5f * D * ika;
        S->qa = qa;
        S->ka = ka;
        S->ika = ika;
        S->C = C;
        S->oct = C->o - 115;
    }
    return ka;
}
/* The gain of the three bands in y, n samples each; es: their levels. A level above its band's sample falls by a steady part of itself a sample: two
 * samples at a time then, both with the gain after the second; one below it rises, a sample at a time, for as long as that makes it more, and off its line as soon
 * as it leaves it. A fall asks for a rise with the level of up to eight samples ago (v), for a new
 * line every four. The one behind a stretch (y has room for it) ends either loop: 0 a rise, a huge one a fall.
 * Against one sample at a time: -97 dB and less, a single sample -81 */
#define OTT_HUGE 0x7F000000
/* A spoilt number may come in with the sound or be among the levels: what isn't a number ends a rise (it gets no more), and the level is held under OTT_MOST (2^97)
 * before a fall, which never raises it: so the one behind the stretch is above it */
#define OTT_MOST 0x70000000
static inline float ott_sane(float E)
{
    fm_bits_t u;
    u.f = E;
    u.u &= 0x7FFFFFFFu;
    u.i = u.i < OTT_MOST ? u.i : OTT_MOST;
    return u.f;
}
#ifndef __PI32V2__
static inline int32_t ott_abs(float x) { fm_bits_t u; u.f = x; u.u &= 0x7FFFFFFFu; return u.i; }
#endif
static __attribute__((noinline)) void pi32_ott(float (*y)[OTT_N + 1], int n, float *es, ott_seg_t *S)
{
    int j;
    for (j = 0; j < 3; j++, S++) {
        float *x = y[j], *const end = x + n, E = ott_sane(es[j]), v;
        if (S->hi < 0.0f)
            ott_seg(E, S);
        v = E * S->ka;
#ifdef __PI32V2__
        int32_t k;
        S->end = end;
        for (k = 0;;) {
            float a = S->a, b = S->b, f, g, h, m, c, H;
            const float R = S->r2;
            /* a sample of a rise: P its level, Q the next one's */
#define PI32_OTR(P, Q, D, N) "%[g] = %[" P "] * %[b] (f)\n\t%[g] = %[g] + %[a] (f)\n\t%[g] = %[g] * %[f] (f) #\n\t%[f] = [%[x]+4]\n\t" \
            "%[m] = %[" P "] * %[c] (f) #\n\t[%[x]++=4] = %[g]\n\t%[k] = uextra(%[f], p:0, l:31)\n\t%[" Q "] = %[m] + %[k] (f)\n\t" \
            "ifs (%[" Q "] <= %[" P "]) goto .Ltxq" D "%=\n\tifs (%[" Q "] >= %[H]) goto .Ltxq" N "%=\n\t"
            /* two of a fall */
#define PI32_OTF(B, Q) "%[k] = uextra(%[f], p:0, l:31)" B "\n\tifs (%[k] > %[v]) goto .Ltxqu%=\n\t%[g] = %[E] * %[c] (f) #\n\t%[h] = [%[x]+4]\n\t" \
            "%[m] = uextra(%[h], p:0, l:31)\n\tifs (%[m] > %[v]) goto .Ltxqs%=\n\t%[k] = %[k] + %[m] (f)\n\t%[k] = %[k] * %[R] (f)\n\t%[E] = %[g] + %[k] (f)\n\t" \
            "%[g] = %[E] * %[b] (f)\n\t%[g] = %[g] + %[a] (f)" Q "\n\t%[k] = %[f] * %[g] (f) #\n\t%[f] = [%[x]+8]\n\t%[m] = %[h] * %[g] (f) #\n\t[%[x]++=4] = %[k]\n\t"
#define PI32_OTB " #\n\t[%[x]++=4] = %[m]"
            /* the line for E from the table, as ott_seg's, as long as it is on the same side of the thresholds (else: T) */
#define PI32_OTN(T) "%[g] = [%[S]+16]\n\t%[k] = %[E] >> 15\n\t%[k] = %[k] & 0xF8\n\t%[g] = %[g] + %[k]\n\t%[m] = %[E] >> 23\n\t%[k] = [%[S]+20]\n\t" T "\n\t" \
            "%[k] = [%[k]+%[m]<<2]\n\t%[m] = [%[S]+12]\n\t%[k] = %[k] * %[m] (f) #\n\t%[h] = [%[g]+0]\n\t%[m] = %[E] & 0x7F800000\n\t%[a] = %[h] * %[k] (f) #\n\t%[h] = [%[g]+4]\n\t" \
            "%[k] = %[k] - %[m]\n\t%[k] = %[k] + 0x3F800000\n\t%[b] = %[h] * %[k] (f)\n\t%[g] = %[E] >> 18\n\t%[g] = %[g] << 18\n\t"
            __asm__ volatile("%[f] = [%[x]+0]\n\tif (%[k] == 2) goto .Ltxqr%=\n\t%[k] = uextra(%[f], p:0, l:31)\n\tifs (%[k] <= %[v]) goto .Ltxqe%=\n"
                ".Ltxqu%=:\n\t%[g] = [%[S]+52]\n\tif (%[x] == %[g]) goto .Ltxqz%=\n\t%[m] = 0\n\t[%[g]+0] = %[m]\n\t"      /* it rises */
                "%[c] = [%[S]+44]\n\t%[H] = [%[S]+8]\n\t%[m] = %[E] * %[c] (f)\n\t%[v] = %[m] + %[k] (f)\n\tifs (%[v] < %[H]) goto .Ltxqj%=\n"
                ".Ltxqo%=:\n\t%[E] = %[v]\n"                                                                          /* a new line */
                ".Ltxqn%=:\n\t" PI32_OTN("%[H] = [%[S]+28]\n\tifs (%[E] >= %[H]) goto .Ltxqy%=") "%[g] = %[g] + 0x40000\n\t%[H] = smin(%[H], %[g])\n"
                ".Ltxqg%=:\n\t" PI32_OTR("E", "v", "d", "o") ".Ltxqj%=:\n\t" PI32_OTR("v", "E", "c", "n") PI32_OTR("E", "v", "d", "o") PI32_OTR("v", "E", "c", "n")
                PI32_OTR("E", "v", "d", "o") PI32_OTR("v", "E", "c", "n") PI32_OTR("E", "v", "d", "o") PI32_OTR("v", "E", "c", "n") "goto .Ltxqg%=\n"
                ".Ltxqr%=:\n\t%[c] = [%[S]+44]\n\t%[H] = [%[S]+8]\n\tgoto .Ltxqg%=\n"
                ".Ltxqc%=:\n\t%[E] = %[v]\n"
                ".Ltxqd%=:\n\t%[h] = 0x70000000\n\t%[E] = smin(%[E], %[h])\n\t[%[S]+8] = %[H]\n\t%[k] = [%[S]+48]\n\t%[v] = %[E] * %[k] (f)\n"     /* it falls */
                ".Ltxqe%=:\n\t%[g] = [%[S]+52]\n\t%[m] = 0x7F000000\n\tif (%[x] == %[g]) goto .Ltxqz%=\n\t[%[g]+0] = %[m]\n\t"
                "%[k] = %[E] >> 18\n\t%[k] = %[k] << 18\n\t%[g] = [%[S]+32]\n\t%[H] = [%[S]+24]\n\t%[k] = %[k] & %[g]\n\t%[c] = [%[S]+36]\n\t%[H] = smax(%[H], %[k])\n"
                ".Ltxqf%=:\n\t" PI32_OTF("", "") PI32_OTF(PI32_OTB, "") PI32_OTF(PI32_OTB "\n\tifs (%[E] < %[H]) goto .Ltxqk%=", " #\n\t%[c] = [%[S]+40]")
                PI32_OTF(PI32_OTB, " #\n\t%[c] = [%[S]+36]")
                "%[k] = [%[S]+48]\n\t%[v] = %[E] * %[k] (f) #\n\t[%[x]++=4] = %[m]\n\tifs (%[E] >= %[H]) goto .Ltxqf%=\n"
                ".Ltxqk%=:\n\t%[k] = [%[S]+48]\n\t%[v] = %[E] * %[k] (f)\n\t" PI32_OTN("%[H] = [%[S]+24]\n\tifs (%[E] < %[H]) goto .Ltxqx%=")
                "%[m] = [%[S]+28]\n\t%[H] = smax(%[H], %[g])\n\t%[g] = %[g] + 0x40000\n\t%[g] = smin(%[g], %[m])\n\t[%[S]+8] = %[g]\n\tgoto .Ltxqf%=\n"
                ".Ltxqs%=:\n\t%[c] = [%[S]+60]\n\t%[k] = %[k] * %[c] (f) #\n\t%[c] = [%[S]+56]\n\t%[E] = %[E] * %[c] (f)\n\t%[E] = %[E] + %[k] (f)\n\t"   /* the first of two falls and the second rises */
                "%[g] = %[E] * %[b] (f)\n\t%[g] = %[g] + %[a] (f)\n\t%[g] = %[g] * %[f] (f)\n\t%[f] = %[h]\n\t%[k] = %[m]\n\t[%[x]++=4] = %[g]\n\tgoto .Ltxqu%=\n"
                ".Ltxqy%=:\n\t%[k] = 2\n\tgoto .Ltxqw%=\n.Ltxqx%=:\n\t%[k] = 1\n\tgoto .Ltxqw%=\n.Ltxqz%=:\n\t%[k] = 0\n.Ltxqw%=:"
                : [x] "+w"(x), [E] "+r"(E), [v] "+r"(v), [a] "+r"(a), [b] "+r"(b), [f] "=&w"(f), [g] "=&w"(g), [h] "=&w"(h), [k] "+w"(k), [m] "=&w"(m), [c] "=&w"(c), [H] "=&r"(H)
                : [S] "w"(S), [R] "r"(R) : "memory");
            if (!k) {
                S->a = a;
                S->b = b;
                break;
            }
            ott_seg(E, S);                                   /* the rare ones: only the line is missing (k: 1 in a fall, 2 in a rise) */
        }
#else
        while (x != end) {
            int i = 0;
            float g, N;
            fm_bits_t u, to;
#define OTT_UP(x) (ott_abs(x) > ott_abs(v))
#define OTT_TO() (u.f = E, u.i = u.i >> 18 << 18 & S->in, to.i = u.i > S->rlo ? u.i : S->rlo)
            if (OTT_UP(x[0])) {
                *end = 0.0f;
                for (N = E * S->qa + fm_fabsf(x[0]);;) {
                    E = N;
                    if (!(E < S->hi))
                        ott_seg(E, S);
                    *x *= E * S->b + S->a;
                    x++;
                    N = E * S->qa + fm_fabsf(x[0]);
                    if (!(N > E))
                        break;
                }
                E = ott_sane(E);
                v = E * S->ka;
            }
            OTT_TO();
            while (x != end && !OTT_UP(x[0])) {
                if (x + 1 == end || OTT_UP(x[1])) {
                    E = E * S->q1 + fm_fabsf(x[0]) * S->r1;
                    *x++ *= E * S->b + S->a;
                    break;
                }
                E = E * (i == 3 ? S->q4 : S->q2) + (fm_fabsf(x[0]) + fm_fabsf(x[1])) * S->r2;
                g = E * S->b + S->a;
                x[0] *= g;
                x[1] *= g;
                x += 2;
                if (!(++i & 1) && E < to.f) {
                    i = 0;
                    v = E * S->ka;
                    ott_seg(E, S);
                    OTT_TO();
                }
                if (i == 4) {
                    i = 0;
                    v = E * S->ka;
                }
            }
        }
#endif
        es[j] = E;
    }
}
/* the bands, times ka (ott_steps): y[0] = x through a low-pass of k0, y[1] = what one of k1 has more than that, y[2] = the rest. The chip's loop takes four samples a turn, what
 * is left is done after it: a stretch ends wherever a step falls */
static __attribute__((noinline)) void pi32_ott_split(float (*y)[OTT_N + 1], const float *x, int n, float *st, float k0, float k1, float ka)
{
    const float ika = 1.0f / ka;
    float s0 = st[0] * ka, s1 = st[1] * ka;
#ifdef __PI32V2__
    float *o = y[0], *q = y[1], *z = y[2], a = *x++ * ka, b, d;
    int odd = n & 3;
    n -= odd;
    if (n)
    __asm__ volatile(".Ltxos%=l:\n\t"
#define PI32_OTT_S(A, B, Z) "%[d] = %[" A "] - %[s0] (f)" Z "\n\t%[d] = %[d] * %[k0] (f) #\n\t%[" B "] = [%[x]++=4]\n\t%[s0] = %[s0] + %[d] (f)\n\t" \
        "%[d] = %[" A "] - %[s1] (f) #\n\t[%[o]++=4] = %[s0]\n\t%[d] = %[d] * %[k1] (f)\n\t%[" B "] = %[" B "] * %[ka] (f)\n\t%[s1] = %[s1] + %[d] (f)\n\t%[d] = %[s1] - %[s0] (f)\n\t" \
        "%[" A "] = %[" A "] - %[s1] (f) #\n\t[%[q]++=4] = %[d]\n\t"
#define PI32_OTT_Z(A) " #\n\t[%[z]++=4] = %[" A "]"
        PI32_OTT_S("a", "b", "") PI32_OTT_S("b", "a", PI32_OTT_Z("a")) PI32_OTT_S("a", "b", PI32_OTT_Z("b")) PI32_OTT_S("b", "a", PI32_OTT_Z("a"))
        "%[n] = %[n] + -4" PI32_OTT_Z("b") "\n\tifs (%[n] > 0) goto .Ltxos%=l"
        : [x] "+w"(x), [o] "+w"(o), [q] "+w"(q), [z] "+w"(z), [n] "+r"(n), [a] "+w"(a), [b] "=&w"(b), [d] "=&w"(d), [s0] "+w"(s0), [s1] "+r"(s1)
        : [k0] "r"(k0), [k1] "r"(k1), [ka] "r"(ka) : "memory");
    for (; odd; odd--) {
        s0 += (a - s0) * k0;
        s1 += (a - s1) * k1;
        *o++ = s0;
        *q++ = s1 - s0;
        *z++ = a - s1;
        a = *x++ * ka;
    }
#else
    int i;
    for (i = 0; i < n; i++) {
        const float a = x[i] * ka;
        s0 += (a - s0) * k0;
        s1 += (a - s1) * k1;
        y[0][i] = s0;
        y[1][i] = s1 - s0;
        y[2][i] = a - s1;
    }
#endif
    st[0] = s0 * ika;
    st[1] = s1 * ika;
}
/* y[0] = the three together; returns the loudest, as bits */
static __attribute__((noinline)) int32_t pi32_ott_sum(float (*y)[OTT_N + 1], int n)
{
    int32_t top = 0;
#ifdef __PI32V2__
    float *o = y[0], *p = o + 1, *q = y[1], *u = y[2], a = *o, b = *q++, c, d;
    while (n) {                                              /* (rep turns 31 times at most) */
        int k = n > 31 ? 31 : n;
        n -= k;
        __asm__ volatile("rep %[k] {\n\t%[a] = %[a] + %[b] (f) #\n\t%[c] = [%[u]++=4]\n\t%[c] = %[a] + %[c] (f) #\n\t%[a] = [%[p]++=4]\n\t"
        "%[d] = uextra(%[c], p:0, l:31) #\n\t%[b] = [%[q]++=4]\n\t%[top] = smax(%[top], %[d]) #\n\t[%[o]++=4] = %[c]\n\t}"
        : [k] "+r"(k), [o] "+w"(o), [p] "+w"(p), [q] "+w"(q), [u] "+w"(u), [a] "+w"(a), [b] "+w"(b), [c] "=&w"(c), [d] "=&r"(d), [top] "+r"(top) : : "memory");
    }
#else
    int i;
    for (i = 0; i < n; i++) {
        fm_bits_t v;
        y[0][i] = y[0][i] + y[1][i] + y[2][i];
        v.f = fm_fabsf(y[0][i]);
        top = v.i > top ? v.i : top;
    }
#endif
    return top;
}
/* upward gain on a sudden hit: a soft ceiling, 1 + tanh(over 1) with the sign kept; tb: tanh's cubics (curve.h ce_th), where
 * few samples are above 1 */
#ifdef __PI32V2__
static __attribute__((noinline)) void pi32_ott_ceil(float *x, int n, const float *tb)      /* tb: ce_tq (curve.h). (x[n] is written: what ends it) */
{
    const float one = 1.0f, *const end = x + n + 1;
    float u, v, c, d, t;
    int32_t p, q;
    x[n] = 2.0f;
    /* one over is mostly followed by more: two at a time, each in the other's waits. (times 16: its exponent, it is more than 0) */
#define PI32_OTL(U) "%[" U "] = [%[x]++=4]\n\t%[" U "] = uextra(%[" U "], p:0, l:31)\n\t"
#define PI32_OTC PI32_OTL("u") "ifs (%[u] > %[one]) goto .Ltxceb%=\n\t"
#define PI32_OTT2 "%[u] = %[u] - %[one] (f)\n\t%[v] = %[v] - %[one] (f)\n\t%[u] = %[u] + 0x2000000\n\t%[v] = %[v] + 0x2000000\n\t" \
        "%[p] = ftoi(%[u]) (trunc)\n\t%[q] = ftoi(%[v]) (trunc)\n\t%[p] = smin(%[p], %[top])\n\t%[q] = smin(%[q], %[top])\n\t" \
        "%[p] = %[p] << 4\n\t%[q] = %[q] << 4\n\t%[p] = %[p] + %[tb]\n\t%[q] = %[q] + %[tb]\n\t%[c] = [%[p]+8]\n\t%[d] = [%[q]+8]\n\t" \
        "%[c] = %[c] * %[u] (f) #\n\t%[t] = [%[p]+4]\n\t%[d] = %[d] * %[v] (f)\n\t%[c] = %[c] + %[t] (f) #\n\t%[t] = [%[q]+4]\n\t" \
        "%[d] = %[d] + %[t] (f) #\n\t%[t] = [%[p]+0]\n\t%[c] = %[c] * %[u] (f) #\n\t%[p] = [%[x]+-8]\n\t%[d] = %[d] * %[v] (f) #\n\t%[u] = [%[x]++=4]\n\t%[c] = %[c] + %[t] (f) #\n\t%[t] = [%[q]+0]\n\t" \
        "%[q] = [%[x]+-8]\n\t%[d] = %[d] + %[t] (f)\n\t%[p] = %[p] & 0x80000000\n\t%[c] = %[c] + %[one] (f)\n\t%[q] = %[q] & 0x80000000\n\t%[d] = %[d] + %[one] (f)\n\t%[c] = %[c] | %[p]\n\t" \
        "%[d] = %[d] | %[q]\n\t%[u] = uextra(%[u], p:0, l:31)\n\t[%[x]+-12] = %[c]\n\t[%[x]+-8] = %[d]\n\t"
    __asm__ volatile(".Ltxcel%=:\n\t" PI32_OTC PI32_OTC PI32_OTC PI32_OTC "goto .Ltxcel%=\n"
        ".Ltxceb%=:\n\tif (%[x] == %[end]) goto .Ltxcee%=\n\t" PI32_OTL("v") "ifs (%[v] <= %[one]) goto .Ltxce1%=\n\tif (%[x] == %[end]) goto .Ltxce1%=\n\t"
        PI32_OTT2 "ifs (%[u] <= %[one]) goto .Ltxcel%=\n\tif (%[x] == %[end]) goto .Ltxcee%=\n\t" PI32_OTL("v")
        "ifs (%[v] <= %[one]) goto .Ltxce1%=\n\tif (%[x] == %[end]) goto .Ltxce1%=\n\t" PI32_OTT2 "ifs (%[u] > %[one]) goto .Ltxceb%=\n\tgoto .Ltxcel%=\n"
        ".Ltxce1%=:\n\t%[u] = %[u] - %[one] (f) #\n\t%[q] = [%[x]+-8]\n\t%[u] = %[u] + 0x2000000\n\t%[p] = ftoi(%[u]) (trunc)\n\t%[p] = smin(%[p], %[top])\n\t"
        "%[p] = %[p] << 4\n\t%[p] = %[p] + %[tb]\n\t%[c] = [%[p]+8]\n\t%[t] = [%[p]+4]\n\t%[c] = %[c] * %[u] (f)\n\t%[q] = %[q] & 0x80000000\n\t%[c] = %[c] + %[t] (f) #\n\t%[t] = [%[p]+0]\n\t"
        "%[c] = %[c] * %[u] (f)\n\t%[c] = %[c] + %[t] (f)\n\t%[c] = %[c] + %[one] (f)\n\t%[c] = %[c] | %[q]\n\t[%[x]+-8] = %[c]\n\t"
        "if (%[x] != %[end]) goto .Ltxcel%=\n.Ltxcee%=:"                        /* (it alone, its neighbour isn't over, or ends it) */
        : [x] "+w"(x), [u] "=&w"(u), [v] "=&w"(v), [c] "=&w"(c), [d] "=&w"(d), [t] "=&w"(t), [p] "=&w"(p), [q] "=&w"(q)
        : [end] "r"(end), [one] "r"(one), [tb] "r"(tb), [top] "r"(112) : "memory");
}
#endif
#endif
