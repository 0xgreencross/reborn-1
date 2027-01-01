/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* USB full-speed device on USB0: a class-compliant USB-MIDI interface.
 * All SIE traffic happens in usb_poll(), called from the TIMER5 ISR at 2 kHz,
 * so INDEX is never shared and no USB IRQ is needed. MIDI in goes to a ring
 * the audio ISR drains; MIDI out comes from a ring the audio ISR fills.
 * SysEx F0 22 24 35 7D F7 (soft key) asks the main loop to enter UBOOT.
 * VID 0x1209 / PID 0x0003 is one of the pid.codes test ids. Not 0x0001, which X0X has: a computer that knew the FM-1 with X0X
 * keeps showing its old name for the same id.
 * FELUCCA_CDC=1 adds a CDC-ACM serial function (IAD composite: EP2 notify,
 * EP3 bulk data) for the console in console.c.
 * FELUCCA_UAC=1 adds a USB audio input (UAC1, class compliant; ported from Felucca 1.0): the master
 * output as 16-bit stereo at 44.1 kHz on an isochronous asynchronous IN endpoint (EP4), so a
 * computer can record the FM-1 over the cable. The audio ISR fills a ring (uac_render_start,
 * uac_tap); uac_service sends one packet per USB frame from the TIMER5 ISR, nested in the render
 * too (main_fm1.c). The update loader leaves it off: MIDI only.
 * UAC_CH (default 2) widens the stream: the groovebox sends 10 channels (main L R, then each
 * machine's own outputs, which the engine taps with uac_stem; see UAC channel map below). Every
 * channel group runs its own copy of the resampler from the same position with the same step, so
 * the groups land on the same output frames without the engine buffering its stems. */
#include "../hal/fm1_usb.h"   /* registers; relative, so the loader and the host tests find it too */
#include "../hal/pi32_usb.h"
#ifndef FELUCCA_CDC
#define FELUCCA_CDC 0
#endif
#ifndef FELUCCA_UAC
#define FELUCCA_UAC 0
#endif
enum { S_FADDR = 0, S_POWER = 1, S_INTRTX1 = 2, S_INTRTX2 = 3, S_INTRRX1 = 4, S_INTRRX2 = 5, S_INTRUSB = 6,
       S_INTRTX1E = 7, S_INTRTX2E = 8, S_INTRRX1E = 9, S_INTRRX2E = 10, S_INTRUSBE = 11, S_FRAME1 = 12,
       S_FRAME2 = 13, S_INDEX = 14,
       S_TXMAXP = 16, S_CSR0 = 17, S_TXCSR1 = 17, S_TXCSR2 = 18, S_RXMAXP = 19, S_RXCSR1 = 20, S_RXCSR2 = 21,
       S_COUNT0 = 22, S_RXCOUNT1 = 22, S_RXCOUNT2 = 23 };

static uint8_t ep0buf[64 + 4] __attribute__((aligned(4)));
static uint8_t ep1tx[64] __attribute__((aligned(4)));
static uint8_t ep1rx[64 + 4] __attribute__((aligned(4)));
#if FELUCCA_CDC
static uint8_t ep2tx[8] __attribute__((aligned(4)));
static uint8_t ep3tx[64] __attribute__((aligned(4)));
static uint8_t ep3rx[64 + 4] __attribute__((aligned(4)));
/* serial rings: in = host -> console (ISR writes), out = console -> host (ISR reads) */
#define CI_N 256u
#define CO_N 2048u
static uint8_t cdc_in[CI_N], cdc_out[CO_N];
static volatile uint32_t ci_w, ci_r, co_w, co_r;
static struct {
    uint8_t line[7];             /* line coding: just stored and echoed back */
    volatile uint8_t dtr;        /* host has the port open */
    uint8_t e0_rx;               /* SET_LINE_CODING data stage pending */
    uint8_t rx_pend;             /* EP3 OUT packet seen, not yet taken (the ring was full) */
    uint32_t rx_pkts, tx_pkts;
} cdc = {{0x00, 0xC2, 0x01, 0x00, 0, 0, 8}};   /* 115200 8N1 */
#endif

#if FELUCCA_UAC
#ifndef UAC_CH
#define UAC_CH 2u                /* channels in the stream: main L R, then the stems (uac_stem) */
#endif
_Static_assert(UAC_CH >= 2u && UAC_CH <= 11u, "44.1 frames of 16 bit a channel, 1023 bytes a packet at most");
#ifndef UA_N
#define UA_N 2048u               /* ring, frames (UAC_CH samples each): a half adds 512 */
#endif
#ifndef UA_PRIME
#define UA_PRIME 820u            /* silence ahead of the first render: UA_MID and the most it can take */
#endif
#ifndef UA_MID
#define UA_MID 560               /* the window's lowest fill, steered here: the block going in takes up to
                                  * ~300 frames' time to render, a late half ~200 more (main_fm1.c HALF_LATE), and
                                  * latency is cheap for a recorder */
#endif
#ifndef UA_RING_ATTR
#define UA_RING_ATTR             /* x0x.c: the ring lives in the free RAM after the RAM code */
#endif
/* USB audio input. The FM-1's I2S clock is its own (~44,145 Hz on X0X, measured), not the host's
 * 44,100. Felucca sends what its ring holds, 44 or 45 frames a 1 ms packet and a frame more or less
 * to hold the ring's fill, so the host sees a device running at 44,145: a recorder is happy, but an
 * app passing the input straight to an output (Hosting AU) has two clocks and no drift correction,
 * and drops or repeats a little every few seconds. X0X resamples instead (cubic, in uac_tap) and
 * sends exactly the 44.1 pattern: to the host the FM-1 runs at its own USB clock.
 * The fill is taken just before each 256-frame block goes in (the ring's low point: a half adds two
 * blocks back to back, every 11.6 ms), the lowest over UA_WIN blocks (~190 ms) is steered to UA_MID
 * by the resampler's step, proportional plus a learned trim (the clocks' drift). */
#define UA_HALF 256u             /* frames one engine_render adds (main_fm1.c REND_FRAMES; two per half) */
#define UA_WIN 32u               /* renders per window (~185 packets) */
#define UA_MAXF 51u              /* frames in the largest packet: 1020 B at 10 channels, room to catch up */
#define UAC_FB (UAC_CH * 2u)     /* bytes a frame */
#define UAC_MAXP (UA_MAXF * UAC_FB)
#define UAC_RATE 44100u
_Static_assert(UAC_MAXP <= 1023u, "a full-speed isochronous packet carries at most 1023 bytes");
_Static_assert(UA_PRIME + 2u * UA_HALF + UA_MAXF < UA_N, "the ring holds a start, a half and a packet");
#ifndef UA_RING_OK
#define UA_RING_OK 1             /* the ring's memory is there (x0x.c) */
#endif
static int16_t ua_ring[UA_N * UAC_CH] UA_RING_ATTR;
static volatile uint32_t ua_w, ua_r;    /* frames since the stream started; their place in the ring: % UA_N */
/* two packets, alternate: the DMA may still read the last. Each starts on a word and is whole words long: the silence
 * of a flash erase is written in words, and a word off its boundary is a fault, which with the flash off is a hang
 * (an odd count of samples put the second packet two bytes off) */
#define UA_PKT ((UA_MAXF * UAC_CH + 2u) & ~1u)
static int16_t ep4tx[2][UA_PKT] __attribute__((aligned(4)));
_Static_assert(sizeof ep4tx[0] % 4u == 0u && UA_PKT > UA_MAXF * UAC_CH, "a packet is whole words");
/* one resampler per channel group: the main output (channels 0-1, uac_tap) and each stem group
 * (uac_stem). All start a block at the same place, take the same step and the same input frames,
 * so they write the same output frames; the main group publishes them (ua_w) at the block's end. */
#define UAC_GROUPS (2u + (UAC_CH - 2u))   /* at most: main left, one per stem channel, main right */
typedef struct {
    float h[2][3];               /* the last three input frames, oldest first (one or two channels) */
    uint32_t in, out;            /* input frames taken and output frames written this block */
    uint8_t live;                /* its history isn't all zeros */
} uac_grp_t;
static uac_grp_t ua_grp[UAC_GROUPS];
/* the block's output frames, the same for every group, so worked out once (uac_block): the newest input frame each
 * needs (its place in the block) and the cubic's weights, three of them, as the four add up to 1 */
#define UA_OUT 264u              /* the most 256 frames give at the smallest step (0.99) */
#ifndef UA_TAB_ATTR
#define UA_TAB_ATTR
#endif
static float ua_wt[UA_OUT][3] UA_TAB_ATTR;
static uint8_t ua_at[UA_OUT];
static uint32_t ua_nout;
#define UA_CUTS 6u               /* (a step of 0.99 to 1.01 gives three at most) */
static uint16_t ua_cut[UA_CUTS] UA_TAB_ATTR;     /* the output frames whose newest input frame isn't the one after the last's */
static uint8_t ua_ncut;
static float ua_pos;             /* the next output's place after the second-newest input frame */
static uint32_t ua_blk_w;        /* the block's first output frame */
static uint8_t ep4_k;
static struct {
    volatile uint8_t alt;        /* streaming interface setting: 1 = the host records */
    volatile uint8_t go;         /* the ring is primed: the consumer reads it (0: silence packets) */
    volatile uint8_t flowing;    /* the host takes our packets (it may set alt 1 well before it reads) */
    uint8_t queued;              /* a packet was queued since the stream (re)started */
    uint8_t feed;                /* this render feeds the ring (sampled when it starts) */
    uint8_t wait;                /* polls the queued packet has waited */
    uint8_t e0_rx;               /* SET_CUR sampling frequency: data stage pending */
    volatile uint32_t fill_min;  /* the lowest fill over the last window (just before a block went in) */
    uint32_t win_min, win_n;     /* the window so far */
    float rs_step, rs_trim;      /* the resampler: input frames per output frame; its learned drift */
    float stem_scale;            /* a stem's full scale (1.0) in 16-bit steps, as the main output's */
    uint32_t acc;                /* frames owed to the host, in 0.1 frame steps (44.1 per 1 ms frame) */
    uint16_t lastf;              /* USB frame number when the last packet was queued */
    uint8_t havef;               /* lastf is set (since the stream started) */
    int16_t last[UAC_CH];        /* the last frame sent, repeated on an underrun */
    uint32_t starts, pkts, frames;               /* frames in packets sent from the ring */
    uint32_t underruns, overruns, missed;        /* glitches: ring empty (repeat), ring full (drop), no packet ready */
    uint32_t stalls;                             /* the host stopped reading for > 20 ms (alt still 1) */

    uint32_t fill_lo, fill_hi;                   /* range of fill_min since the stream started */
    uint32_t windows;

} uac;
#endif

static struct {
    uint8_t up, config, pend_addr, has_pend_addr, e0_tx, e0_zlp;
    const uint8_t *e0_src;
    uint16_t e0_left;
    uint32_t resets, setups, rx_pkts, tx_pkts, sof_seen, timeouts, no_sof;
    uint32_t suspends, max_gap, retries, frame_stalls;
    uint16_t frame, frame_same;  /* last SOF frame number and how long it has not moved (x 10 ms) */
    uint8_t detached;            /* usb_detach() was called: no retry */
    volatile uint8_t suspended;  /* bus idle > 3 ms (unplugged or host asleep): the UI hides "USB" */
    uint8_t last_setup[8];
    uint8_t sysex[16];
    uint8_t sx_len, sx_on;
    volatile uint8_t uboot_req;
    volatile uint8_t ota_req;    /* F0 22 24 35 7F F7: M-UPGRADE upgrade command (FELUCCA_OTA) */
} usb;

#if FELUCCA_OTA
/* M-UPGRADE SysEx (ota.c): one received frame at a time (7-bit bytes between
 * F0 and F7; frames arriving while one is pending are dropped, the host
 * retries), and a TX ring of SysEx event packets sent before any MIDI. */
static uint8_t sx_frame[640];
static uint32_t sx_pos;
static volatile uint32_t sx_frame_len;
static volatile uint8_t sx_ready, sx_collect, sx_busy;
#define SXQ 128u                                  /* a whole announce.c SAY (~85 packets) fits */
static uint32_t sx_out_q[SXQ];
static volatile uint32_t so_w, so_r;
/* ReBorn-1: the rack protocol's requests (F0 7D 46 4C cmd args F7, cmd 40-RKQ_LAST) are short and may come back to
 * back, several in one USB packet: they queue here (cmd and args), so none is lost while the main loop is busy */
#define RKQ 16u
#define RKQ_LAST 75u                              /* the last command there is (rackproto.c RK_SCALE_SET) */
#define RKQ_LEN 11u                               /* usb.sysex less F0, 7D 46 4C and F7 */
static uint8_t rk_q[RKQ][RKQ_LEN + 1u] __attribute__((section(".noinit")));   /* [0]: how many bytes follow */
static volatile uint32_t rkq_w, rkq_r;
static int rkq_put(void)                          /* 1: a rack frame, taken (dropped only when the queue is full) */
{
    const uint8_t *f = usb.sysex;
    uint32_t i, n = usb.sx_len;
    if (n < 6u || f[n - 1u] != 0xF7 || f[1] != 0x7D || f[2] != 0x46 || f[3] != 0x4C || f[4] < 40u || f[4] > RKQ_LAST)
        return 0;                                 /* (longer than usb.sysex: no F7 at its end) */
    if (rkq_w - rkq_r < RKQ) {
        uint8_t *q = rk_q[rkq_w % RKQ];
        q[0] = (uint8_t)(n - 5u);
        for (i = 0; i < n - 5u; i++)
            q[1u + i] = f[4u + i];
        RING_PUBLISH();
        rkq_w++;
    }
    return 1;
}
#endif

/* MIDI rings: 4-byte USB-MIDI event packets */
#define MQ 64u
static uint32_t midi_in_q[MQ], midi_out_q[MQ];
static volatile uint32_t mi_w, mi_r, mo_w, mo_r;

static void midi_out_event(uint32_t pkt)            /* from the audio ISR */
{
    if (usb.config && mo_w - mo_r < MQ) {
        midi_out_q[mo_w % MQ] = pkt;
        RING_PUBLISH();
        mo_w++;
    }
}

/* ------------------------------------------------------- descriptors --- */
/* interfaces: 0 audio control, 1 MIDI streaming, 2 audio streaming (FELUCCA_UAC), then CDC's two.
 * bcdDevice: 3.00 MIDI, +0.01 CDC, +0.10 the audio input (hosts cache descriptors per version) */
#define CDC_IF (2 + FELUCCA_UAC)
#if !FELUCCA_UAC
#define UAC_BCD 0x00
#elif UAC_CH > 2
#define UAC_BCD (0x20 + UAC_CH + 0x40 * UAC_NONAMES + 0x80 * UAC_FU + 0x10 * UAC_EP_SYNC + 0xC0 * UAC_STOCK)   /* multichannel: hosts must read the descriptors again */
#else
#define UAC_BCD 0x10
#endif
#ifndef UAC_NONAMES
#define UAC_NONAMES 0            /* (test builds: no channel names) */
#endif
#ifndef UAC_STOCK
#define UAC_STOCK 0              /* (test builds: 1 = the stock firmware's topology: mic, feature, selector) */
#endif
#ifndef UAC_COLL_MIDI
#define UAC_COLL_MIDI 1          /* (test builds: 0 = the AC header lists only the audio stream) */
#endif
#ifndef UAC_FU
#define UAC_FU 0                 /* (test builds: 1 = a feature unit, no controls, between the terminals) */
#endif
#if FELUCCA_UAC
#define UAC_FU_ID 3
#define UAC_SU_ID 4
#define UAC_FU_LEN (UAC_FU || UAC_STOCK ? 8 + UAC_CH : 0)
_Static_assert(!(UAC_FU || UAC_STOCK) || UAC_CH <= 10u, "feature unit bytes are spelled out up to 10 channels");
#define UAC_AC_LEN (30 + UAC_COLL_MIDI + UAC_FU_LEN + 7 * UAC_STOCK)
#else
#define UAC_AC_LEN 31            /* (unused without the audio input) */
#endif
#define UAC_STR_CH 4             /* string index of the first named channel (channel 3) */
#ifndef UAC_EP_SYNC
#define UAC_EP_SYNC 0            /* (test builds: 1 = the stream endpoint says synchronous, not async) */
#endif
#ifndef UAC_AS_FIRST
#define UAC_AS_FIRST 1           /* interfaces AC 0, AS 1, MIDI 2, MIDI jacks 0x11-0x14: macOS's AppleUSBAudio
                                  * ignores the device with MIDI between the audio interfaces and jack IDs
                                  * equal to the terminal IDs (Felucca/X0X order; found on a Mac, 2026-12) */
#endif
#if FELUCCA_UAC && UAC_AS_FIRST
#define UAC_AS_IF 1u
#define UAC_MIDI_IF 2
#define UAC_J 0x10
#else
#define UAC_AS_IF 2u
#define UAC_MIDI_IF 1
#define UAC_J 0
#endif
#define UAC_AS_DESC \
    9, 4, UAC_AS_IF, 0, 0, 1, 2, 0, 0,                  /* audio streaming, alt 0: no bandwidth */ \
    9, 4, UAC_AS_IF, 1, 1, 1, 2, 0, 0,                  /* alt 1: the stream */ \
    7, 0x24, 1, 2, 1, 0x01, 0x00,                       /* AS general: terminal 2, delay 1, PCM */ \
    11, 0x24, 2, 1, UAC_CH, 2, 16, 1, UAC_RATE & 0xFF, (UAC_RATE >> 8) & 0xFF, UAC_RATE >> 16, \
                                                        /* type I: UAC_CH, 16 bit, one rate */ \
    9, 5, 0x84, UAC_EP_SYNC ? 0x0D : 0x05, UAC_MAXP & 0xFF, UAC_MAXP >> 8, 1, 0, 0,   /* EP4 IN isochronous async, 1 ms */ \
    7, 0x25, 1, UAC_STOCK ? 0 : 0x01, 0, 0, 0,         /* CS endpoint: sampling frequency control (stock: none) */
#define CFG_LEN (101 + 74 * FELUCCA_CDC + (74 - 31 + UAC_AC_LEN) * FELUCCA_UAC)
#define USB_NIF (2 + FELUCCA_UAC + 2 * FELUCCA_CDC)
#if FELUCCA_CDC
static const uint8_t DEV_DESC[18] = {18, 1, 0x00, 0x02, 0xEF, 0x02, 0x01, 64, 0x09, 0x12, 0x03, 0x00,
                                     0x01 + UAC_BCD, 0x03, 1, 2, 0, 1};   /* misc/IAD */
static const uint8_t CFG_DESC[] = {
    9, 2, CFG_LEN & 0xFF, CFG_LEN >> 8, USB_NIF, 1, 0, 0x80, 50,
    8, 0x0B, 0, 2 + FELUCCA_UAC, 1, 1, 0, 0,            /* IAD: audio + MIDI (IF 0-1, 0-2) */
#else
#ifndef FELUCCA_USB_PID
#define FELUCCA_USB_PID 0x0003   /* the update loader is 0x0002, X0X 0x0001 */
#endif
static const uint8_t DEV_DESC[18] = {18, 1, 0x10, 0x01, 0, 0, 0, 64, 0x09, 0x12, FELUCCA_USB_PID & 0xFF,
                                     FELUCCA_USB_PID >> 8, 0x00 + UAC_BCD, 0x03 + (!UAC_COLL_MIDI + 2 * UAC_AS_FIRST + 4 * UAC_STOCK) * FELUCCA_UAC,
                                     1, 2, 0, 1};
static const uint8_t CFG_DESC[] = {
    9, 2, CFG_LEN & 0xFF, CFG_LEN >> 8, USB_NIF, 1, 0, 0x80, 50,
#endif
    9, 4, 0, 0, 0, 1, 1, 0, 0,
#if FELUCCA_UAC
#if UAC_COLL_MIDI
    10, 0x24, 1, 0x00, 0x01, UAC_AC_LEN, 0, 2, 1, 2,   /* AC header 1.00: MIDI + audio streaming */
#else
    9, 0x24, 1, 0x00, 0x01, UAC_AC_LEN, 0, 1, UAC_AS_IF,       /* AC header 1.00: audio streaming only */
#endif
#if UAC_STOCK
    12, 0x24, 2, 1, 0x01, 0x02, 0, UAC_CH, 0x03, 0x00, UAC_CH > 2u && !UAC_NONAMES ? UAC_STR_CH : 0, 0,
                                                        /* input terminal 1: microphone, as stock */
    UAC_FU_LEN, 0x24, 6, UAC_FU_ID, 1, 1, 0x01, 0x02, 0x02   /* feature unit: master mute, volume each */
#if UAC_CH >= 4
    , 0x02, 0x02
#endif
#if UAC_CH >= 6
    , 0x02, 0x02
#endif
#if UAC_CH >= 8
    , 0x02, 0x02
#endif
#if UAC_CH >= 10
    , 0x02, 0x02
#endif
    , 0,
    7, 0x24, 5, UAC_SU_ID, 1, UAC_FU_ID, 0,             /* selector unit: one input, as stock */
    9, 0x24, 3, 2, 0x01, 0x01, 0, UAC_SU_ID, 0,         /* output terminal 2: USB streaming */
#else
    12, 0x24, 2, 1, 0x03, 0x06, 0, UAC_CH, 0x03, 0x00, UAC_CH > 2u && !UAC_NONAMES ? UAC_STR_CH : 0, 0,
                                                        /* input terminal 1: line, UAC_CH (L R, then named) */
#endif
#if UAC_STOCK
#elif UAC_FU
    UAC_FU_LEN, 0x24, 6, 3, 1, 1, 0, 0, 0, 0            /* master, L, R, iFeature */
#if UAC_CH >= 4
    , 0, 0
#endif
#if UAC_CH >= 6
    , 0, 0
#endif
#if UAC_CH >= 8
    , 0, 0
#endif
#if UAC_CH >= 10
    , 0, 0
#endif
    ,                                                   /* feature unit 3 from 1: no controls */
    9, 0x24, 3, 2, 0x01, 0x01, 0, 3, 0,                 /* output terminal 2: USB streaming, from 3 */
#else
    9, 0x24, 3, 2, 0x01, 0x01, 0, 1, 0,                 /* output terminal 2: USB streaming, from 1 */
#endif
#else
    9, 0x24, 1, 0x00, 0x01, 9, 0, 1, 1,
#endif
#if FELUCCA_UAC && UAC_AS_FIRST
    UAC_AS_DESC
#endif
    9, 4, UAC_MIDI_IF, 0, 2, 1, 3, 0, 0,
    7, 0x24, 1, 0x00, 0x01, 0x41, 0x00,
    6, 0x24, 2, 1, UAC_J + 1, 0,                        /* MIDI jacks UAC_J+1..+4 */
    6, 0x24, 2, 2, UAC_J + 2, 0,
    9, 0x24, 3, 1, UAC_J + 3, 1, UAC_J + 2, 1, 0,
    9, 0x24, 3, 2, UAC_J + 4, 1, UAC_J + 1, 1, 0,
    9, 5, 0x01, 2, 64, 0, 0, 0, 0,
    5, 0x25, 1, 1, UAC_J + 1,
    9, 5, 0x81, 2, 64, 0, 0, 0, 0,
    5, 0x25, 1, 1, UAC_J + 3,
#if FELUCCA_UAC && !UAC_AS_FIRST
    UAC_AS_DESC
#endif
#if FELUCCA_CDC
    8, 0x0B, CDC_IF, 2, 2, 2, 1, 0,                     /* IAD: CDC ACM (IF 2-3, 3-4) */
    9, 4, CDC_IF, 0, 1, 2, 2, 1, 0,                     /* communication */
    5, 0x24, 0x00, 0x10, 0x01,                          /* header 1.10 */
    5, 0x24, 0x01, 0x00, CDC_IF + 1,                    /* call management: the data IF */
    4, 0x24, 0x02, 0x02,                                /* ACM: line coding + state */
    5, 0x24, 0x06, CDC_IF, CDC_IF + 1,                  /* union */
    7, 5, 0x82, 3, 8, 0, 16,                            /* EP2 IN interrupt (never sent) */
    9, 4, CDC_IF + 1, 0, 2, 0x0A, 0, 0, 0,              /* data */
    7, 5, 0x03, 2, 64, 0, 0,                            /* EP3 OUT bulk */
    7, 5, 0x83, 2, 64, 0, 0,                            /* EP3 IN bulk */
#endif
};
typedef char cfg_len_ok[sizeof CFG_DESC == CFG_LEN ? 1 : -1];
static const uint8_t STR0[4] = {4, 3, 0x09, 0x04};
#ifdef FELUCCA_LOADER
static const uint8_t STR1[] = {42, 3, 'H', 0, 0xFC, 0, 'g', 0, 'e', 0, 'l', 0, 't', 0, 'o', 0, 'n', 0, ' ', 0, 'I', 0,
                               'n', 0, 's', 0, 't', 0, 'r', 0, 'u', 0, 'm', 0, 'e', 0, 'n', 0, 't', 0, 's', 0};
#else
static const uint8_t STR1[] = {14, 3, 'R', 0, 'e', 0, 'B', 0, 'o', 0, 'r', 0, 'n', 0};   /* manufacturer */
#endif
#ifdef FELUCCA_LOADER
static const uint8_t STR2[] = {30, 3, 'F', 0, 'e', 0, 'l', 0, 'u', 0, 'c', 0, 'c', 0, 'a', 0, ' ', 0, 'U', 0, 'p', 0,
                               'd', 0, 'a', 0, 't', 0, 'e', 0};
#else
static const uint8_t STR2[] = {18, 3, 'R', 0, 'e', 0, 'B', 0, 'o', 0, 'r', 0, 'n', 0, '-', 0, '1', 0};   /* the device, MIDI port, audio */
#endif

#if FELUCCA_UAC && UAC_CH > 2
/* the stream's channel names after main L R (iChannelNames: strings UAC_STR_CH..) */
static const uint8_t STR_CH0[] = {14, 3, 'B', 0, 'a', 0, 's', 0, 's', 0, ' ', 0, '1', 0};
static const uint8_t STR_CH1[] = {14, 3, 'B', 0, 'a', 0, 's', 0, 's', 0, ' ', 0, '2', 0};
static const uint8_t STR_CH2[] = {12, 3, '8', 0, '0', 0, '8', 0, ' ', 0, 'L', 0};
static const uint8_t STR_CH3[] = {12, 3, '8', 0, '0', 0, '8', 0, ' ', 0, 'R', 0};
static const uint8_t STR_CH4[] = {12, 3, '9', 0, '0', 0, '9', 0, ' ', 0, 'L', 0};
static const uint8_t STR_CH5[] = {12, 3, '9', 0, '0', 0, '9', 0, ' ', 0, 'R', 0};
static const uint8_t STR_CH6[] = {10, 3, 'F', 0, 'X', 0, ' ', 0, 'L', 0};
static const uint8_t STR_CH7[] = {10, 3, 'F', 0, 'X', 0, ' ', 0, 'R', 0};
static const uint8_t *const STR_CH[] = {STR_CH0, STR_CH1, STR_CH2, STR_CH3, STR_CH4, STR_CH5, STR_CH6, STR_CH7};
_Static_assert(sizeof STR_CH / sizeof STR_CH[0] >= UAC_CH - 2u, "a name for every channel after main L R");
#endif

static int get_desc(uint32_t wvalue, const uint8_t **d, uint16_t *l)
{
    switch (wvalue >> 8) {
    case 1:
        *d = DEV_DESC;
        *l = sizeof DEV_DESC;
        return 1;
    case 2:
        *d = CFG_DESC;
        *l = sizeof CFG_DESC;
        return 1;
    case 3:
        switch (wvalue & 0xFFu) {
        case 0:
            *d = STR0;
            *l = sizeof STR0;
            return 1;
        case 1:
            *d = STR1;
            *l = sizeof STR1;
            return 1;
        case 2:
            *d = STR2;
            *l = sizeof STR2;
            return 1;
        default:
#if FELUCCA_UAC && UAC_CH > 2
            if ((wvalue & 0xFFu) >= UAC_STR_CH && (wvalue & 0xFFu) < UAC_STR_CH + UAC_CH - 2u) {
                *d = STR_CH[(wvalue & 0xFFu) - UAC_STR_CH];
                *l = STR_CH[(wvalue & 0xFFu) - UAC_STR_CH][0];
                return 1;
            }
#endif
            return 0;
        }
    default:
        return 0;
    }
}

/* ---------------------------------------------------------- the SIE --- */
static inline __attribute__((always_inline)) void sie_wr_in(uint32_t r, uint32_t v)
{
    uint32_t n = 20000;
    if (!fm1_usb_sie_on())
        return;
    fm1_usb_sie_wr_start(r, v);
    while (!fm1_usb_sie_done() && --n)
        ;
    if (n)
        usb.timeouts = 0;                               /* consecutive failures only */
    else if (++usb.timeouts > 50u)
        usb.up = 0;                                     /* SIE dead (no clock?): stop polling it */
}

static inline __attribute__((always_inline)) uint32_t sie_rd_in(uint32_t r)
{
    uint32_t n = 20000;
    if (!fm1_usb_sie_on())
        return 0;
    fm1_usb_sie_rd_start(r);
    while (!fm1_usb_sie_done())
        if (!--n) {
            if (++usb.timeouts > 50u)
                usb.up = 0;
            return 0;
        }
    usb.timeouts = 0;
    return fm1_usb_sie_data();
}
static void sie_wr(uint32_t r, uint32_t v) { sie_wr_in(r, v); }
static uint32_t sie_rd(uint32_t r) { return sie_rd_in(r); }

#if FELUCCA_UAC
static void uac_ep4_reset(void)                         /* drop a queued packet; isochronous mode */
{
    sie_wr(S_INDEX, 4);
    sie_wr(S_TXCSR1, 0x48);                             /* ClrDataTog + FlushFIFO (SDK usb_g_ep_config) */
    sie_wr(S_TXCSR2, 0);
    sie_wr(S_TXCSR1, 0);
    sie_wr(S_TXCSR2, 0x40);                             /* ISO */
}

static void uac_stream(uint32_t alt)                    /* SET_INTERFACE, configuration, bus reset */
{
    uac.go = 0;                                         /* the next render primes the ring again */
    uac.flowing = 0;                                    /* ... once the host has taken a packet */
    uac.queued = 0;
    uac.wait = 0;
    RING_PUBLISH();
    uac.alt = (uint8_t)(UA_RING_OK ? alt : 0u);
    uac.acc = 0;
    uac.havef = 0;
    {
        uint32_t j;
        for (j = 0; j < UAC_CH; j++)
            uac.last[j] = 0;
    }
    if (alt) {                                          /* (the fill range of the last stream stays readable) */
        uac.starts++;
        uac.fill_lo = 0xFFFFFFFFu;
        uac.fill_hi = 0;
    }
}
#endif

static void ep1_config(void)
{
    fm1_usb_ep_txbuf(1, ep1tx);
    fm1_usb_ep_rxbuf(1, ep1rx);
    sie_wr(S_INDEX, 1);
    sie_wr(S_TXMAXP, 0xFF);
    sie_wr(S_TXCSR1, 0x48);
    sie_wr(S_TXCSR2, 0);
    sie_wr(S_RXMAXP, 0xFF);
    sie_wr(S_RXCSR1, 0x90);
    sie_wr(S_RXCSR2, 0);
    sie_wr(S_INTRRX1E, 0x02);
    fm1_usb_ep_enable(1u << 1);
#if FELUCCA_CDC
    fm1_usb_ep_txbuf(2, ep2tx);
    sie_wr(S_INDEX, 2);
    sie_wr(S_TXMAXP, 0xFF);
    sie_wr(S_TXCSR1, 0x48);
    sie_wr(S_TXCSR2, 0);
    fm1_usb_ep_txbuf(3, ep3tx);
    fm1_usb_ep_rxbuf(3, ep3rx);
    sie_wr(S_INDEX, 3);
    sie_wr(S_TXMAXP, 0xFF);
    sie_wr(S_TXCSR1, 0x48);
    sie_wr(S_TXCSR2, 0);
    sie_wr(S_RXMAXP, 0xFF);
    sie_wr(S_RXCSR1, 0x90);
    sie_wr(S_RXCSR2, 0);
    sie_wr(S_INTRRX1E, 0x0A);
    fm1_usb_ep_enable((1u << 2) | (1u << 3));
    cdc.rx_pend = 1;                                    /* look once: a packet may already wait */
#endif
#if FELUCCA_UAC
    fm1_usb_ep4_txbuf(ep4tx[0]);
    sie_wr(S_INDEX, 4);
    sie_wr(S_TXMAXP, 0xFF);
    uac_ep4_reset();
    fm1_usb_ep_enable(1u << 4);
    uac_stream(0);
#endif
}

static void e0_chunk(void)
{
    uint32_t n = usb.e0_left > 64u ? 64u : usb.e0_left, i;
    int last;
    for (i = 0; i < n; i++)
        ep0buf[i] = usb.e0_src[i];
    fm1_usb_ep0_send(ep0buf, n);
    usb.e0_src += n;
    usb.e0_left = (uint16_t)(usb.e0_left - n);
    last = usb.e0_left == 0 && !(n == 64u && usb.e0_zlp);
    if (usb.e0_left == 0 && n == 64u)
        usb.e0_zlp = 0;
    sie_wr(S_INDEX, 0);
    sie_wr(S_CSR0, last ? 0x0A : 0x02);
    if (last)
        usb.e0_tx = 0;
}

static void e0_send(const uint8_t *p, uint16_t len, uint16_t wlen)
{
    if (len > wlen)
        len = wlen;
    usb.e0_src = p;
    usb.e0_left = len;
    usb.e0_zlp = (len < wlen) && (len % 64u == 0);
    usb.e0_tx = 1;
    sie_wr(S_INDEX, 0);
    sie_wr(S_CSR0, 0x40);
    e0_chunk();
}

static void ep0_service(void)
{
    static const uint8_t zero2[2];
    uint32_t csr, i;
    uint16_t wvalue, wlength;
    uint8_t *s = usb.last_setup;
    if (usb.has_pend_addr) {
        sie_wr(S_FADDR, usb.pend_addr);
        usb.has_pend_addr = 0;
    }
    sie_wr(S_INDEX, 0);
    csr = sie_rd(S_CSR0);
    if (csr & 0x04u) {                                  /* SentStall */
        sie_wr(S_CSR0, 0);
        usb.e0_tx = 0;
#if FELUCCA_CDC
        cdc.e0_rx = 0;
#endif
#if FELUCCA_UAC
        uac.e0_rx = 0;
#endif
        csr = sie_rd(S_CSR0);                           /* the next SETUP may already wait: serve it */
        if (!(csr & 0x01u))                             /* now (else it was lost, and the host's */
            return;                                     /* request after a stall timed out) */
    }
    if (csr & 0x10u) {                                  /* SetupEnd: the host abandoned the transfer */
        sie_wr(S_CSR0, 0x80);
        usb.e0_tx = 0;
#if FELUCCA_CDC
        cdc.e0_rx = 0;                                  /* else the next SETUP is taken as line coding */
#endif
#if FELUCCA_UAC
        uac.e0_rx = 0;
#endif
    }
    if (usb.e0_tx) {
        if (!(csr & 0x02u))
            e0_chunk();
        return;
    }
    if (!(csr & 0x01u))
        return;
    fm1_usb_rx_sync();
#if FELUCCA_CDC
    if (cdc.e0_rx) {                                    /* SET_LINE_CODING data stage */
        uint32_t n = sie_rd(S_COUNT0);
        for (i = 0; i < 7u && i < n; i++)
            cdc.line[i] = ep0buf[i];
        cdc.e0_rx = 0;
        goto ack;
    }
#endif
#if FELUCCA_UAC
    if (uac.e0_rx) {                                    /* SET_CUR sampling frequency: 44100 is all we */
        uac.e0_rx = 0;                                  /* have, whatever the host asks for */
        goto ack;
    }
#endif
    for (i = 0; i < 8u; i++)
        s[i] = ep0buf[i];
    usb.setups++;
    wvalue = (uint16_t)(s[2] | s[3] << 8);
    wlength = (uint16_t)(s[6] | s[7] << 8);
    switch ((uint32_t)s[0] << 8 | s[1]) {
    case 0x0005:                                        /* SET_ADDRESS */
        usb.pend_addr = s[2] & 0x7Fu;
        usb.has_pend_addr = 1;
        goto ack;
    case 0x8006: {                                      /* GET_DESCRIPTOR */
        const uint8_t *d;
        uint16_t l;
        if (get_desc(wvalue, &d, &l)) {
            if (!wlength)
                goto ack;
            e0_send(d, l, wlength);
            return;
        }
        goto stall;
    }
    case 0x0009:                                        /* SET_CONFIGURATION: 0 or 1 only */
        if (s[2] > 1u)
            goto stall;
        usb.config = s[2];
        if (usb.config == 1u)
            ep1_config();
        else
            sie_wr(S_INTRRX1E, 0);
#if FELUCCA_UAC
        if (usb.config != 1u)
            uac_stream(0);
#endif
        goto ack;
    case 0x8008:
        e0_send(&usb.config, 1, wlength);
        return;
    case 0x8000:
    case 0x8100:
    case 0x8200:
        e0_send(zero2, 2, wlength);
        return;
    case 0x010B:                                        /* SET_INTERFACE: alt 0 (alt 1 for the audio stream) */
#if FELUCCA_UAC
        if (s[4] == UAC_AS_IF && wvalue <= 1u && usb.config) {
            uac_ep4_reset();
            uac_stream(wvalue);
            goto ack;
        }
#endif
        if (wvalue == 0)
            goto ack;
        goto stall;
    case 0x810A:
#if FELUCCA_UAC
        if (s[4] == UAC_AS_IF) {
            static uint8_t alt;
            alt = uac.alt;
            e0_send(&alt, 1, wlength);
            return;
        }
#endif
        e0_send(zero2, 1, wlength);
        return;
    case 0x0201: {                                      /* CLEAR_FEATURE(ENDPOINT_HALT): data toggle reset */
#if FELUCCA_CDC
        uint32_t ep = s[4] & 0x0Fu, last = 3u;
#else
        uint32_t ep = s[4] & 0x0Fu, last = 1u;
#endif
#if FELUCCA_UAC
        if (wvalue == 0 && s[4] == 0x84u)
            goto ack;                                   /* isochronous: no halt, no toggle */
#endif
        if (wvalue != 0 || ep > last)
            goto stall;                                 /* not an endpoint we have */
        if (ep) {                                       /* (EP0 has no halt to clear) */
            sie_wr(S_INDEX, ep);
            if (s[4] & 0x80u)
                sie_wr(S_TXCSR1, 0x40);
            else
                sie_wr(S_RXCSR1, 0x80);
        }
        goto ack;
    }
#if FELUCCA_CDC
    case 0x2120:                                        /* SET_LINE_CODING: 7 bytes follow */
        if (wlength) {
            cdc.e0_rx = 1;
            sie_wr(S_INDEX, 0);
            sie_wr(S_CSR0, 0x40);                       /* ServicedRxPktRdy, no DataEnd yet */
            return;
        }
        goto ack;
    case 0xA121:                                        /* GET_LINE_CODING */
        e0_send(cdc.line, 7, wlength);
        return;
    case 0x2122:                                        /* SET_CONTROL_LINE_STATE */
        cdc.dtr = s[2] & 1u;
        goto ack;
    case 0x2123:                                        /* SEND_BREAK */
        goto ack;
#endif
#if FELUCCA_UAC
    case 0x2201:                                        /* SET_CUR, endpoint: sampling frequency */
        if (s[4] != 0x84u || s[3] != 1u)
            goto stall;
        if (wlength) {
            uac.e0_rx = 1;
            sie_wr(S_INDEX, 0);
            sie_wr(S_CSR0, 0x40);                       /* the 3 bytes follow */
            return;
        }
        goto ack;
#if UAC_STOCK
    case 0x2101:                                        /* SET_CUR, AC interface: mute, volume, selector */
        if (s[4] != 0u || (s[5] != UAC_FU_ID && s[5] != UAC_SU_ID))
            goto stall;
        if (wlength) {
            uac.e0_rx = 1;                              /* (taken and ignored: the stream is the mix) */
            sie_wr(S_INDEX, 0);
            sie_wr(S_CSR0, 0x40);
            return;
        }
        goto ack;
    case 0xA181:                                        /* GET_CUR / MIN / MAX / RES, AC interface */
    case 0xA182:
    case 0xA183:
    case 0xA184: {
        static uint8_t v[2];
        uint32_t cs = s[3], rq = s[1];
        if (s[4] != 0u)
            goto stall;
        if (s[5] == UAC_SU_ID && rq == 0x81u) {         /* selector: input 1, always */
            v[0] = 1;
            e0_send(v, 1, wlength);
            return;
        }
        if (s[5] != UAC_FU_ID)
            goto stall;
        if (cs == 1u && rq == 0x81u) {                  /* mute: off */
            v[0] = 0;
            e0_send(v, 1, wlength);
            return;
        }
        if (cs == 2u) {                                 /* volume: 0 dB, from -60 to 0 in 1 dB */
            uint16_t x = rq == 0x82u ? 0xC400u : rq == 0x84u ? 0x0100u : 0;
            v[0] = (uint8_t)x;
            v[1] = (uint8_t)(x >> 8);
            e0_send(v, 2, wlength);
            return;
        }
        goto stall;
    }
#endif
    case 0xA281:                                        /* GET_CUR / MIN / MAX: the one rate */
    case 0xA282:
    case 0xA283: {
        static const uint8_t RATE[3] = {UAC_RATE & 0xFF, (UAC_RATE >> 8) & 0xFF, UAC_RATE >> 16};
        if (s[4] != 0x84u || s[3] != 1u)
            goto stall;
        e0_send(RATE, 3, wlength);
        return;
    }
#endif
    default:
        goto stall;
    }
ack:
    sie_wr(S_INDEX, 0);
    sie_wr(S_CSR0, 0x48);
    return;
stall:
    sie_wr(S_INDEX, 0);
    sie_wr(S_CSR0, 0x60);
}

/* SysEx assembly: only short commands matter here */
static void sysex_byte(uint8_t b)
{
    static const uint8_t UBOOT_KEY[6] = {0xF0, 0x22, 0x24, 0x35, 0x7D, 0xF7};
    if (b == 0xF0) {
        usb.sx_on = 1;
        usb.sx_len = 0;
#if FELUCCA_OTA
        sx_collect = !sx_ready;
        sx_pos = 0;
#endif
    }
    if (!usb.sx_on)
        return;
#if FELUCCA_OTA
    if (sx_collect && b != 0xF0 && b != 0xF7) {
        if (sx_pos < sizeof sx_frame)
            sx_frame[sx_pos++] = b;
        else
            sx_collect = 0;                             /* too long: not ours */
    }
#endif
    if (usb.sx_len < sizeof usb.sysex)
        usb.sysex[usb.sx_len++] = b;
    if (b == 0xF7) {
        uint32_t i, ok = usb.sx_len == 6u;
        for (i = 0; ok && i < 6u; i++)
            ok = usb.sysex[i] == UBOOT_KEY[i];
        if (ok)
            usb.uboot_req = 1;
#if FELUCCA_OTA
        else if (usb.sx_len == 6u && usb.sysex[1] == 0x22 && usb.sysex[2] == 0x24 && usb.sysex[3] == 0x35 &&
                 usb.sysex[4] == 0x7F)
            usb.ota_req = 1;
        else if (rkq_put())
            ;
        else if (sx_collect && sx_pos) {
            sx_frame_len = sx_pos;
            RING_PUBLISH();
            sx_ready = 1;                               /* main loop: ota_take() / ed_service() */
        }
        sx_collect = 0;
#endif
        usb.sx_on = 0;
    }
}

static void ep1_rx(void)
{
    uint32_t csr, n, i;
    sie_wr(S_INDEX, 1);
    csr = sie_rd(S_RXCSR1) | (sie_rd(S_RXCSR2) << 8);
    if (!(csr & 1u))
        return;
    n = sie_rd(S_RXCOUNT1) | (sie_rd(S_RXCOUNT2) << 8);
    if (n > 64u)
        n = 64u;
    fm1_usb_rx_sync();
    for (i = 0; i + 3u < n; i += 4u) {
        uint32_t cin = ep1rx[i] & 15u, pkt = (uint32_t)ep1rx[i] | (uint32_t)ep1rx[i + 1] << 8 |
                                            (uint32_t)ep1rx[i + 2] << 16 | (uint32_t)ep1rx[i + 3] << 24;
        if (cin >= 4u && cin <= 7u) {                   /* SysEx */
            uint32_t k, nb = cin == 4u || cin == 7u ? 3u : cin == 6u ? 2u : 1u;
            for (k = 0; k < nb; k++)
                sysex_byte(ep1rx[i + 1 + k]);
        } else if (((cin >= 8u && cin <= 0xEu) || (cin == 0xFu && ep1rx[i + 1] >= 0xF8u)) && mi_w - mi_r < MQ) {
            /* CIN 0xF: a single byte; the real-time ones (clock, start, continue, stop) matter */
            midi_in_q[mi_w % MQ] = pkt;
            RING_PUBLISH();
            mi_w++;
        }
    }
    usb.rx_pkts++;
    csr = (csr & ~0x164u) | 0x10u;
    sie_wr(S_RXCSR1, csr & 0xFFu);
    sie_wr(S_RXCSR2, csr >> 8);
}

#if FELUCCA_OTA
/* ---- SysEx frames for the main loop (ota.c / editor.c hooks; felucca.c and the
 * update loader supply ota_now_ms / ota_idle) ---- */
static uint32_t ota_now_ms(void);
static void ota_idle(void);

static int ota_wire_send(const uint8_t *p, uint32_t n)   /* F0..F7 -> USB-MIDI SysEx packets */
{
    uint32_t i = 0, t0 = ota_now_ms();
    sx_busy = 1;
    while (i < n) {
        uint32_t k = n - i >= 3u ? 3u : n - i, pkt;
        uint32_t cin = k == 3u && i + 3u < n ? 4u : k == 3u ? 7u : 4u + k;   /* 4 continues; 5/6/7 end */
        pkt = cin | (uint32_t)p[i] << 8 | (k > 1u ? (uint32_t)p[i + 1] << 16 : 0u) |
              (k > 2u ? (uint32_t)p[i + 2] << 24 : 0u);
        while (so_w - so_r >= SXQ) {
            if (!*(volatile uint8_t *)&usb.config || ota_now_ms() - t0 > 200u) {
                sx_busy = 0;
                return -1;
            }
            ota_idle();
        }
        sx_out_q[so_w % SXQ] = pkt;
        RING_PUBLISH();
        so_w++;
        i += k;
    }
    sx_busy = 0;
    return 0;
}
static int ota_frame_get(const uint8_t **p, uint32_t *n)
{
    if (!sx_ready)
        return 0;
    RING_PUBLISH();                                     /* read the frame only after the flag */
    *p = sx_frame;
    *n = sx_frame_len;
    return 1;
}
static void ota_frame_done(void)
{
    RING_PUBLISH();                                     /* done with the frame before the ISR may refill it */
    sx_ready = 0;
}
#endif

static void ep1_tx(void)
{
    uint32_t csr, n = 0;
#if FELUCCA_OTA
    if (mo_w == mo_r && so_w == so_r)
        return;
#else
    if (mo_w == mo_r)
        return;
#endif
    sie_wr(S_INDEX, 1);
    csr = sie_rd(S_TXCSR1);
    if (csr & 0x01u)
        return;                                         /* previous packet still pending */
    if (csr & 0x80u)
        sie_wr(S_TXCSR1, csr & ~0x80u);
#if FELUCCA_OTA
    while (so_r != so_w && n < 64u) {                   /* SysEx first, never split by notes */
        uint32_t pkt = sx_out_q[so_r % SXQ];
        ep1tx[n] = (uint8_t)pkt;
        ep1tx[n + 1] = (uint8_t)(pkt >> 8);
        ep1tx[n + 2] = (uint8_t)(pkt >> 16);
        ep1tx[n + 3] = (uint8_t)(pkt >> 24);
        n += 4u;
        so_r++;
    }
    while (!sx_busy && so_r == so_w && mo_r != mo_w && n < 64u) {
#else
    while (mo_r != mo_w && n < 64u) {
#endif
        uint32_t pkt;
        RING_PUBLISH();                                 /* the audio ISR (producer) can preempt us: */
        pkt = midi_out_q[mo_r % MQ];                    /* slot read strictly between the index checks */
        ep1tx[n] = (uint8_t)pkt;
        ep1tx[n + 1] = (uint8_t)(pkt >> 8);
        ep1tx[n + 2] = (uint8_t)(pkt >> 16);
        ep1tx[n + 3] = (uint8_t)(pkt >> 24);
        n += 4u;
        RING_PUBLISH();
        mo_r++;
    }
    if (!n)
        return;
    fm1_usb_ep_send(1, ep1tx, n);
    sie_wr(S_TXCSR1, sie_rd(S_TXCSR1) | 0x01u);
    usb.tx_pkts++;
}

#if FELUCCA_CDC
static void ep3_rx(void)                                /* leaves the packet (NAK) while the ring is full */
{
    uint32_t csr, n, i;
    sie_wr(S_INDEX, 3);
    csr = sie_rd(S_RXCSR1) | (sie_rd(S_RXCSR2) << 8);
    if (!(csr & 1u)) {
        cdc.rx_pend = 0;
        return;
    }
    n = sie_rd(S_RXCOUNT1) | (sie_rd(S_RXCOUNT2) << 8);
    if (n > 64u)
        n = 64u;
    if (CI_N - (ci_w - ci_r) < n)
        return;                                         /* rx_pend stays: retried next poll */
    cdc.rx_pend = 0;
    fm1_usb_rx_sync();
    for (i = 0; i < n; i++)
        cdc_in[(ci_w + i) % CI_N] = ep3rx[i];
    RING_PUBLISH();
    ci_w += n;
    cdc.rx_pkts++;
    csr = (csr & ~0x164u) | 0x10u;
    sie_wr(S_RXCSR1, csr & 0xFFu);
    sie_wr(S_RXCSR2, csr >> 8);
}

static void ep3_tx(void)                                /* <= 63 bytes per packet: never needs a ZLP */
{
    uint32_t csr, n = 0;
    if (co_w == co_r)
        return;
    sie_wr(S_INDEX, 3);
    csr = sie_rd(S_TXCSR1);
    if (csr & 0x01u)
        return;
    if (csr & 0x80u)
        sie_wr(S_TXCSR1, csr & ~0x80u);
    while (co_r != co_w && n < 63u)
        ep3tx[n++] = cdc_out[co_r++ % CO_N];
    fm1_usb_ep_send(3, ep3tx, n);
    sie_wr(S_TXCSR1, sie_rd(S_TXCSR1) | 0x01u);
    cdc.tx_pkts++;
}
#endif

#if FELUCCA_UAC
/* ---- the audio input: audio.c produces (render start, then each block), TIMER5 consumes ---- */
static uint32_t uac_owed(void) { return uac.acc / 10u; }   /* frames the next packets take on top of their pace */
static __attribute__((noinline)) void uac_render_start(void)   /* audio ISR, before a half buffer renders */
{
    uac.feed = uac.alt && usb.config && uac.flowing;
    if (!uac.feed) {
        uac.go = 0;                                     /* not read (yet / any more): prime when it is */
        return;
    }
    if (!uac.go) {                                      /* (re)start: silence ahead, then this render */
        uint32_t i, g;
        ua_r = 0;                                       /* (nobody reads yet: uac.go) */
        for (i = 0; i < UA_PRIME; i++)
            for (g = 0; g < UAC_CH; g++)
                ua_ring[(i % UA_N) * UAC_CH + g] = 0;
        RING_PUBLISH();
        ua_w = UA_PRIME;
        uac.win_min = 0xFFFFFFFFu;
        uac.win_n = 0;
        uac.rs_trim = 1.0e-3f;                          /* X0X's I2S: ~44,145 Hz (measured) */
        uac.rs_step = 1.0f + uac.rs_trim;
        ua_pos = 0.0f;
        for (g = 0; g < UAC_GROUPS; g++) {
            uac_grp_t *q = &ua_grp[g];
            for (i = 0; i < 3u; i++)
                q->h[0][i] = q->h[1][i] = 0.0f;
            q->live = 0;
        }
        RING_PUBLISH();
        uac.go = 1;
    }
}

/* the fill just before a block goes in: the ring's low point. Each UA_WIN, the window's lowest
 * decides whether the packets owe a few frames more (fill too high) or fewer (too low). */
static void uac_window(uint32_t fill)
{
    if (fill < uac.win_min)
        uac.win_min = fill;
    if (++uac.win_n < UA_WIN)
        return;
    uac.fill_min = uac.win_min;
    if (uac.win_min < uac.fill_lo)
        uac.fill_lo = uac.win_min;
    if (uac.win_min > uac.fill_hi)
        uac.fill_hi = uac.win_min;
    {   /* fill too high: take input faster (fewer frames out per frame in), and the other way */
        float err = (float)(int32_t)((uac.win_min > UA_MID + 700u ? UA_MID + 700u : uac.win_min) - UA_MID);
        /* a step change d moves the fill ~8,400 d frames a window: proportional 1e-5 settles in a
         * few seconds, an error of 50 frames is 0.05 % (under a cent); the trim learns the drift */
        uac.rs_trim += err * 1.0e-6f;                   /* integral: the clocks' drift */
        uac.rs_trim = uac.rs_trim > 8.0e-3f ? 8.0e-3f : uac.rs_trim < -8.0e-3f ? -8.0e-3f : uac.rs_trim;
        uac.rs_step = 1.0f + uac.rs_trim + err * 1.0e-5f;
    }
    uac.windows++;
    uac.win_min = 0xFFFFFFFFu;
    uac.win_n = 0;
}

static inline __attribute__((always_inline)) int16_t uac_q16(float y)      /* rounded; a compare where nothing clips */
{
    int32_t v = (int32_t)(y + 32768.5f);
    if ((uint32_t)v > 65535u)
        v = v < 0 ? 0 : 65535;
    return (int16_t)(v - 32768);
}

/* audio ISR, before each block renders: the window and step for the block, and where its output frames fall
 * (Catmull-Rom cubic). The weights cost as much as a channel's sum, so all the groups share them: the stream took
 * a fifth of the CPU when each worked out its own */
static __attribute__((noinline)) void uac_places(uint32_t arg);
#ifndef UA_AHEAD
#define UA_AHEAD(fn) 0                                  /* 1: the second core is at it, and through before it gets its next job (x0x.c) */
#endif
static uint8_t ua_alone;                                /* 1: the engine didn't play this block (main_fm1.c), so no job for the second core */
static __attribute__((noinline)) void uac_block(void)
{
    uint32_t g;
    if (!uac.feed)
        return;
    {
        uint32_t fill = ua_w - ua_r, owed = uac_owed();
        uac_window(fill > owed ? fill - owed : 0u);
    }
    ua_blk_w = ua_w;
    for (g = 0; g < UAC_GROUPS; g++)
        ua_grp[g].in = ua_grp[g].out = 0;
    if (ua_alone || !UA_AHEAD(uac_places))
        uac_places(0);
}
/* where the block's output frames fall and their weights: while the first core looks at the sequencer */
static __attribute__((noinline)) void uac_places(uint32_t arg)
{
    const uint32_t room = UA_N - (ua_blk_w - ua_r);
    uint32_t i, k = 0;
    float pos = ua_pos;
    const float step = uac.rs_step;
    (void)arg;
    ua_ncut = 0;
    for (i = 0; i < UA_HALF; i++) {                      /* each frame in: as many out as the step gives */
        while (pos < 1.0f) {
            const float t = pos;
            pos += step;
            if (k >= room || k >= UA_OUT) {              /* nobody reads: drop the frame (every group alike) */
                uac.overruns++;
                continue;
            }
            ua_wt[k][0] = ((-0.5f * t + 1.0f) * t - 0.5f) * t;
            ua_wt[k][1] = ((-1.5f * t + 2.0f) * t + 0.5f) * t;
            ua_wt[k][2] = (0.5f * t - 0.5f) * t * t;
            if (k && i != ua_at[k - 1u] + 1u && ua_ncut < UA_CUTS)
                ua_cut[ua_ncut++] = (uint16_t)k;
            ua_at[k++] = (uint8_t)i;
        }
        pos -= 1.0f;
    }
    ua_pos = pos;
    ua_nout = k;
}

/* a stretch of one channel into the ring: p[0] is three frames before the block's input frame 0; g: its gain. For each output
 * y = p1 + c0 (p0 - p1) + c1 (p2 - p1) + c2 (p3 - p1), times g, rounded, kept to 16 bits */
#ifdef __PI32V2__
#define UA_ROW 3u                                       /* the rest of them by fours (hal/pi32_usb.h) */
#else
#define UA_ROW ~0u
#endif
static inline __attribute__((always_inline)) int16_t uac_one(const float *q, const float *c, float g)
{
    const float p1 = q[1];
    return uac_q16((p1 + c[0] * (q[0] - p1) + c[1] * (q[2] - p1) + c[2] * (q[3] - p1)) * g);
}
/* the outputs from k on, m of them: in rows where each output's four samples are the last one's a place on, all but one or two of a block */
static __attribute__((noinline)) void uac_chan(int16_t *o, const float *p, uint32_t k, float g, uint32_t m)
{
    const float *c = ua_wt[k];
    uint32_t j = 0;
    while (m) {
        const float *q = p + ua_at[k];
        uint32_t row;
        while (j < ua_ncut && ua_cut[j] <= k)
            j++;
        row = j < ua_ncut ? ua_cut[j] - k : ua_ncut < UA_CUTS ? m : 1u;
        row = row < m ? row : m;
        m -= row;
        k += row;
        for (; row & UA_ROW; row--, o += UAC_CH, c += 3)
            *o = uac_one(q++, c, g);
#ifdef __PI32V2__
        if (row)
            PI32_USB_ROW(o, q, c, g, row >> 2, UAC_CH);
#endif
    }
}
/* a stretch of a group, one channel or (r) a pair: l[0], r[0] are three frames before the block's input frame `in`; the
 * outputs from..to */
static __attribute__((noinline)) void uac_put(const float *l, const float *r, float g, uint32_t in, uint32_t from, uint32_t to, uint32_t ch)
{
    while (from < to) {
        const uint32_t w = (ua_blk_w + from) % UA_N, m = UA_N - w < to - from ? UA_N - w : to - from;   /* up to the ring's end, then on */
        int16_t *o = &ua_ring[w * UAC_CH + ch];
        uac_chan(o, l - in, from, g, m);
        if (r)
            uac_chan(o + 1, r - in, from, g, m);
        from += m;
    }
}
static void uac_zero(uint32_t from, uint32_t to, uint32_t ch, uint32_t nc)
{
    uint32_t w = (ua_blk_w + from) % UA_N;
    for (; from < to; from++, w = w + 1u < UA_N ? w + 1u : 0u) {
        int16_t *o = &ua_ring[w * UAC_CH + ch];
        o[0] = 0;
        if (nc == 2u)
            o[1] = 0;
    }
}

/* one group's next n input frames, l and (a pair) r times g; l 0: silence. Channels ch.. The first three outputs or so
 * reach back into the stretch before (q->h, the gain in it); the rest are read where the engine left them. */
#define UA_BIT 64u                                      /* frames at a time where they are converted or ramped first, on */
typedef float ua_in_t[2][UA_BIT];                       /* the caller's stack: the two cores resample groups at once */
static void uac_run(uac_grp_t *q, const float *l, const float *r, float g, uint32_t n, uint32_t ch, uint32_t nc)
{
    const uint32_t from = q->out, in = q->in;
    uint32_t to = from, mid = from, c, i, k, end;
    if (n > UA_HALF - in)
        n = UA_HALF - in;                               /* (a block holds no more) */
    if (!n)
        return;
    end = in + n;
    if (n > 8u && from + n - 4u < ua_nout)              /* (an output a frame, one more or less in 100) */
        to = from + n - 4u;
    while (to < ua_nout && ua_at[to] < end)
        to++;
    if (!l && !q->live) {
        uac_zero(from, to, ch, nc);
    } else {
        float h[2][6];
        k = n < 3u ? n : 3u;
        while (mid < to && ua_at[mid] < in + k)
            mid++;
        for (c = 0; c < nc; c++) {
            const float *x = l ? (c ? r : l) : 0;
            for (i = 0; i < 3u; i++)
                h[c][i] = q->h[c][i];
            for (i = 0; i < k; i++)
                h[c][3u + i] = x ? x[i] * g : 0.0f;
            for (i = 0; i < 3u; i++)
                q->h[c][i] = n < 3u ? h[c][n + i] : x ? x[n - 3u + i] * g : 0.0f;
        }
        uac_put(h[0], nc == 2u ? h[1] : 0, 1.0f, in, from, mid, ch);
        if (l)
            uac_put(l - 3, nc == 2u ? r - 3 : 0, g, in, mid, to, ch);
        else
            uac_zero(mid, to, ch, nc);
        q->live = (uint8_t)(l || n < 3u);
    }
    q->in = end;
    q->out = to;
}

/* one side of the main output (uac_tap), on either core: arg: frames, 0x10000 the right one. Each side has its own
 * history and its own channel */
#ifndef UA_SHARE
#define UA_SHARE(fn, arg) 0                             /* 1: the second core has it (x0x.c) */
#define UA_SHARE_WAIT() 0                               /* 0: it is done */
#endif
static const int32_t *ua_tap_out;
static void (*const volatile uac_run_ram)(uac_grp_t *, const float *, const float *, float, uint32_t, uint32_t, uint32_t) = uac_run;   /* (HOT: too far to call) */
static __attribute__((noinline)) void uac_tap_side(uint32_t arg)
{
    float x[UA_BIT];
    const uint32_t c = arg >> 16;
    const int32_t *out = ua_tap_out + c;
    uint32_t i, k, n = arg & 0xFFFFu;
    for (; n; n -= k, out += 2u * k) {
        k = n < UA_BIT ? n : UA_BIT;
        for (i = 0; i < k; i++)
            x[i] = (float)(out[2u * i] >> 8);
        uac_run_ram(&ua_grp[c ? UAC_GROUPS - 1u : 0u], x, 0, 1.0f, k, c, 1u);
    }
}
/* audio ISR: one block of the master output, 24-bit in int32 (X0X); publishes the block's frames
 * (the stems' groups wrote theirs during the render) */
static __attribute__((noinline)) void uac_tap(const int32_t *out, uint32_t n)
{
    int there;
    if (!uac.feed)
        return;
    if (n > UA_HALF)
        n = UA_HALF;
    ua_tap_out = out;
    there = !ua_alone && UA_SHARE(uac_tap_side, 1u << 16 | n);
    uac_tap_side(n);
    if (!there || UA_SHARE_WAIT())
        uac_tap_side(1u << 16 | n);
    RING_PUBLISH();
    ua_w = ua_blk_w + ua_grp[0].out;
}

#if UAC_CH > 2
/* audio ISR, from the engine's render: a stem group's n frames (a stretch of the block; the
 * stretches of a block add up to the block). ch: the first channel, from 2 (0-based); nc: 1 or 2
 * channels; l, r: the stem (l NULL: silent). g0..g1: a gain ramp over the stretch. The
 * stem's 1.0 is the main output's full scale (uac.stem_scale). */
static void uac_stem(uint32_t ch, uint32_t nc, const float *l, const float *r, float g0, float g1, uint32_t n)
{
    ua_in_t x;
    uac_grp_t *q;
    uint32_t i, c, k, at;
    float g, dg;
    if (!uac.feed || ch < 2u || nc < 1u || nc > 2u || ch + nc > UAC_CH || !n || n > UA_HALF)
        return;
    g = g0 * uac.stem_scale;
    dg = (g1 - g0) * uac.stem_scale / (float)n;
    q = &ua_grp[ch - 1u];                               /* one per first channel */
    if (!l || dg == 0.0f) {
        uac_run(q, l, r, g, n, ch, nc);
        return;
    }
    for (at = 0; at < n; at += k) {
        k = n - at < UA_BIT ? n - at : UA_BIT;
        for (c = 0; c < nc; c++) {
            const float *in = (c ? r : l) + at;
            float h = g;
            for (i = 0; i < k; i++, h += dg)
                x[c][i] = in[i] * h;
        }
        g += dg * (float)k;
        uac_run(q, x[0], x[1], 1.0f, k, ch, nc);
    }
}
#endif

/* the next packet into d: 44 / 45 frames, the 44.1 pattern, from the ring or, until it is
 * primed, silence. An empty ring repeats the last frame. Returns the frame count. */
#ifndef UA_OWE
#define UA_OWE 300u              /* frames the packets may owe the host (~160 packets to repay at 10 ch): what a gap
                                  * held up. The ring holds them meanwhile (uac_owed), and has no room for more */
#endif
#ifndef UAC_FRAME
#define UAC_FRAME() (uac_rd(S_FRAME1) | (uac_rd(S_FRAME2) & 7u) << 8)   /* USB frame number, 11 bits */
#endif
/* the next packet's frames (RAM code uses it too, uac_erase_poll: no division, it might be a call) */
static inline __attribute__((always_inline)) uint32_t uac_due(uint32_t f)   /* f: UAC_FRAME() */
{
    uint32_t n = 0, e;
    /* frames owed by the clock, not by packets: a frame whose IN token found nothing queued (the
     * ISR late) is paid back by the next packets, up to UA_MAXF each (macOS measured 93 % without) */
    e = uac.havef ? ((f - uac.lastf) & 0x7FFu) : 1u;
    uac.lastf = (uint16_t)f;
    uac.havef = 1;
    if (e > 16u)                                        /* the host paused: no burst afterwards */
        e = 1;
    uac.acc += e * (UAC_RATE / 100u);
    while (uac.acc >= 10u && n < UA_MAXF) {
        uac.acc -= 10u;
        n++;
    }
    if (uac.acc > 10u * UA_OWE)                         /* a longer gap is lost, not repaid */
        uac.acc = 10u * UA_OWE;
    return n;
}

/* sie_rd and sie_wr for the stream, in RAM beside the timer's tick (HOT, tools/build.py) */
static __attribute__((noinline)) uint32_t uac_rd(uint32_t r) { return sie_rd_in(r); }
static __attribute__((noinline)) void uac_wr(uint32_t r, uint32_t v) { sie_wr_in(r, v); }
typedef uint32_t __attribute__((may_alias)) uac_w_t;
typedef char uac_five_words[UAC_CH == 10 ? 1 : -1];
static inline __attribute__((always_inline)) uint32_t uac_packet(int16_t *d)
{
    uint32_t n = uac_due(UAC_FRAME()), r, fill, k, i, j;
    if (!uac.go) {
        for (i = 0; i < n * UAC_CH; i++)
            d[i] = 0;
        return n;
    }

    r = ua_r;
    fill = ua_w - r;

    RING_PUBLISH();                                     /* the slots after the index */
    k = fill < n ? fill : n;
    for (i = 0; i < k;) {                               /* up to the ring's end, then from its start */
        uint32_t at = (r + i) % UA_N, m = UA_N - at < k - i ? UA_N - at : k - i;
        const uac_w_t *s = (const uac_w_t *)(const void *)&ua_ring[at * UAC_CH];      /* (a frame is five words, on a word on both sides) */
        uac_w_t *o = (uac_w_t *)(void *)&d[i * UAC_CH];
        uint32_t f = m;
        do {
            const uint32_t a0 = s[0], a1 = s[1], a2 = s[2], a3 = s[3], a4 = s[4];
            o[0] = a0;
            o[1] = a1;
            o[2] = a2;
            o[3] = a3;
            o[4] = a4;
            s += 5;
            o += 5;
        } while (--f);
        i += m;
    }
    if (k < n) {
        uac.underruns++;
        for (; i < n; i++)
            for (j = 0; j < UAC_CH; j++)
                d[i * UAC_CH + j] = k ? d[(k - 1u) * UAC_CH + j] : uac.last[j];
    }
    for (j = 0; j < UAC_CH; j++)
        uac.last[j] = d[(n - 1u) * UAC_CH + j];
    RING_PUBLISH();
    ua_r = r + k;
    uac.pkts++;
    uac.frames += n;
    return n;
}

/* A few bytes are programmed with interrupts off and everything plays on (a skin's mark, storage.c st_mark): the packets due
 * meanwhile. Their frames are taken out of the ring beforehand, into main RAM: the ring lives in the flash cache's ways
 * (x0x.c), and nothing here needs those while the flash is off. */
static const int16_t *uac_live;         /* the frames from uac_live_r on, uac_live_n of them */
static uint32_t uac_live_r, uac_live_n;
static __attribute__((noinline)) void uac_live_take(int16_t *to, uint32_t max)   /* interrupts off, the flash still on */
{
    const uint32_t r = ua_r, fill = ua_w - r, n = fill < max ? fill : max;
    uint32_t i, j;
    RING_PUBLISH();
    for (i = 0; i < n; i++) {
        const int16_t *s = &ua_ring[((r + i) % UA_N) * UAC_CH];
        for (j = 0; j < UAC_CH; j++)
            to[i * UAC_CH + j] = s[j];
    }
    uac_live = to;
    uac_live_r = r;
    uac_live_n = n;
}
/* A packet while the flash is off, for its RAM driver. live: the sound put by, the same to the bit as uac_packet's
 * (tests/host/uac_test.c); else, or before the ring is primed, silence, and the ring waits as it is. No calls, no division; the
 * loops are kept loops, since a memcpy or memset would be a call into the flash. */
static inline __attribute__((always_inline)) uint32_t uac_off_packet(int16_t *d, uint32_t f, uint32_t live)
{
    const uint32_t n = uac_due(f), at = ua_r - uac_live_r;
    const int16_t *s = uac_live + at * UAC_CH;
    uint32_t k = 0, i, j;
    live = live && uac.go;
    if (live) {
        k = at < uac_live_n ? uac_live_n - at : 0u;
        if (k < n)
            uac.underruns++;
        else
            k = n;
        ua_r += k;
        uac.pkts++;
        uac.frames += n;
    }
    for (i = 0; i < n; i++)
        for (j = 0; j < UAC_CH; j++) {
            const int16_t v = (int16_t)(i < k ? *s++ : live ? uac.last[j] : 0);   /* (an empty ring repeats the last frame) */
            *d++ = uac.last[j] = v;
            RING_PUBLISH();
        }
    return n;
}

/* audio ISR, before the first two halves after an erase: the first comes wherever the erase ended (without room
 * made for it, the ring may overflow) and the second at the halves' own pace again, so between them the ring
 * holds up to a half too much, and the resampler would bend the pitch for seconds to work it off (6 cents).
 * If all it holds is silence, set the fill right at once. */
static __attribute__((noinline)) void uac_refit(void)
{
    uint32_t r = ua_r, w = ua_w, to, i, j;
    if (!uac.feed || !uac.go)
        return;
    for (i = r; i != w; i++)
        for (j = 0; j < UAC_CH; j++) {
            int32_t v = ua_ring[(i % UA_N) * UAC_CH + j];
            if (v > 32 || v < -32)
                return;                                 /* over -60 dBFS: heard, leave it whole */
        }
    to = ua_r + UA_MID + uac_owed();                    /* (without the owed, they emptied it before each block) */
    for (i = w; (int32_t)(to - i) > 0; i++)
        for (j = 0; j < UAC_CH; j++)
            ua_ring[(i % UA_N) * UAC_CH + j] = 0;
    RING_PUBLISH();
    ua_w = to;                                          /* the reader may move on meanwhile: a packet at most */
    uac.win_min = 0xFFFFFFFFu;
    uac.win_n = 0;
}

/* TIMER5, 2 kHz, also nested in the render: the host takes one packet per 1 ms frame; queue the
 * next one as soon as the last has gone (TxPktRdy clear). Not paced on SOF-pending (see usb_poll).
 * The ring is fed only while the host reads: it often selects alt 1 long before its first IN token,
 * and a recorder may stop reading without going back to alt 0 (a packet waiting > 20 ms). */
#define UA_REST (UAC_CH >= 10u ? 5u : 0u)               /* polls (10 kHz) to leave out after a packet is queued */
static inline __attribute__((always_inline)) void uac_service(void)
{
    uint32_t csr, n;
    if (!usb.up || !usb.config || !uac.alt)
        return;
    if (uac.wait < UA_REST) {                           /* a packet alone takes ~0.65 ms on the bus, so the one */
        uac.wait++;                                     /* just queued cannot have gone yet: the registers are slow */
        return;
    }
    uac_wr(S_INDEX, 4);
    csr = uac_rd(S_TXCSR1);
    if (csr & 0x01u) {                                  /* still queued */
        if (uac.wait < 255u && ++uac.wait == 200u && uac.flowing) {   /* ~20 ms at 10 kHz */
            uac.flowing = 0;
            uac.stalls++;
        }
        return;
    }
    if (uac.queued) {
        if (csr & 0x04u)
            uac.missed++;                               /* UnderRun: an IN token found nothing queued */
        uac.flowing = 1;
    }
    uac.queued = 1;
    uac.wait = 0;
    ep4_k ^= 1u;
    n = uac_packet(ep4tx[ep4_k]);
    fm1_usb_ep4_send(ep4tx[ep4_k], n * UAC_FB);
    uac_wr(S_TXCSR1, 0x01);                             /* TxPktRdy (and UnderRun cleared) */
}

/* uac_service while a flash sector is erased, IRQs and XIP off (x0x.c flash_erase_hook): everything is
 * inlined into the RAM flash driver. A register that does not answer ends this round; the next one or
 * usb_poll tries again. */
#ifndef UAC_MARK
#define UAC_MARK(k, v) ((void)0)                       /* (x0x.c's black box: how far a poll came) */
#endif
static inline __attribute__((always_inline)) uint32_t uac_ram_sie(uint32_t rd, uint32_t r, uint32_t v)
{
    uint32_t n = 2000;
    if (rd)
        fm1_usb_sie_rd_start(r);
    else
        fm1_usb_sie_wr_start(r, v);
    while (!fm1_usb_sie_done())
        if (!--n)
            return 0x100u;
    return rd ? fm1_usb_sie_data() : 0;
}
static inline __attribute__((always_inline)) void uac_erase_poll(uint32_t live)   /* live: the ring's sound, not silence */
{
    uint32_t k, n, f1, f2;
    if (!usb.up || !usb.config || !uac.alt || !fm1_usb_sie_on())
        return;
    UAC_MARK(1, 0);
    if (uac_ram_sie(0, S_INDEX, 4))
        return;
    UAC_MARK(2, 0);
    k = uac_ram_sie(1, S_TXCSR1, 0);
    UAC_MARK(3, k);
    if (k & 0x101u) {                                   /* still queued */
        if (uac.wait < UA_REST)
            uac.wait = UA_REST;                         /* uac_service's rest stood still with the interrupts off: were it still */
        return;                                         /* to be sat out afterwards, the next packet could be too late */
    }
    if (uac.queued && (k & 0x04u))
        uac.missed++;
    f1 = uac_ram_sie(1, S_FRAME1, 0);
    UAC_MARK(4, f1);
    f2 = uac_ram_sie(1, S_FRAME2, 0);
    if ((f1 | f2) & 0x100u)
        return;
    UAC_MARK(5, f2);
    uac.queued = 1;
    uac.wait = 0;
    k = ep4_k ^ 1u;
    ep4_k = (uint8_t)k;
    n = uac_off_packet(ep4tx[k], f1 | (f2 & 7u) << 8, live);
    UAC_MARK(6, n);
    fm1_usb_ep4_send(ep4tx[k], n * UAC_FB);
    UAC_MARK(7, n);
    (void)uac_ram_sie(0, S_TXCSR1, 0x01);
    UAC_MARK(8, n);
}
#endif

static void usb_poll(void)                              /* TIMER5 ISR, 2 kHz (the audio stream: uac_service, after it) */
{
    uint32_t iu, it, ir;
    if (!usb.up)
        return;
    if (fm1_usb_sof_take()) {                           /* SOF pending: not a reliable "host is there", */
                                                        /* it keeps firing with the cable out */
        usb.sof_seen++;
        usb.no_sof = 0;
    } else if (++usb.no_sof > usb.max_gap) {
        usb.max_gap = usb.no_sof;
    }
    if (usb.config) {                                   /* the frame number only advances with a real host */
        static uint32_t tick;
        if (++tick >= 20u) {                            /* every 20 polls = 10 ms */
            uint16_t f;
            tick = 0;
            f = (uint16_t)(sie_rd(S_FRAME1) | (sie_rd(S_FRAME2) & 7u) << 8);
            if (f != usb.frame) {
                usb.frame = f;
                usb.frame_same = 0;
                usb.suspended = 0;
            } else if (++usb.frame_same >= 10u && !usb.suspended) {   /* 100 ms frozen: unplugged / host asleep */
                usb.suspended = 1;
                usb.frame_stalls++;
            }
        }
    }
    iu = sie_rd(S_INTRUSB);
#ifdef FELUCCA_LOADER
    it = sie_rd(S_INTRTX1) | sie_rd(S_INTRTX2) << 8;    /* the update loader reads both */
    ir = sie_rd(S_INTRRX1) | sie_rd(S_INTRRX2) << 8;
#else
    it = sie_rd(S_INTRTX1);                             /* EP0..7 only: skipping INTR*2 saves */
    ir = sie_rd(S_INTRRX1);                             /* 2 SIE round trips per poll */
#endif
    if (iu & 0x01u) {                                   /* suspend: the bus went idle */
        usb.suspends++;
        usb.suspended = 1;
    }
    if (iu & 0x02u)                                     /* resume */
        usb.suspended = 0;
    if (iu & 0x04u) {                                   /* bus reset */
        usb.resets++;
        sie_wr(S_FADDR, 0);
        usb.config = 0;
        usb.suspended = 0;
        mo_r = mo_w;                                    /* nothing stale for the next host */
        usb.sx_on = 0;
#if FELUCCA_OTA
        so_r = so_w;
        sx_collect = 0;
#endif
        usb.e0_tx = 0;
        usb.has_pend_addr = 0;
#if FELUCCA_CDC
        cdc.dtr = 0;
        cdc.e0_rx = 0;
        cdc.rx_pend = 0;
#endif
#if FELUCCA_UAC
        uac.e0_rx = 0;
        uac_stream(0);
#endif
        fm1_usb_ep0_buf(ep0buf);
        sie_wr(S_INTRUSBE, 0x07);
        sie_wr(S_INTRTX1E, 0x01);
        sie_wr(S_INTRRX1E, 0);
    }
    if (it & 0x01u)
        ep0_service();
    if (ir & 0x02u)
        ep1_rx();
    if (usb.config)
        ep1_tx();
#if FELUCCA_CDC
    if (usb.config) {
        if (ir & 0x08u)
            cdc.rx_pend = 1;
        if (cdc.rx_pend)                                /* not every poll: 3 SIE round trips each */
            ep3_rx();
        if (cdc.dtr)
            ep3_tx();
    }
#endif
}

static void usb_start(void)                             /* boot, or main-loop retry while usb.up == 0 */
{
    usb.timeouts = 0;
    fm1_usb_reset();                                    /* reset whatever the ROM left */
    fm1_delay_ms(25);
    fm1_usb_attach(ep0buf);
    sie_wr(S_POWER, 0x60);
    sie_wr(S_INTRUSBE, 0x07);                           /* suspend, resume, reset (polled) */
    sie_wr(S_INTRTX1E, 0x01);
    sie_wr(S_INTRTX2E, 0);
    sie_wr(S_INTRRX1E, 0);
    sie_wr(S_INTRRX2E, 0);
    fm1_usb_ep_enable(0x1Fu);
    usb.up = usb.timeouts < 3u;                         /* a dead SIE leaves USB off */
}

/* Powered on without a cable, the SIE does not answer and usb_start leaves
 * USB off: retry once a second from the main loop so a cable plugged in
 * later still enumerates. */
static void usb_retry(uint32_t now_ms)
{
    static uint32_t t;
    if (usb.up || usb.detached || now_ms - t < 1000u)
        return;
    t = now_ms;
    usb.retries++;
    usb_start();
}

static void usb_detach(void)
{
    usb.detached = 1;
    usb.up = 0;
    fm1_usb_off();
}
