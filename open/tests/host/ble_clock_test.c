/* SPDX-License-Identifier: GPL-3.0-only */
/* Bluetooth MIDI clock in (ble/ble_clock.c bj_hold): ticks sent evenly, received in batches at each connection
 * interval, are let out evenly again, from the first beat on. Also when the sender's stamps start wrong, or its clock jumps. */
#include <stdint.h>
#include <math.h>
#include <stdio.h>
#define RING_PUBLISH() ((void)0)
#include "../../firmware/src/ble/ble_clock.c"

static int run(const char *name, uint32_t itv, uint32_t start_ts0, uint32_t jump_at, uint32_t settle, int worst_ok)
{
    static bj_t s;
    uint32_t k, raw, lo = ~0u, hi = 0, off = 5000u;
    const double per = 60000.0 / 120.0 / 24.0;        /* 120 BPM */
    s.have = 0;
    if (start_ts0)
        (void)bj_hold(&s, 100000u, 0u, itv + 4u, &raw);           /* a Start stamped 0 */
    for (k = 0; k < 48u * 30u; k++) {
        uint32_t sent = 100000u + (uint32_t)(k * per), at = (sent / itv + 1u) * itv + 3u, out;
        if (jump_at && k == jump_at)
            off += 3000u;                               /* the sender's clock set */
        out = at + bj_hold(&s, at, (sent + off) & 8191u, itv + 4u, &raw);
        if (sent - 100000u >= settle && (!jump_at || k < jump_at || k > jump_at + 170u)) {
            uint32_t d = out - sent;
            lo = d < lo ? d : lo;
            hi = d > hi ? d : hi;
        }
    }
    printf("%s, %u ms interval: ticks %u..%u ms after their time\n", name, itv, lo, hi);
    return hi - lo > (uint32_t)worst_ok;
}

/* the radio sends some packets again, an interval later each time: the beats stay put */
static uint32_t rs;
static double rnd(void) { rs = rs * 1103515245u + 12345u; return (double)(rs >> 16 & 32767u) / 32768.0; }
static int radio(int again, double worst_sd)
{
    double per = 60000.0 / 120.0 / 24.0, sq = 0.0, first = 0.0, mean = 0.0, sd;
    int n = 0, run, nm = 0;
    for (run = 0; run < 40; run++) {
        static bj_t s;
        double last = 0.0, prev = 0.0;
        uint32_t k, raw;
        s.have = 0;
        rs = 77u + (uint32_t)run;
        for (k = 0; k < 24u * 60u; k++) {
            double w = 100000.0 + k * per, at = (floor((w + rnd()) / 30.0) + 1.0) * 30.0, d;
            while (rnd() * 100.0 < again)
                at += 30.0;
            last = at = at < last ? last : at;
            d = at + bj_hold(&s, (uint32_t)at, ((uint32_t)w + 3000u) & 8191u, 34u, &raw) - w;
            if (k % 24u)
                continue;
            if (!k)
                first += d / 40.0;
            else if (k > 24u)
                sq += (d - prev) * (d - prev), n++;
            mean += d;
            nm++;
            prev = d;
        }
    }
    sd = sqrt(sq / n);
    printf("%d %% of the packets again: a beat's length off by %.1f ms (rms), %.0f ms after the sender, the first beat %.0f\n",
           again, sd, mean / nm, first);
    return sd > worst_sd;
}

/* a Start up to 35 ms late on its way (the link was idle), let out as the firmware does, by bj_due, each ms: how far the
 * length of any of the first eight beats is off. pause: a clock ran before, so many s ago (0: none) */
