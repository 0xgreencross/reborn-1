/* SPDX-License-Identifier: GPL-3.0-only */
/* rbpack: ReBirth's 45 drum samples into assets/rebirth/drums.rbp, the packed set that
 * tools/gen_rb_samples.py turns into C data and firmware/src/dsp/rbsmp.h plays.
 *
 *   cc -O3 -fwrapv -Ifirmware/src/dsp -o rbpack tools/rbpack.c -lm
 *   ./rbpack KITDIR assets/rebirth/drums.rbp [DECODED.raw] [NAME=VALUE ...]
 *
 * KITDIR holds the TR808*.aif / TR909*.aif of ReBirth's standard kit ("orb mod unpack" of OpenRB-338's
 * Standard.rbm). DECODED.raw gets what the device plays, int16, sample after sample.
 *
 * For each 512 samples the slowest rate that keeps the content (never faster again within a sample); for each
 * block the fewest bits that reach the block's target, over the best predictors and steps, the error shaped
 * under the sound. The target asks more of a tone than of a noise, which hides it. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rbsmp.h"

#define ORD RBS_ORD
#define NB RBS_NB
#define NP RBS_NP
#define FRAME 512
#define NSMP 45
#define TRY 6                     /* predictors tried in full, of the 128 */

static const char *const NAMES[NSMP] = {
    "TR808BD", "TR808SD1", "TR808SD2", "TR808SD3", "TR808SD4", "TR808SD5", "TR808N1", "TR808N2", "TR808N3",
    "TR808N4", "TR808CB", "TR808CH", "TR808CL", "TR808CP", "TR808CY", "TR808HC", "TR808HT", "TR808LC", "TR808LT",
    "TR808MA", "TR808MC", "TR808MT", "TR808OH", "TR808RS", "TR909bd1", "TR909bd2", "TR909bd3", "TR909bd4",
    "TR909sd1", "TR909sd2", "TR909sd3", "TR909sd4", "TR909sd5", "TR909sdn1", "TR909sdn2", "TR909sdn3", "TR909lt",
    "TR909mt", "TR909ht", "TR909rs", "TR909hc", "TR909chh", "TR909ohh", "TR909ccy", "TR909rcy"};

/* what is asked of a block, in dB (command line: NAME=VALUE) */
static double Q0 = 16.0;          /* its signal to error ratio, for a noise */
static double QT = 0.8;           /* and more, per dB its predictor gains */
static double QMAX = 46.0;
static double ABS_ = 70.0;        /* an error this far under the sample's peak is always fine */
static double RL = 34.0;          /* a slower rate may lose this much */
static double GAM = 0.7;          /* the error's shaping (0: white, 1: as the sound) */
static double CYQ = 22.0;         /* the 808's cymbal goes through a low-pass, down to 43 Hz: its Q0, */
static double CYG = 0.5;          /* its GAM, */
static double CYH = 0.95;         /* and a zero in the error's spectrum near DC */
static double q0, gam, hz;        /* the sample's own */

typedef struct {
    int n;                        /* samples */
    double *x, *lo[4];            /* the sample, and at each rate */
    int *rate;                    /* per frame */
    double peak;
    uint8_t *out;
    int nout;
    int16_t *dec;
} smp_t;

static smp_t S[NSMP];
static int16_t pred[NP][ORD], steps[RBS_NST], taps[9][RBS_NT] __attribute__((aligned(4)));   /* (the ninth: read ahead, never used) */
static double predf[NP][ORD];

static double sinc(double x) { return fabs(x) < 1e-9 ? 1.0 : sin(M_PI * x) / (M_PI * x); }
static double blackman(double u) { return fabs(u) >= 1.0 ? 0.0 : 0.42 + 0.5 * cos(M_PI * u) + 0.08 * cos(2.0 * M_PI * u); }

