/* SPDX-License-Identifier: GPL-3.0-only */
/* The USB audio input (usb.c, FELUCCA_UAC) against clocks that do not agree: the FM-1's I2S renders
 * 512-frame halves (two 256-frame blocks back to back) at RATE_IN while the host takes a 1 ms packet
 * of the 44.1 pattern by its own clock. A 1 kHz sine goes in; after 20 s of settling it must come
 * out at 1 kHz by the host's clock (the resampler took up the difference), clean, with no packet
 * short of frames and the ring's low point near UA_MID. X0X's I2S runs at ~44,145..44,180 Hz.
 * Also with frames the device missed (no packet queued in time; macOS saw 7 % at 2 kHz, none since the 10 kHz polls; 10 channels leave room for 2 %): the packets after
 * repay them (frames owed by the USB frame number), so the host still gets 44.1 kHz. */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define RING_PUBLISH() __asm__ volatile("" ::: "memory")
#define FELUCCA_UAC 1
#ifndef UAC_CH
#define UAC_CH 10u               /* ReBorn-1: main L R + 8 stems, the ring as x0x.c sizes it */
#define UA_N 1216u
#define UA_PRIME 540u
#define UA_MID 320
#endif
static void fm1_delay_ms(uint32_t ms) { (void)ms; }
static uint32_t frame_no;                            /* the host's USB frame number */
#define UAC_FRAME() (frame_no & 0x7FFu)
#include "usb.c"

static int16_t outL[44100 * 40];
#if UAC_CH > 2
static int16_t outS[UAC_CH - 2u][44100 * 40];   /* each stem channel, as it came out */
#endif

/* load: a render's share of its half. The block's frames reach the ring when it is rendered, not when it starts: at
 * 90 % the ring gives ~230 frames before the first. Heavy: every 9th half takes 20 % longer than its time, and the
 * ones after it start late and catch up (main_fm1.c fm1_alnk0_irq). */