static int first_beats(uint32_t bpm, uint32_t itv, uint32_t pause, double worst_ok)
{
    double worst = 0.0;
    int run;
    for (run = 0; run < 200; run++) {
        static struct { uint32_t at, ts; } q[240];
        static bj_t s;
        const double per = 60000.0 / bpm / 24.0;
        double last = 0.0;
        uint32_t w = 0, r = 0, k = 0, t, raw, late = (uint32_t)(run * 35 / 199), beat = 0;
        s.have = 0;
        rs = 901u + (uint32_t)run;
        for (t = 0; pause && t < 100u; t++) {
            double x = 100000.0 - pause * 1000.0 - 100.0 * per + t * per;
            uint32_t at = (uint32_t)((floor((x + rnd()) / itv) + 1.0) * itv);
            (void)bj_hold(&s, at, ((uint32_t)x + 3000u) & 8191u, itv + 4u, &raw);
        }
        for (t = 100000u; r < 193u; t++) {
            while (k < 240u) {                          /* what has come by now, in order */
                double x = 100007.0 + run % 5 + k * per, at = (floor((x + rnd()) / itv) + 1.0) * itv + (k ? 0u : late);
                at = at < last ? last : at;
                if (at > t)
                    break;
                last = at;
                (void)bj_hold(&s, t, ((uint32_t)x + 3000u) & 8191u, itv + 4u, &raw);
                q[w].at = t;
                q[w++].ts = ((uint32_t)x + 3000u) & 8191u;
                k++;
            }
            while (r < w && bj_due(&s, t, q[r].at, q[r].ts)) {
                if (r % 24u == 0u) {
                    double d = fabs((double)(t - beat) - 24.0 * per);
                    if (r && d > worst)
                        worst = d;
                    beat = t;
                }
                r++;
            }
        }
    }
    printf("a Start up to 35 ms late, %u BPM, %u ms, a pause of %u s: a beat's length off by %.1f ms at most\n", bpm, itv,
           pause, worst);
    return worst > worst_ok;
}

/* the radio gone for up to `gone` ms every few seconds, then everything at once: with the ticks played ahead (go) the
 * beats stay put, none is lost or doubled, and the tempo may change on the way (to bpm2, half way) */
static int gaps(uint32_t bpm, uint32_t bpm2, uint32_t itv, uint32_t gone, int go, double worst_ok)
{
    double worst = 0.0;
    int run, wrong = 0, full = 0;
    for (run = 0; run < 60; run++) {
        static struct { double x; uint32_t at, ts; } q[2400];
        static uint32_t out[2400];
        static bj_t s;
        static bf_t f;
        const uint32_t total = 24u * 90u;
        double x = 100007.0 + run, last = 0.0, dark = 97000.0,       /* (the first gap 1 s on) */
               dark_to = 0.0, ref = 0.0;
        uint32_t w = 0, r = 0, n = 0, k, t, raw;
        s.have = 0;
        bf_stop(&f, &s);
        rs = 4001u + (uint32_t)run;
        for (k = 0; k < total; k++) {
            double at = (floor((x + rnd()) / itv) + 1.0) * itv;
            if (at > dark + 4000.0 && k < total - 480u) {
                dark = at + 4000.0 * rnd();
                dark_to = dark + gone * rnd();
            }
            if (at >= dark && at < dark_to)
                at = dark_to;
            q[k].x = x;
            q[k].at = (uint32_t)(last = at < last ? last : at);
            q[k].ts = ((uint32_t)x + 3000u) & 8191u;
            x += 60000.0 / (k < total / 2u ? bpm : bpm2) / 24.0;
        }
        for (t = 100000u; t < (uint32_t)x + 1500u; t++) {
            int got = 1;
            for (; w < total && q[w].at <= t; w++)
                if (w - r < 64u)                    /* (ble_fm1.c BCQ_IN) */
                    (void)bj_hold(&s, t, q[w].ts, itv + 4u, &raw);
                else
                    full++;
            while (got) {
                got = 0;
                if (r < w && ((go && bf_played(&f, &s, t, q[r].ts)) || bj_due(&s, t, q[r].at, q[r].ts))) {
                    got = 1;
                    if ((!go || bf_tick(&f, &s, t, q[r].ts)) && n < 2400u)
                        out[n++] = t;
                    r++;
                } else if (go && w < total && bf_miss(&f, &s, t) && n < 2400u) {
                    got = 1;
                    out[n++] = t;
                }
            }
        }
        wrong += n != total;
        for (k = 48u; k < n && k < total; k += 24u) {      /* each beat against its own time, from the third on */
            double d = out[k] - q[k].x;
            if (k == 48u)
                ref = d;
            if (fabs(d - ref) > worst && !(k >= total / 2u && k < total / 2u + 48u && bpm != bpm2))
                worst = fabs(d - ref);
        }
    }
    printf("the radio gone for up to %u ms, %u to %u BPM, %u ms%s: a beat off by %.0f ms at most, %d runs with a tick too many or "
           "too few\n", gone, bpm, bpm2, itv, go ? "" : ", nothing played ahead", worst, wrong);
    return go && (worst > worst_ok || wrong || full);
}

/* a link that carries one message an interval at the most, `miss` % of the intervals lost and now and then a stretch of
 * them, a sender that queues `room` messages, drops what comes past them, and stamps a tick in 300 up to 15 ms late */