static void tables(void)
{
    int i, p, k;
    for (i = 0; i < RBS_NST; i++)
        steps[i] = (int16_t)floor(2.0 * pow(1.155, i) + 0.5);
    for (p = 0; p < 8; p++) {
        double t[RBS_NT], s = 0.0;
        for (k = 0; k < RBS_NT; k++) {
            double x = k - (RBS_NT / 2 - 1) - p / 8.0;
            s += t[k] = sinc(x * 0.94) * blackman(x / (RBS_NT / 2));
        }
        for (k = 0; k < RBS_NT; k++)
            taps[p][k] = (int16_t)(p ? lrint(16384.0 * t[k] / s) : 0);
    }
}

static int read_aiff(const char *path, smp_t *q)
{
    static uint8_t d[1 << 20];
    FILE *f = fopen(path, "rb");
    size_t len, i = 12;
    if (!f)
        return -1;
    len = fread(d, 1, sizeof d, f);
    fclose(f);
#define BE32(p) ((uint32_t)(p)[0] << 24 | (uint32_t)(p)[1] << 16 | (uint32_t)(p)[2] << 8 | (p)[3])
    while (i + 8 <= len) {
        uint32_t n = BE32(d + i + 4), k;
        if (!memcmp(d + i, "COMM", 4)) {
            if (d[i + 9] != 1 || d[i + 15] != 16)
                return -1;                    /* mono, 16 bits */
            q->n = (int)BE32(d + i + 10);
        } else if (!memcmp(d + i, "SSND", 4)) {
            const uint8_t *s = d + i + 16 + BE32(d + i + 8);
            q->x = calloc((size_t)q->n + NB * 20, sizeof *q->x);
            for (k = 0; k < (uint32_t)q->n; k++) {
                q->x[k] = (int16_t)(s[2 * k] << 8 | s[2 * k + 1]);
                if (fabs(q->x[k]) > q->peak)
                    q->peak = fabs(q->x[k]);
            }
        }
        i += 8 + n + (n & 1);
    }
    return q->x ? 0 : -1;
}

/* x at every (1 << r)th sample, low-passed; before its start it is mirrored, turned over */
static double *decimate(const double *x, int n, int r)
{
    int f = 1 << r, m = (n >> r) + NB * 2, h = 24 * f, i, k;
    double *y = calloc((size_t)m, sizeof *y), *w = malloc((size_t)(2 * h + 1) * sizeof *w), s = 0.0;
    for (k = -h; k <= h; k++)
        s += w[k + h] = r ? sinc(k * 0.90 / f) * blackman((double)k / h) : k == 0;
    for (i = 0; i < m; i++) {
        double a = 0.0;
        for (k = -h; k <= h; k++) {
            int t = i * f + k, u = t < 0 ? -t : t;
            if (u < n)
                a += x[u] * w[k + h] * (t < 0 ? -1.0 : 1.0);
        }
        y[i] = a / s;
    }
    free(w);
    return y;
}

static double interp(const double *lo, int r, int t)
{
    int i = t >> r, p = (t & ((1 << r) - 1)) << (3 - r), k;
    double a = 0.0;
    if (!p)
        return lo[i];
    for (k = 0; k < RBS_NT; k++)
        if (i + k - (RBS_NT / 2 - 1) >= 0)
            a += taps[p][k] / 16384.0 * lo[i + k - (RBS_NT / 2 - 1)];
    return a;
}

static void pick_rates(smp_t *q)
{
    int nf = (q->n + FRAME - 1) / FRAME, k, r, i;
    double floor_e = pow(q->peak * pow(10.0, -ABS_ / 20.0), 2.0) * FRAME;
    q->rate = calloc((size_t)nf + 1, sizeof *q->rate);
    for (k = 0; k < nf; k++) {
        double e = 0.0;
        for (i = 0; i < FRAME; i++)
            e += q->x[k * FRAME + i] * q->x[k * FRAME + i];
        e = fmax(e * pow(10.0, -RL / 10.0), floor_e);
        for (r = 3; r > 0; r--) {
            double z = 0.0;
            for (i = 0; i < FRAME; i++) {
                double d = interp(q->lo[r], r, k * FRAME + i) - q->x[k * FRAME + i];
                z += d * d;
            }
            if (z <= e)
                break;
        }
        q->rate[k] = r;
    }
    for (k = nf - 2; k >= 0; k--)
        if (q->rate[k] > q->rate[k + 1])
            q->rate[k] = q->rate[k + 1];
    q->rate[0] = 0;
    for (k = 1; k < nf; k++)                  /* one step at a time */
        if (q->rate[k] > q->rate[k - 1] + 1)
            q->rate[k] = q->rate[k - 1] + 1;
}

