/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal */
/* Bluetooth MIDI clock (radio.c): the hold of the transport coming in, and the clock's ring going out.
 * Pure: the caller gives the times; the caller defines RING_PUBLISH. Host test: tests/ble_clock_test.c */

/* ---- in: how long a transport message waits. Its lateness (rel) counts from the quickest message seen (the two
 * clocks' offset); it is let out at its sent time plus the lateness allowed (at most BJ_MAX): never under `least`, the
 * link's interval and a little (ReBorn-1: known from the first message, so the first beats are not early against the
 * rest), and what two of the last BJ_WIN seconds needed. ReBorn-1: of each second its latest message is left out, a
 * single packet sent twice by the radio, and of the seconds the latest one, a sender's one stall: each moved every beat
 * after it. Once raised, the allowance comes down a ms each BJ_DOWN ms (steps 1 % short meanwhile), or the beats
 * wandered with the packets the radio repeats; over BJ_NEAR too much, a ms each 8. A DAW's clock, sent up to ~100 ms
 * early all the time, keeps its hold. */
#define BJ_MAX 120u                              /* a DAW schedules its clock ahead (Logic, Live: ~100 ms) and macOS
                                                  * sends each tick at once with its future time: they come up to
                                                  * that much early; held to their times, the steps are as even as
                                                  * over USB, a constant ~0.1 s later (a DAW's clock delay setting) */
#define BJ_WIN 8u
#define BJ_DOWN 100u
#define BJ_NEAR 40u
#define BJ_FAR 8u
/* ReBorn-1: a pause up to BJ_KEEP ms keeps the offset known from before it, unless the first message after it says it is
 * another (more than BJ_SAME off): a Start is often a packet late, and was then taken for the offset, the first beat
 * coming up to 33 ms behind the rest. The rest now follow the first beat, and come back to their usual hold 1 % at a
 * time. (Two crystals drift apart by a few ms a minute at the most.) */
#define BJ_KEEP 60000u
#define BJ_SAME 60u
typedef struct {
    uint32_t base, late, t, creep, sec, down;
    uint32_t low;                                /* the least late of the run of messages past BJ_MAX, */
    uint8_t far;                                 /* and how many there are (BJ_FAR: the offset was wrong) */
    volatile uint8_t fresh;                      /* a pause: what was played ahead before it no longer counts */
    volatile uint8_t sure;                       /* an even clock goes on by itself (bf_t): a late tick is nothing to wait for */
    uint8_t have, at, first, top[BJ_WIN];        /* top: each second's most late but one; first: this second's most late */
} bj_t;
static void bj_forget(bj_t *s)
{
    uint32_t i;
    for (i = 0; i < BJ_WIN; i++) {
        s->top[i] = 0;
        RING_PUBLISH();
    }
    s->first = 0;
    s->far = 0;
}
/* the wait for a message sent at ts (13 bits) arriving now; *raw: its lateness before the cap (the log) */
static uint32_t bj_hold(bj_t *s, uint32_t now, uint32_t ts, uint32_t least, uint32_t *raw)
{
    uint32_t diff = (now - ts) & 8191u, rel, most, one, two, i, began = 0;
    if (least > BJ_MAX)
        least = BJ_MAX;
    if (!s->have || now - s->t > 2000u) {        /* the first, or after a pause: the offset afresh, or as it was */
        if (!s->have || now - s->t > BJ_KEEP || ((diff - s->base + BJ_SAME) & 8191u) > 2u * BJ_SAME)
            s->base = diff;
        s->late = least;
        s->creep = s->sec = s->down = now;
        bj_forget(s);
        s->sure = 0;
        s->have = s->fresh = began = 1;
    }
    s->t = now;
    if (now - s->creep >= 1000u) {               /* (the two crystals drift: the offset may grow; a quicker one
                                                  * sets it back at once) */
        s->base = (s->base + 1u) & 8191u;
        s->creep = now;
    }
    rel = (diff - s->base) & 8191u;
    if (rel >= 4096u) {                          /* quicker than any yet: the offset. ReBorn-1: what is let out goes on */
        s->base = diff;                          /* from where it was (the first one was late, not this one early), and */
        rel = 8192u - rel;                       /* comes down as after any rise */
        s->late = s->late + rel <= BJ_MAX ? s->late + rel : least;
        s->down = now;
        rel = 0;
    } else if (began && rel > s->late && rel <= BJ_MAX) {
        s->late = rel;                           /* the first, known to be late: the beats start from it */
    }
    *raw = rel;
    /* every one past the cap is no lateness but a wrong offset (a Start stamped 0, a sender whose clock jumped):
     * nothing was held then, for as long as the clock ran, and the beats came as the packets did */
    if (rel <= BJ_MAX || s->sure) {
        s->far = 0;
    } else {
        s->low = s->far && s->low < rel ? s->low : rel;
        if (++s->far >= BJ_FAR) {
            s->base = (s->base + s->low) & 8191u;
            rel -= s->low;
            bj_forget(s);
            s->late = least;
        }
    }
    if (rel > BJ_MAX)
        rel = BJ_MAX;
    if (s->sure && rel > s->late)
        rel = s->late;
    if (now - s->sec >= 1000u) {                 /* a new second */
        s->at = (uint8_t)((s->at + 1u) % BJ_WIN);
        s->top[s->at] = 0;
        s->first = 0;
        s->sec = now;
    }
    if (rel > s->first) {
        s->top[s->at] = s->first;
        s->first = (uint8_t)rel;
    } else if (rel > s->top[s->at]) {
        s->top[s->at] = (uint8_t)rel;
    }
    for (one = two = 0, i = 0; i < BJ_WIN; i++) {
        if (s->top[i] > one) {
            two = one;
            one = s->top[i];
        } else if (s->top[i] > two) {
            two = s->top[i];
        }
    }
    most = two > least ? two : least;
    if (s->late <= most) {
        s->late = most;
        s->down = now;
    } else {
        uint32_t each = s->late - most > BJ_NEAR ? 8u : BJ_DOWN, d = (now - s->down) / each;
        if (d) {
            s->late -= d < s->late - most ? d : s->late - most;
            s->down += d * each;
        }
    }
    return s->late > rel ? s->late - rel : 0u;   /* (the one left out: at once) */
}

/* ReBorn-1: is a message sent at ts, here at `at`, due? By the offset as it is known now: a quicker one may have come
 * since, and the one waiting is then due sooner (the first of a clock most of all) */
static int bj_due(const bj_t *s, uint32_t now, uint32_t at, uint32_t ts)
{
    uint32_t rel = ((at - ts) - s->base) & 8191u, late = s->late, wait;
    wait = rel >= 4096u ? late : late > rel ? late - rel : 0u;
    return now - at >= (wait < BJ_MAX ? wait : BJ_MAX);
}

/* ReBorn-1: the radio can lose sight of the other side for half a second (a busy band, a hand over the FM-1), or carry
 * less than a quick clock sends; the ticks then come late, in a heap or for as long as the sender's queue is full, and
 * a sender whose queue is full drops some. The beats stood still, jumped and lost their place. A clock that has run
 * evenly for BF_SURE ticks goes on by itself instead: a tick BF_LATE ms over its time is played as if it had come, for
 * as long as anything has come in the last BF_QUIET ms, and the real one is left out when it does come. One that comes
 * more than BJ_MAX late is known by its stamp, so those dropped before it do not count as still to come. Up to
 * BF_ODD - 1 uneven ticks in a row are the sender's stumble, more another tempo. Everything here runs where the ticks
 * are taken out. */
#define BF_SURE 12u
#define BF_LATE 6u
#define BF_QUIET 900u
#define BF_OWE 200u
#define BF_ODD 3u
#define BF_MASK ((8192u << 8) - 1u)
typedef struct {
    uint32_t next, per;                          /* the sender's time of the next tick, a tick's length: ms x 256 */
    uint8_t even, owed, odd;                     /* even ticks in a row; played ahead of their coming; uneven ones */
} bf_t;
static void bf_stop(bf_t *f, bj_t *s) { f->even = f->owed = f->odd = s->sure = 0; }
/* how many ticks the one sent at ts is past the oldest owed (the next one, with none owed), and *e, how far from there */
static int32_t bf_place(const bf_t *f, uint32_t ts, int32_t *e)
{
    int32_t d = (int32_t)(((ts << 8) - f->next + f->owed * f->per) << 11) >> 11, per = (int32_t)f->per, k;
    k = (d + (d < 0 ? -per : per) / 2) / per;
    *e = d - k * per;
    return k;
}
static int bf_behind(const bj_t *s, uint32_t now, uint32_t ts)
{
    return ((now - ts - s->base - BJ_MAX) & 8191u) < 4096u;
}
/* was the tick sent at ts, waiting now, played already? */
static int bf_played(const bf_t *f, const bj_t *s, uint32_t now, uint32_t ts)
{
    int32_t e;
    return f->owed && (f->even < BF_SURE || !bf_behind(s, now, ts) || bf_place(f, ts, &e) < (int32_t)f->owed);
}
/* a tick sent at ts is taken out: 1 = play it, 0 = it was played already */
static int bf_tick(bf_t *f, bj_t *s, uint32_t now, uint32_t ts)
{
    const uint32_t at = ts << 8;
    int32_t e, k, near;
    if (s->fresh)
        s->fresh = f->even = f->owed = f->odd = 0;
    if (f->even == 1u && !f->owed) {             /* the second tick: its distance from the first is the length */
        f->per = (at - f->next) & BF_MASK;
        f->next = at;
    }
    if (!f->even || f->per < 8u << 8 || f->per > 130u << 8) {   /* the first; no even clock */
        if (f->owed) {
            f->owed--;
            return 0;
        }
        goto first;
    }
    k = bf_place(f, ts, &e);
    near = (int32_t)(f->per >> 2);
    if (f->even >= BF_SURE && k && bf_behind(s, now, ts) && e < near && e > -near) {   /* k dropped before it */
        f->odd = 0;
        if (k < 0)                               /* (no: the one before was stamped late, and counted for this one too) */
            return 0;
        if (k < (int32_t)f->owed) {
            f->owed = (uint8_t)(f->owed - k);
        } else {
            f->next = (f->next + (uint32_t)(k - f->owed) * f->per) & BF_MASK;
            f->owed = 0;
        }
        k = 0;
    }
    if (k || e >= near || e <= -near) {
        if (f->even < BF_SURE || ++f->odd >= BF_ODD) {
            if (f->owed) {
                f->owed--;
                f->even = f->odd = s->sure = 0;
                return 0;
            }
            goto first;
        }
        e = 0;
    } else
        f->odd = 0;
    if (f->owed) {                               /* (the stamps steer on: the line through them, seen from the next one) */
        f->owed--;
        f->per = (uint32_t)((int32_t)f->per + e / 64);
        f->next = (uint32_t)((int32_t)f->next + e / 8 + e / 64 * (int32_t)(f->owed + 1u)) & BF_MASK;
        return 0;
    }
    f->per = (uint32_t)((int32_t)f->per + e / (f->even < 16u ? 4 : 16));
    f->next = (uint32_t)((int32_t)(f->next + f->per) + e / 4) & BF_MASK;
    if (f->even < 16u)
        f->even++;
    s->sure = f->even >= BF_SURE;
    return 1;
first:
    f->even = 1;                                 /* from here */
    f->odd = 0;
    f->per = 0;
    f->next = at;
    s->sure = 0;
    return 1;
}
/* no tick is due: is the next one over its time by the offset and the hold as they are? 1 = play it now */
static int bf_miss(bf_t *f, const bj_t *s, uint32_t now)
{
    if (f->even < BF_SURE || f->owed >= BF_OWE || now - s->t > BF_QUIET ||
        ((now - s->base - s->late - BF_LATE - (f->next >> 8)) & 8191u) >= 4096u)
        return 0;
    f->next = (f->next + f->per) & BF_MASK;
    f->owed++;
    return 1;
}

/* ---- out: MIDI clock waits in a short ring per link (BCQ ticks); ticks past it are counted, never lost, and go out
 * after the ring's with stamps spread evenly up to the newest's (a follower stepping on ticks would fall behind for
 * good on each one lost). Written by ble_midi_tap (the tick or the main loop, locked), read by the drain (main loop) */
#define BCQ 4u
typedef struct {
    uint16_t ms[BCQ];
    volatile uint32_t w, r;
    uint16_t xfrom, xlast;                       /* past the ring: the stamp before the first not sent, the newest's */
    volatile uint8_t xw, xr;
} bclk_t;
typedef struct { uint32_t r, n, xn; uint16_t xfrom, xspan; } bclk_snap_t;
static void bclk_put(bclk_t *c, uint16_t ms)
{
    if (c->xw == c->xr) {
        if (c->w - c->r < BCQ) {
            c->ms[c->w % BCQ] = ms;
            RING_PUBLISH();
            c->w++;
            return;
        }
        c->xfrom = c->ms[(c->w - 1u) % BCQ];     /* the ring full: count from its newest */
    } else if ((uint8_t)(c->xw - c->xr) == 255u)
        return;                                  /* (seconds of ticks not sent: the link is as good as gone) */
    c->xlast = ms;
    RING_PUBLISH();
    c->xw++;
}
static void bclk_snap(const bclk_t *c, bclk_snap_t *s)   /* the caller locked */
{
    s->r = c->r;
    s->n = c->w - c->r;
    s->xn = (uint8_t)(c->xw - c->xr);
    s->xfrom = c->xfrom;
    s->xspan = (uint16_t)((c->xlast - c->xfrom) & 0x1FFFu);
    s->n += s->xn;
}
static uint16_t bclk_ms(const bclk_t *c, const bclk_snap_t *s, uint32_t i)   /* the stamp of the i-th waiting */
{
    uint32_t rn = s->n - s->xn;
    if (i < rn)
        return c->ms[(s->r + i) % BCQ];
    i -= rn;
    return (uint16_t)((s->xfrom + s->xspan * (i + 1u) / s->xn) & 0x1FFFu);
}
static void bclk_done(bclk_t *c, const bclk_snap_t *s, uint32_t k)   /* the first k sent */
{
    uint32_t rn = s->n - s->xn;
    if (k <= rn) {
        c->r += k;
        return;
    }
    c->xfrom = bclk_ms(c, s, k - 1u);            /* (the tick does not write it while some wait) */
    c->r += rn;
    RING_PUBLISH();
    c->xr = (uint8_t)(c->xr + (k - rn));
}
static void bclk_clear(bclk_t *c)                /* a link gone */
{
    c->r = c->w;
    c->xr = c->xw;
}