static int jam(uint32_t bpm, uint32_t itv, uint32_t miss, uint32_t room, double worst_ok)
{
    double worst = 0.0;
    int run, wrong = 0, lost = 0, most = 0;
    for (run = 0; run < 60; run++) {
        static struct { uint32_t at, ts; } q[2400];
        static uint32_t out[2600], sts[2400];
        static double sx[2400];
        static bj_t s;
        static bf_t f;
        const uint32_t total = 24u * 90u;
        uint32_t w = 0, r = 0, n = 0, k = 0, sr = 0, sn = 0, t, raw, dark = 0;
        double x0 = 100007.0 + run, per = 60000.0 / bpm / 24.0, ref = 0.0;
        s.have = 0;
        bf_stop(&f, &s);
        rs = 7001u + (uint32_t)run;
        for (t = 100000u; t < (uint32_t)(x0 + per * total) + 3000u; t++) {
            int got = 1;
            for (; k < total && x0 + per * k <= t; k++) {
                if (sn - sr >= room && k < total - 1u) {
                    lost++;
                    continue;
                }
                sx[sn] = x0 + per * k;
                sts[sn] = ((uint32_t)(sx[sn] + (k > 48u && rnd() < 1.0 / 300.0 ? 15.0 * rnd() : 0.0)) + 3000u) & 8191u;
                sn++;
            }
            if (t % itv == 0u && t >= dark) {
                if (t > 104000u && rnd() < 0.002)
                    dark = t + (uint32_t)(400.0 * rnd());
                else if (rnd() * 100.0 >= miss && sr < sn) {
                    q[w].at = t;
                    q[w].ts = sts[sr++];
                    (void)bj_hold(&s, t, q[w++].ts, itv + 4u, &raw);
                    if ((int)(sn - sr) > most)
                        most = (int)(sn - sr);
                }
            }
            while (got) {
                got = 0;
                if (r < w && (bf_played(&f, &s, t, q[r].ts) || bj_due(&s, t, q[r].at, q[r].ts))) {
                    got = 1;
                    if (bf_tick(&f, &s, t, q[r].ts) && n < 2600u)
                        out[n++] = t;
                    r++;
                } else if (r < w || w < sn || k < total) {
                    if (bf_miss(&f, &s, t) && n < 2600u) {
                        got = 1;
                        out[n++] = t;
                    }
                }
            }
        }
        wrong += n < total || n > total + 60u;               /* (played on while the last ones, a queue full, are under way) */
        for (k = 48u; k < n && k < total; k += 24u) {
            double d = out[k] - (x0 + per * k);
            if (k == 48u)
                ref = d;
            if (fabs(d - ref) > worst)
                worst = fabs(d - ref);
        }
    }
    printf("%u BPM through one message each %u ms, %u %% lost, a queue of %u: up to %d behind, %d dropped, a beat off by %.0f ms at "
           "most, %d runs with a beat too many or too few\n", bpm, itv, miss, room, most, lost, worst, wrong);
    return worst > worst_ok || wrong;
}

int main(void)
{
    int bad = 0;
    bad += jam(100, 15, 10, 30, 25);
    bad += jam(120, 15, 20, 30, 25);
    bad += jam(140, 15, 10, 30, 40);
    bad += jam(140, 15, 20, 30, 45);
    bad += jam(174, 15, 20, 20, 40);
    bad += gaps(120, 120, 15, 600, 0, 0);
    bad += gaps(120, 120, 15, 600, 1, 25);
    bad += gaps(100, 100, 30, 600, 1, 25);
    bad += gaps(140, 140, 15, 600, 1, 25);
    bad += gaps(140, 140, 15, 850, 1, 25);
    bad += gaps(120, 126, 15, 300, 1, 25);
    bad += gaps(174, 90, 15, 300, 1, 25);
    bad += first_beats(100, 15, 0, 12);
    bad += first_beats(120, 15, 0, 9);
    bad += first_beats(140, 15, 0, 9);
    bad += first_beats(120, 30, 0, 9);
    bad += first_beats(120, 15, 5, 9);
    bad += first_beats(120, 30, 40, 9);
    bad += run("even stamps", 15, 0, 0, 3500, 3);
    bad += run("even stamps", 30, 0, 0, 3500, 3);
    bad += run("Start stamped 0", 30, 1, 0, 1500, 3);
    bad += run("the sender's clock jumps", 30, 0, 700, 3500, 6);
    bad += radio(0, 2.0);
    bad += radio(5, 5.0);
    bad += radio(10, 6.0);
    if (bad)
        printf("FAIL %d\n", bad);
    return bad != 0;
}