/* ---- the predictors: 128 of them, trained on the samples' own blocks ---- */
typedef struct { double c[ORD + 1][ORD + 1]; } cov_t;

static double residual(const cov_t *v, const double *a)
{
    double r = v->c[0][0];
    int i, j;
    for (i = 0; i < ORD; i++) {
        r -= 2.0 * a[i] * v->c[0][i + 1];
        for (j = 0; j < ORD; j++)
            r += a[i] * a[j] * v->c[i + 1][j + 1];
    }
    return r < 1.0 ? 1.0 : r;
}

/* the predictor for a sum of blocks: 0 if there is none that fits the format */
static int solve(const cov_t *v, double *a)
{
    double m[ORD][ORD + 1];
    int i, j, k;
    for (i = 0; i < ORD; i++) {
        for (j = 0; j < ORD; j++)
            m[i][j] = v->c[i + 1][j + 1];
        m[i][ORD] = v->c[0][i + 1];
    }
    for (i = 0; i < ORD; i++) {
        int p = i;
        for (j = i + 1; j < ORD; j++)
            if (fabs(m[j][i]) > fabs(m[p][i]))
                p = j;
        if (fabs(m[p][i]) < 1e-9)
            return 0;
        for (k = 0; k <= ORD; k++) {
            double t = m[i][k];
            m[i][k] = m[p][k];
            m[p][k] = t;
        }
        for (j = 0; j < ORD; j++)
            if (j != i) {
                double f = m[j][i] / m[i][i];
                for (k = i; k <= ORD; k++)
                    m[j][k] -= f * m[i][k];
            }
    }
    for (i = 0; i < ORD; i++)
        if (fabs(m[i][ORD] / m[i][i]) > 7.99)
            return 0;
    for (i = 0; i < ORD; i++)
        a[i] = m[i][ORD] / m[i][i];
    return 1;
}

static uint32_t rng = 1;
static uint32_t rnd(void) { return rng = rng * 1664525u + 1013904223u, rng >> 8; }