static int run(double rate_in, int miss_pct, double load, int heavy)
{
    double half = 512.0 / rate_in, due = 0, cost = 0;    /* due: when this half's DMA turn began */
    int b = 0;
    long halves = 0;
    long missed = 0;
    uint32_t over_early = 0;
    double t_in = 0, t_out = 0, ph = 0, err = 0, sig = 0, f, w;
    static int32_t blk[512];
    long nout = 0, a = 44100L * 20, i, zc = 0;
    uint32_t under_settled = 0;
    memset(&uac, 0, sizeof uac);
    uac.stem_scale = 32768.0f;                       /* a stem's 1.0 = the 24-bit main's full scale >> 8 */
    memset(&usb, 0, sizeof usb);
    ua_w = ua_r = 0;
    usb.config = 1;
    uac.alt = 1;
    uac.flowing = 1;
    uac.fill_lo = 0xFFFFFFFFu;
    frame_no = 0;
    srand(1);
    while (t_out < 40.0) {
        if (t_in <= t_out) {                             /* a half: two blocks, back to back */
            int k;
            if (b == 0) {                                /* it starts: the first block's step */
                cost = (heavy && ++halves % 9 == 0 ? 1.2 : load) * half;
                uac_render_start();
                uac_block();
                b = 1;
                t_in += cost / 2;
                continue;
            }
            {                                            /* a block is done */
                static float st[256];
                for (k = 0; k < 256; k++, ph += 1000.0 / rate_in) {
                    blk[2 * k] = blk[2 * k + 1] = (int32_t)(sin(2 * M_PI * ph) * 0.5 * 8388607.0) & ~0xFF;
                    st[k] = (float)(blk[2 * k] >> 8) / 32768.0f;
                }
#if UAC_CH > 2
                {   /* the stems: the same signal, in stretches like the engine's events, mono and pairs */
                    uint32_t at = 0, cut = 37u + (uint32_t)(ph * 7.0) % 150u;
                    while (at < 256u) {
                        uint32_t m = at < cut && cut < 256u ? cut - at : 256u - at;
                        uac_stem(2, 1, st + at, 0, 1.0f, 1.0f, m);
                        uac_stem(3, 1, st + at, 0, -1.0f, -1.0f, m);
                        uac_stem(4, 2, st + at, st + at, 1.0f, 1.0f, m);
                        uac_stem(6, 2, 0, 0, 1.0f, 1.0f, m);          /* silent */
                        uac_stem(8, 2, st + at, st + at, 0.5f, 0.5f, m);
                        uac_stem(10, 1, st + at, 0, 1.0f, 1.0f, m);
                        at += m;
                    }
                }
#endif
                uac_tap(blk, 256);
            }
            if (b == 1) {
                uac_block();
                b = 2;
                t_in += cost / 2;
            } else {
                b = 0;
                due += half;
                if (t_in < due)
                    t_in = due;
            }
        } else {                                         /* the host's 1 ms frame */
            int16_t d[UA_MAXF * UAC_CH + 1u] __attribute__((aligned(4)));
            uint32_t n, u = uac.underruns, k, c;
            frame_no++;
            if (rand() % 100 < miss_pct) {               /* the device queued too late: the host's IN */
                missed++;                                /* token found nothing, an empty frame */
                t_out += 0.001;
                continue;
            }
            n = uac_packet(d);
            if (t_out <= 10.0)
                over_early = uac.overruns;
            if (t_out > 10.0 && uac.underruns != u)
                under_settled++;
            for (k = 0; k < n && nout < 44100L * 40; k++) {
#if UAC_CH > 2
                for (c = 0; c + 2u < UAC_CH; c++)
                    outS[c][nout] = d[k * UAC_CH + 2u + c];
#endif
                outL[nout++] = d[k * UAC_CH];
            }
            t_out += 0.001;
        }
    }
    for (i = a + 1; i < nout; i++)
        zc += (outL[i - 1] < 0) != (outL[i] < 0);
    f = zc / 2.0 / ((nout - a) / 44100.0);
    w = 2 * M_PI * f / 44100.0;
    for (i = a + 2; i < nout; i++) {                     /* a sine's next sample from the two before */
        double pred = 2 * cos(w) * outL[i - 1] - outL[i - 2];
        err += (outL[i] - pred) * (outL[i] - pred);
        sig += (double)outL[i] * outL[i];
    }
#if UAC_CH > 2
    {   /* every stem on the main's frames: bass 1 = L, bass 2 = -L, 808 = L L, 909 silent, FX = L/2, break = L */
        long bad = 0;
        for (i = a; i < nout; i++) {
            int m = outL[i];
            bad += abs(outS[0][i] - m) > 1 || abs(outS[1][i] + m) > 1 || abs(outS[2][i] - m) > 1 ||
                   abs(outS[3][i] - m) > 1 || outS[4][i] || outS[5][i] ||
                   abs(outS[6][i] - m / 2) > 1 || abs(outS[7][i] - m / 2) > 1 || abs(outS[8][i] - m) > 1;
        }
        printf("  stems: %ld of %ld frames off the main's\n", bad, nout - a);
        if (bad)
            return 0;
    }
#endif
    printf("  load %.0f %%%s, %d %% frames missed:", load * 100, heavy ? " and heavy halves" : "", miss_pct);
    printf("  in %.0f Hz: out %.3f Hz, residual %.1f dB, %u short packets after 10 s, low point %u (UA_MID %d), %u dropped (%u after 10 s)\n",
           rate_in, f, 10 * log10(err / sig), under_settled, uac.fill_min, UA_MID, uac.overruns,
           uac.overruns - over_early);
    return (miss_pct ? uac.overruns - over_early : uac.overruns) == 0 && fabs(f - 1000.0) < 0.05 && 10 * log10(err / sig) < -70.0 && under_settled == 0 &&
           uac.fill_min > UA_MID / 2u && uac.fill_min < 2u * UA_MID;
}

/* An autosave: `erases` flash sectors of 45 ms each, back to back, in silence. Nothing renders meanwhile, the
 * packets are uac_off_packet's, and the half that waited comes as soon as the erase ends. The host must get its
 * 44.1 frames every ms all along, nothing dropped or short, and the sound that starts 0.3 s later at its own
 * pitch: the ring's low point is back at UA_MID and the resampler's step has not moved. */
/* miss: the packets each erase loses (interrupts off and nothing polling); play: ms from the last erase
 * to the first sound */