static void train(void)
{
    int cap = 1 << 14, m = 0, s, i, a, b, k, K = 1, it;
    cov_t *v = malloc((size_t)cap * sizeof *v);
    int *as = calloc((size_t)cap, sizeof *as);
    for (s = 0; s < NSMP; s++) {
        const smp_t *q = &S[s];
        double least = pow(q->peak * pow(10.0, -ABS_ / 20.0), 2.0);
        int t = 0;
        while (t < q->n && m < cap) {
            int r = q->rate[t / FRAME], i0 = t >> r;
            double x[ORD + NB], e = 0.0;
            for (i = -ORD; i < NB; i++) {
                x[ORD + i] = i0 + i >= 0 ? q->lo[r][i0 + i] : 0.0;
                if (i >= 0)
                    e += x[ORD + i] * x[ORD + i];
            }
            t += NB << r;
            if (e / NB < least)
                continue;
            for (a = 0; a <= ORD; a++)
                for (b = 0; b <= ORD; b++) {
                    double z = 0.0;
                    for (i = 0; i < NB; i++)
                        z += x[ORD + i - a] * x[ORD + i - b];
                    /* the history it will see is a decoded one: some noise in it */
                    v[m].c[a][b] = z + (a == b && a ? e * 1e-4 + NB * 9.0 : 0.0);
                }
            m++;
        }
    }
    memset(predf, 0, sizeof predf);
    for (;;) {
        for (it = 0; it < 14; it++) {
            for (i = 0; i < m; i++) {
                double best = 1e99;
                for (k = 0; k < K; k++) {
                    double r = residual(&v[i], predf[k]);
                    if (r < best) {
                        best = r;
                        as[i] = k;
                    }
                }
            }
            for (k = 0; k < K; k++) {
                cov_t sum;
                int n = 0;
                memset(&sum, 0, sizeof sum);
                for (i = 0; i < m; i++)
                    if (as[i] == k) {
                        double g = 1.0 / residual(&v[i], predf[k]);
                        n++;
                        for (a = 0; a <= ORD; a++)
                            for (b = 0; b <= ORD; b++)
                                sum.c[a][b] += g * v[i].c[a][b];
                    }
                solve(n ? &sum : &v[rnd() % (uint32_t)m], predf[k]);
            }
        }
        if (K >= NP)
            break;
        for (k = 0; k < K; k++)
            for (i = 0; i < ORD; i++)
                predf[k + K][i] = predf[k][i] * (1.0 + (rnd() & 1u ? 0.02 : -0.02)) + (K == 1 ? 1e-4 * (rnd() % 100u) : 0.0);
        K *= 2;
    }
    for (k = 0; k < NP; k++)
        for (i = 0; i < ORD; i++) {
            pred[k][i] = (int16_t)lrint(predf[k][i] * 4096.0);
            predf[k][i] = pred[k][i] / 4096.0;
        }
    free(v);
    free(as);
}

/* ---- a block ---- */
typedef struct {
    int code[NB], rec[NB];
    double err[NB], w, cost;      /* w: the last sample's error before its shaping */
} try_t;

/* x: the block; h, eh, w0: the decoded samples before it, their errors and the last one's w. The decoder's arithmetic (rbs_run) */
static void encode(const double *x, const int *h, const double *eh, double w0, int p, int st, int bits, try_t *o)
{
    int H[ORD + NB], N = 1 << bits, step = steps[st], i, k;
    double E[ORD + NB], g[ORD], q = 1.0;
    for (k = 0; k < ORD; k++) {
        H[k] = h[k];
        E[k] = eh[k];
        g[k] = predf[p][k] * (q *= gam);
    }
    o->cost = 0.0;
    o->w = w0;
    for (i = 0; i < NB && o->cost < 1e15; i++) {
        uint32_t a = 2048u;
        double want = x[i] - hz * o->w, w;
        int c = 0, r;
        for (k = 0; k < ORD; k++) {
            a += (uint32_t)(pred[p][k] * H[ORD + i - 1 - k]);
            want += g[k] * E[ORD + i - 1 - k];
        }
        r = (int32_t)a >> 12;
        if (bits) {
            c = (int)floor(((want - r) * 2.0 / step + N) / 2.0);
            c = c < 0 ? 0 : c > N - 1 ? N - 1 : c;
            r += ((2 * c - N + 1) * step) >> 1;
        }
        r = r > 32767 ? 32767 : r < -32768 ? -32768 : r;
        o->w = w = r - want;
        o->cost += w * w;
        H[ORD + i] = o->rec[i] = r;
        E[ORD + i] = o->err[i] = r - x[i];
        o->code[i] = c;
    }
}

static void pack(smp_t *q)
{
    static const double LOAD[6] = {0.0, 1.6, 1.0, 0.59, 0.34, 0.19};   /* a normal's best step, by the bits */
    int end = q->n + RBS_NT * 8 + RBS_MAX, r = 0, t = 0, i, k, *D[4], no = 0;
    double eh[ORD] = {0.0}, w0 = 0.0, least = pow(q->peak * pow(10.0, -ABS_ / 20.0), 2.0);
    uint8_t *o = q->out = calloc((size_t)q->n * 2 + 4096, 1);
    for (k = 0; k < 4; k++)
        D[k] = calloc((size_t)(end >> k) + NB * 4, sizeof(int));
    while (t < end) {
        int nr = t < q->n ? q->rate[t / FRAME] : r, i0, h[ORD], bp[TRY], bits, st = 0, p = 0;
        double x[ORD + NB], br[TRY], e = 0.0, gain, lim;
        try_t best = {0}, c;
        if (nr != r) {
            o[no++] = 7;
            o[no++] = (uint8_t)nr;
            for (k = 1; k <= RBS_H / 2 && k <= t >> nr; k++)
                D[nr][(t >> nr) - k] = D[r][(t >> r) - 2 * k];
            memset(eh, 0, sizeof eh);
            w0 = 0.0;
            r = nr;
        }
        i0 = t >> r;
        for (k = 0; k < ORD; k++)
            x[k] = h[k] = i0 - ORD + k >= 0 ? D[r][i0 - ORD + k] : 0;
        for (i = 0; i < NB; i++) {
            x[ORD + i] = i0 + i <= q->n >> r ? q->lo[r][i0 + i] : 0.0;
            e += x[ORD + i] * x[ORD + i];
        }
        for (k = 0; k < TRY; k++)
            br[k] = 1e99;
        for (i = 0; i < NP; i++) {
            double z = 0.0;
            int j;
            for (j = 0; j < NB; j++) {
                double a = x[ORD + j];
                for (k = 0; k < ORD; k++)
                    a -= predf[i][k] * x[ORD + j - 1 - k];
                z += a * a;
            }
            for (k = 0; k < TRY && z >= br[k]; k++)
                ;
            if (k < TRY) {
                memmove(br + k + 1, br + k, (size_t)(TRY - 1 - k) * sizeof *br);
                memmove(bp + k + 1, bp + k, (size_t)(TRY - 1 - k) * sizeof *bp);
                br[k] = z;
                bp[k] = i;
            }
        }
        gain = fmax(0.0, 10.0 * log10((e + 1.0) / (br[0] + 1.0)));
        lim = fmax(fmax(e * pow(10.0, -fmin(q0 + QT * gain, QMAX) / 10.0), NB * least), NB * 0.35);
        for (bits = 0; bits <= 5; bits++) {
            best.cost = 1e99;
            for (k = 0; k < TRY; k++) {
                double want = sqrt(br[k] / NB + 0.1) * LOAD[bits];
                int s0 = 0, s;
                while (s0 < RBS_NST - 1 && steps[s0] < want)
                    s0++;
                for (s = bits ? s0 - 4 : 0; s <= (bits ? s0 + 5 : 0); s++) {
                    if (s < 0 || s >= RBS_NST)
                        continue;
                    encode(x + ORD, h, eh, w0, bp[k], s, bits, &c);
                    if (c.cost < best.cost) {
                        best = c;
                        st = s;
                        p = bp[k];
                    }
                }
            }
            if (best.cost <= lim || bits == 5)
                break;
        }
        o[no++] = (uint8_t)(bits | (st & 31) << 3);
        o[no++] = (uint8_t)(st >> 5 | p << 1);
        {
            uint32_t acc = 0;
            int n = 0;
            for (i = 0; i < NB; i++) {
                D[r][i0 + i] = best.rec[i];
                acc |= (uint32_t)best.code[i] << n;
                for (n += bits; n >= 8; n -= 8, acc >>= 8)
                    o[no++] = (uint8_t)acc;
            }
        }
        for (k = 0; k < ORD; k++)
            eh[k] = best.err[NB - ORD + k];
        w0 = best.w;
        t += NB << r;
    }
    q->nout = no;
    for (k = 0; k < 4; k++)
        free(D[k]);
    {   /* what the device's own decoder makes of it, in pieces of every size */
        rbs_dec_t d;
        int16_t z[RBS_MAX];
        q->dec = calloc((size_t)q->n, sizeof *q->dec);
        rbs_start(&d, o);
        for (t = 0; t < q->n;) {
            int m = 1 + t * 7 % RBS_MAX;
            m = m > q->n - t ? q->n - t : m;
            rbs_read(&d, pred, steps, taps, z, m);
            memcpy(q->dec + t, z, (size_t)m * sizeof *z);
            t += m;
        }
        if (d.p > o + no) {
            fprintf(stderr, "rbpack: the decoder read past the end\n");
            exit(1);
        }
    }
}