static int run_erase(int erases, int fit, int miss, int play)
{
    double t_in = 0, half = 512.0 / 44145.0, bend = 0;
    long nout = 0, ms, want;
    int gap = 0, k, b, bad = 0;
    float step0 = 0;
    static int32_t blk[512];
    int16_t d[UA_MAXF * UAC_CH + 1u] __attribute__((aligned(4)));
    uint32_t over = 0, under = 0, i;
    memset(&uac, 0, sizeof uac);
    memset(&usb, 0, sizeof usb);
    memset(ua_ring, 0, sizeof ua_ring);
    ua_w = ua_r = 0;
    usb.config = uac.alt = uac.flowing = 1;
    uac.fill_lo = 0xFFFFFFFFu;
    frame_no = 0;
    for (ms = 0; ms < 40000; ms++) {
        int in = ms - 30003, off = in >= 0 && in < 60 * erases, lost = off && in % 60 >= 45 && in % 60 < 45 + miss;
        while (!off && t_in <= ms * 0.001) {
            uint32_t g = gap;
            if (g)
                gap = g == 1 ? 2 : 0;
            uac_render_start();
            if (g && fit)
                uac_refit();
            for (b = 0; b < 2; b++) {
                uac_block();
                for (k = 0; k < 512; k++)
                    blk[k] = g == 1u || ms < 30003 + 60 * erases + play ? 0 : 1 << 20;   /* (main_fm1.c: that half is silent) */
                uac_tap(blk, 256);
            }
            t_in += half;
            if (g == 1u)                                 /* the DMA ran on: the halves that passed are gone */
                while (t_in <= ms * 0.001)
                    t_in += half;
        }
        if (ms == 30000)
            step0 = uac.rs_step, over = uac.overruns, under = uac.underruns;
        frame_no++;
        if (lost)
            continue;
        if (off) {
            gap = 1;
            i = uac_off_packet(d, UAC_FRAME(), 0);
            for (k = 0; k < (int)(i * UAC_CH); k++)
                bad += d[k] != 0;
        } else
            i = uac_packet(d);
        nout += i;
        want = (ms + 1) * 441 / 10;
        if (!miss)
            bad += nout != want;
        else if (ms > 30003 + 60 * erases + 500)         /* (owed at first; all paid back half a second later) */
            bad += nout != want;
        if (ms > 30000 && fabs(uac.rs_step - step0) > bend)
            bend = fabs(uac.rs_step - step0);
    }
    bad += uac.overruns != over || uac.underruns != under;
    printf("  %d erases, %d packets lost each, sound after %d ms%s: %d faults, %u dropped, %u short, pitch bent %.2f cents at most\n", erases, miss, play,
           fit ? "" : " (no refit)", bad, uac.overruns - over, uac.underruns - under, bend * 1731.0);
    return !bad && bend * 1731.0 < 2.0;
}

/* a skin's mark while it plays: the packets uac_erase_poll(1) sends are uac_packet's to the bit, whatever the ring's place and
 * fill, and leave everything as it would */
static int run_live(void)
{
    static int16_t a[UA_MAXF * UAC_CH + 1u] __attribute__((aligned(4))), b[UA_MAXF * UAC_CH + 1u] __attribute__((aligned(4)));
    uint8_t was[sizeof uac], one[sizeof uac];
    static int16_t put[200u * UAC_CH];
    int t, bad = 0, shorts = 0, wraps = 0;
    uint32_t i, r, na, nb;
    srand(7);
    for (t = 0; t < 200000; t++) {
        for (i = 0; t % 1000 == 0 && i < UA_N * UAC_CH; i++)
            ua_ring[i] = (int16_t)(rand() ^ rand() << 5);
        memset(&uac, 0, sizeof uac);
        uac.go = t % 50 != 0;
        uac.havef = 1;
        uac.lastf = (uint16_t)(rand() & 0x7FF);
        uac.acc = 10u + (uint32_t)(rand() % 3000);           /* (a packet has a frame at least) */
        for (i = 0; i < UAC_CH; i++)
            uac.last[i] = (int16_t)rand();
        frame_no = uac.lastf + (uint32_t)(rand() % 20);
        ua_r = r = (uint32_t)rand();
        ua_w = r + (uint32_t)(rand() % 4 ? rand() % (int)UA_N : rand() % 60);
        memset(a, 0, sizeof a);
        memset(b, 0, sizeof b);
        memcpy(was, &uac, sizeof uac);
        na = uac_packet(a);
        memcpy(one, &uac, sizeof uac);
        i = ua_r;
        memcpy(&uac, was, sizeof uac);
        ua_r = r;
        uac_live_take(put, 200u);
        nb = uac_off_packet(b, UAC_FRAME(), 1);
        shorts += uac.underruns != 0;
        wraps += r % UA_N + nb > UA_N;
        bad += na != nb || memcmp(a, b, na * UAC_FB) || i != ua_r || (uac.go && memcmp(one, &uac, sizeof uac));
    }
    printf("  a mark while it plays: 200000 packets, %d over the ring's end, %d short: %d differ\n", wraps, shorts, bad);
    return !bad && shorts && wraps;
}

int main(void)
{
    int ok = run(44145.0, 0, 0.12, 0) & run(44100.0, 0, 0.12, 0) & run(44300.0, 0, 0.12, 0) &
             run(44145.0, 2, 0.12, 0) & run(44300.0, 2, 0.12, 0) &
             run(44145.0, 0, 0.6, 0) & run(44145.0, 0, 0.9, 0) & run(44145.0, 0, 0.9, 1) & run(44145.0, 2, 0.9, 1);
    int n;
    for (n = 1; n <= 7; n++)
        ok &= run_erase(n, 1, 0, 300);
    for (n = 1; n <= 7; n++)
        ok &= run_erase(n, 1, n < 4 ? 6 / n : 1, 0) & run_erase(n, 1, n < 4 ? 6 / n : 1, 60) &
              run_erase(n, 1, n < 4 ? 6 / n : 1, 300);
    ok &= run_live();
    (void)run_erase(1, 0, 0, 300);
    (void)run_erase(3, 0, 0, 300);
    printf(ok ? "uac: ok\n" : "uac: FAILED\n");
    return !ok;
}