int main(int argc, char **argv)
{
    static const struct { const char *n; double *v; } OPT[] = {
        {"CYQ", &CYQ}, {"CYG", &CYG}, {"CYH", &CYH}, {"Q0", &Q0}, {"QT", &QT}, {"QMAX", &QMAX}, {"ABS", &ABS_}, {"RL", &RL}, {"GAM", &GAM}};
    const char *raw = 0;
    uint32_t n = NSMP, total = 0;
    FILE *f;
    int i, r, t;
    if (argc < 3) {
        fprintf(stderr, "usage: rbpack KITDIR OUT.rbp [DECODED.raw] [Q0=16 QT= QMAX= ABS= RL= GAM=]\n");
        return 2;
    }
    for (i = 3; i < argc; i++) {
        char *e = strchr(argv[i], '=');
        size_t k;
        if (!e)
            raw = argv[i];
        for (k = 0; e && k < sizeof OPT / sizeof OPT[0]; k++)
            if (strlen(OPT[k].n) == (size_t)(e - argv[i]) && !strncmp(OPT[k].n, argv[i], (size_t)(e - argv[i])))
                *OPT[k].v = atof(e + 1);
    }
    tables();
    for (i = 0; i < NSMP; i++) {
        char path[1024];
        snprintf(path, sizeof path, "%s/%s.aif", argv[1], NAMES[i]);
        if (read_aiff(path, &S[i])) {
            fprintf(stderr, "rbpack: %s: not a 16-bit mono AIFF\n", path);
            return 1;
        }
        for (r = 0; r < 4; r++)
            S[i].lo[r] = decimate(S[i].x, S[i].n, r);
        pick_rates(&S[i]);
    }
    train();
    for (i = 0; i < NSMP; i++) {
        const int cy = !strcmp(NAMES[i], "TR808CY");
        double e = 0.0, s = 0.0;
        q0 = cy ? CYQ : Q0;
        gam = cy ? CYG : GAM;
        hz = cy ? CYH : 0.0;
        pack(&S[i]);
        for (t = 0; t < S[i].n; t++) {
            double d = S[i].dec[t] - S[i].x[t];
            e += d * d;
            s += S[i].x[t] * S[i].x[t];
        }
        total += (uint32_t)S[i].nout;
        printf("%-10s %6d samples -> %6d bytes, %4.2f bits a sample, error %5.1f dB under it\n", NAMES[i], S[i].n,
               S[i].nout, S[i].nout * 8.0 / S[i].n, 10.0 * log10(s / (e + 1e-9)));
    }
    printf("total %u bytes\n", total);
    if (!(f = fopen(argv[2], "wb")))
        return 1;
    fwrite("RBP1", 1, 4, f);
    fwrite(&n, 4, 1, f);
    fwrite(pred, sizeof pred, 1, f);
    fwrite(steps, sizeof steps, 1, f);
    fwrite(taps, 8 * sizeof taps[0], 1, f);
    for (i = 0; i < NSMP; i++) {
        char name[16] = {0};
        uint32_t v[2] = {(uint32_t)S[i].n, (uint32_t)S[i].nout};
        strncpy(name, NAMES[i], sizeof name - 1);
        fwrite(name, 16, 1, f);
        fwrite(v, 8, 1, f);
    }
    for (i = 0; i < NSMP; i++)
        fwrite(S[i].out, 1, (size_t)S[i].nout, f);
    fclose(f);
    if (raw && (f = fopen(raw, "wb"))) {
        for (i = 0; i < NSMP; i++)
            fwrite(S[i].dec, 2, (size_t)S[i].n, f);
        fclose(f);
    }
    return 0;
}
