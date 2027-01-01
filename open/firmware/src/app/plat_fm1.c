/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X platform on the FM-1: plat.h over Felucca's HAL, panel map, USB rings and storage.
 * Part of the unity build (x0x.c), after the HAL, usb.c, storage.c and panel.c. */

uint32_t plat_ms(void) { return fm1_ms; }

uint32_t plat_buttons(void)
{
    uint32_t raw = fm1_in.buttons, out = 0, i;
    for (i = 0; i < NB; i++)
        if (raw & (1u << panel.btn[i]))
            out |= 1u << i;
    return out;
}

uint32_t plat_keys(void) { return fm1_in.notes & ((1u << NKEYS) - 1u); }

/* each key's press and release, stamped by the timer ISR right after the scan (key_stamp): a tap is told from a
 * hold by the keys' own times, not by when the main loop got round to them (fm1-x0x#47: a step that would not come
 * off, its quick tap read as a hold after a long frame) */
static uint32_t key_was;
static uint16_t key_dn[NKEYS], key_len[NKEYS];  /* (16 bits of milliseconds, for RAM: a hold wraps round at 65.5 s,
                                                 * so one let go just then would read as a tap) */
static inline __attribute__((always_inline)) void key_stamp(uint32_t now)
{
    uint32_t keys = fm1_in.notes & ((1u << NKEYS) - 1u), ch = keys ^ key_was;
    key_was = keys;
    for (int k = 0; ch; k++, ch >>= 1)
        if (ch & 1u) {
            if (keys >> k & 1u)
                key_dn[k] = (uint16_t)now;
            else
                key_len[k] = (uint16_t)((uint16_t)now - key_dn[k]);
        }
}
uint32_t plat_key_tap_ms(int k)
{
    if (k < 0 || k >= NKEYS)
        return 0xFFFFu;
    return key_was >> k & 1u ? (uint16_t)((uint16_t)fm1_ms - key_dn[k]) : key_len[k];
}

int32_t plat_enc(int role)
{
    if (role < 0 || role >= NE)
        return 0;
    return fm1_enc_take(panel.enc[role]) * panel.dir[role];
}

static volatile uint32_t master_q12 = 2048;
uint32_t plat_master(void) { return master_q12; }
void plat_usb_stem(uint32_t ch, uint32_t nc, const float *l, const float *r, float g0, float g1, uint32_t n)
{
#if FELUCCA_UAC && UAC_CH > 2
    uac.stem_scale = 1.0f;                          /* the engine's gains carry the scale */
    uac_stem(ch, nc, l, r, g0, g1, n);
#else
    (void)ch, (void)nc, (void)l, (void)r, (void)g0, (void)g1, (void)n;
#endif
}
uint32_t plat_usb_peaks(uint16_t *pk)             /* every 4th frame of the ring's newest 1024: enough for a meter */
{
#if FELUCCA_UAC
    uint32_t w = ua_w, i, c;
    if (!uac.go || !uac.flowing || w < 1024u)
        return 0;
    for (c = 0; c < UAC_CH; c++) {
        const int16_t *r = &ua_ring[c];
        int32_t m = 0;
        for (i = w - 1024u; i != w; i += 4u) {
            int32_t x = r[i % UA_N * UAC_CH];
            x = x < 0 ? -x : x;
            m = x > m ? x : m;
        }
        pk[c] = (uint16_t)(m > 32767 ? 32767 : m);
    }
    return UAC_CH;
#else
    (void)pk;
    return 0;
#endif
}

/* the battery: ADC ch3 (its divider), smoothed by the main loop (batt.h). There is no charger line, so a USB host means
 * power, and a plain charger can't be told from the battery */
static int32_t batt_raw;
int plat_battery(void)
{
    if (usb.config && !usb.suspended)
        return 4;
    if (!batt_raw)
        return -1;
    {
        static int bars = -1;
        return bars = batt_bars(batt_raw, bars);
    }
}

/* LEDs: the picture is built off-line and copied one byte per column (Felucca: clearing
 * and relighting would let the 10 kHz scan catch the dark gap and flicker) */
static uint8_t led_pos[FM1_NKEY];
static void led_pos_init(void)
{
    uint32_t id, p, r;
    for (id = 0; id < FM1_NKEY; id++) {
        led_pos[id] = 0xFF;
        for (p = 0; p < FM1_NCOL; p++)
            for (r = 1; r < 5u; r++)
                if (FM1_KEYMAP[r][p] == (int8_t)id)
                    led_pos[id] = (uint8_t)((p << 3) | r);
    }
}
/* Glow: every button not lit is lit dim, on one scan frame in GLOW_DIV (the HAL's fm1_led_dim) */
#define GLOW_DIV 4u
static uint8_t glow_on = 1;
void plat_glow(int on) { glow_on = (uint8_t)(on != 0); }
/* PLAY has two LEDs: its red at the button's own position, a green at the keyless matrix position
 * column 8, row PA5 (found on the device). Green, unless recording. */
static uint8_t play_red;
void plat_play_red(int red) { play_red = (uint8_t)(red != 0); }
static uint32_t keys_dim;
void plat_keys_dim(uint32_t keys) { keys_dim = keys; }
void plat_leds(uint32_t buttons, uint32_t keys)
{
    uint8_t nl[FM1_NCOL] = {0}, dl[FM1_NCOL] = {0};
    uint32_t i, c;
    for (i = 0; i < NB + NKEYS; i++) {
        uint32_t id = i < NB ? panel.btn[i] : 14u + (i - NB);
        int on = i < NB ? (buttons >> i) & 1u : (keys >> (i - NB)) & 1u;
        uint8_t q = led_pos[id];
        if (i == B_PLAY && !play_red)            /* PLAY's green LED instead (keyless position col 8, row PA5) */
            q = (uint8_t)((8u << 3) | 1u);
        if (q == 0xFF)
            continue;
        if (on)
            nl[q >> 3] |= (uint8_t)(1u << (q & 7u));
        else if (i < NB ? glow_on : (keys_dim >> (i - NB)) & 1u)
            dl[q >> 3] |= (uint8_t)(1u << (q & 7u));
    }
    for (c = 0; c < FM1_NCOL; c++) {
        fm1_led[c] = nl[c];
        fm1_led_dim[c] = dl[c];
    }
    fm1_led_dim_div = glow_on || keys_dim ? GLOW_DIV : 0u;
}

/* MIDI: Felucca's rings carry 4-byte USB-MIDI event packets, byte 0 = cable / CIN */
int plat_midi_in(uint32_t *pkt)
{
    if (mi_r == mi_w)
        return bt_midi_in(pkt);
    *pkt = midi_in_q[mi_r % MQ];
    mi_r++;
    return 1;
}
void plat_midi_out(uint32_t pkt)
{
    midi_out_event(pkt);
    bt_midi_out(pkt);
}
void plat_midi_out_main(uint32_t pkt)
{
    uint32_t f = irq_save();
    midi_out_event(pkt);
    bt_midi_out(pkt);
    irq_restore(f);
}
int plat_midi_out_room(void)                        /* (unplugged: dropped) */
{
    int u = usb.config ? (int)(MQ - (mo_w - mo_r)) : (int)MQ, b = bt_midi_out_room();
    return u < b ? u : b;
}
void plat_bt_set(int on) { bt_set(on); }
void plat_bt_short(int on) { ble_ll_short = (uint8_t)on; }
int plat_bt_state(void) { return bt_state(); }
void plat_bt_name(char *b, uint32_t max) { (void)bt_name(b, max); }
_Static_assert((int)PLAT_BT_LINKED == (int)BT_LINKED && (int)PLAT_BT_FAILED == (int)BT_FAILED, "plat.h PLAT_BT_*");

int plat_store_load(uint32_t obj, void *dst, uint32_t max) { return flash_ok ? st_load(obj, dst, max) : -1; }
int plat_store_save(uint32_t obj, const void *src, uint32_t len) { return flash_ok ? st_save(obj, src, len) : -9; }
int plat_store_mark(uint32_t obj, uint32_t v)
{
    int rc;
    flash_short = 1;
    rc = flash_ok ? st_mark(obj, v) : -9;
    flash_short = 0;
    return rc;
}
int plat_store_marked(uint32_t obj, uint32_t *v) { return flash_ok ? st_marked(obj, v) : -1; }
int plat_store_marks_left(uint32_t obj) { return flash_ok ? st_marks_left(obj) : -1; }
int plat_store_load_prev(uint32_t obj, void *dst, uint32_t max) { return flash_ok ? st_load_prev(obj, dst, max) : -1; }

static volatile uint32_t audio_cpu_pct, audio_xruns, audio_peak_pct;
uint32_t plat_cpu_pct(void) { return audio_cpu_pct; }

int plat_cpu2_set(int on)
{
    int rc = 0;
    if (!on) {
        fm1_cpu1_hold();
        return 0;
    }
    {
        int locked = fm1_guard_top_locked();            /* at boot the top is not locked yet: leave it so */
        if (locked)
            fm1_guard_unlock_top();                     /* its entry word is in the protected top of RAM */
        fm1_guard_pc_open();                            /* it starts in the chip's ROM */
        rc = fm1_cpu1_start();
        fm1_guard_enable(FM1_GUARD_PC);
        if (locked)
            fm1_guard_lock_top();
    }
    return rc;
}
static uint32_t cpu2_from;                       /* no job before then, fm1_ms (main_fm1.c, after the radio's start) */
int plat_cpu2_on(void) { return fm1_c1_on && fm1_ms >= cpu2_from; }
/* a job of its own before the sound's (usb.c uac_places): whoever has the next one for the second core sees it done first */
static void (*cpu2_first)(uint32_t);
int plat_cpu2_ahead(void (*fn)(uint32_t))
{
    if (!plat_cpu2_on() || !fm1_cpu1_run(fn, 0))
        return 0;
    cpu2_first = fn;
    return 1;
}
static __attribute__((noinline)) void cpu2_first_there(void)
{
    if (fm1_cpu1_wait())                                  /* (held from now on: here, then) */
        cpu2_first(0);
    cpu2_first = 0;
}
int plat_cpu2_run(void (*fn)(uint32_t), uint32_t arg)
{
    if (cpu2_first)
        cpu2_first_there();
    return plat_cpu2_on() && fm1_cpu1_run(fn, arg);
}
int plat_cpu2_wait(void) { return fm1_cpu1_wait(); }
void plat_cpu2_mark(void) { fm1_cpu1_mark(); }
int plat_cpu2_wait_mark(void) { return fm1_cpu1_wait_mark(); }
void plat_cpu2_say(volatile uint32_t *at, uint32_t v) { fm1_cpu_say(at, v); }
int plat_cpu2_take(cpu2_line_t w[2], uint32_t c, uint32_t bit) { return fm1_cpu_take(w[0].ready | w[1].ready, &w[c].mine, &w[1u - c].mine, bit); }
int plat_cpu2_see(const volatile uint32_t *a, const volatile uint32_t *b, uint32_t v) { return fm1_cpu_see(a, b, v); }
int plat_eq_start(const void *job) { return fm1_eq_start((const mx_eqjob_t *)job); }
void plat_eq_wait(void) { fm1_eq_wait(); }
void dsp_poll(void) { fm1_eq_poll(); }
int plat_cpu2_gave_up(void) { return fm1_c1_gave_up; }
uint32_t plat_cpu2_bad(void) { return fm1_c1_mb.bad; }
uint8_t plat_vdc14_level, plat_sysvdd_level;    /* main_fm1.c, at start */
static uint32_t plat_power_regs;                 /* P3_ANA_CON0, 5, 7, 8 after the power setup */
int plat_vdc14_mv(void) { return 1250 + 50 * plat_vdc14_level; }
int plat_sysvdd_mv(void) { return 930 + 30 * plat_sysvdd_level; }
int plat_last_crash(uint32_t v[5])                   /* fm1_crash (.noinit): a warm reset keeps it, power-off clears it */
{
    if (fm1_crash.magic != FM1_CRASH_MAGIC)
        return 0;
    v[0] = fm1_crash.vec, v[1] = fm1_crash.pc, v[2] = fm1_crash.emu, v[3] = fm1_crash.dbg, v[4] = fm1_crash.rets;
    return 1;
}
static uint32_t main_stack_used(void);
static uint32_t c1_stack_free(void)                  /* filled with a mark before that core starts (fm1_cpu1.h); the lowest 256 B: its guard */
{
    const uint32_t *p = _c1_ustack + 64, *top = _c1_ustack + FM1_C1_STACK_WORDS;
    while (p < top && *p == FM1_C1_MARK)
        p++;
    return (uint32_t)(p - (_c1_ustack + 64)) * 4u;
}
static uint32_t spx_n;                                /* spectrum.c */
static uint16_t splash_n, splash_max;                /* main_fm1.c */
uint32_t plat_bbox(uint32_t *w, uint32_t max)        /* RK_CRASH: this run's black box, the last hang's, the last crash */
{
    uint32_t n = 0, i;
    const uint32_t *a = (const uint32_t *)(const void *)&bbox_last;
    w[n++] = fm1_boot.p3_rst;
    w[n++] = bbox.erases;
    w[n++] = bbox.timer_max;
    w[n++] = bbox.audio_max;
    bbox.timer_max = bbox.audio_max = 0;
    for (i = 0; i < sizeof bbox_last / 4u && n < max; i++)
        w[n++] = a[i];
    if (n + 12u <= max) {
        w[n++] = fm1_ble_bc.now;                    /* the radio's start-up: how far, now and in the run before */
        w[n++] = fm1_ble_bc.irqs;
        w[n++] = fm1_ble_bc.prev;
        w[n++] = fm1_ble_bc.prev_irqs;
        w[n++] = fm1_ble_bc.prev_op;
        w[n++] = fm1_ble_bc.prev_addr;
        w[n++] = ble_hw_stat.isr_max_ticks;
        w[n++] = plat_irq_stack_used() | main_stack_used() << 16;
        w[n++] = fm1_c1_gave_up | (uint32_t)fm1_c1_on << 8 | (uint32_t)fm1_eq_dead << 9 | (fm1_eq_runs & 63u) << 10 | (fm1_c1_mb.bad & 0xFFFFu) << 16;
        w[n++] = plat_power_regs;
#if FELUCCA_UAC
        w[n++] = (uac.underruns & 0xFFFFu) | uac.overruns << 16;       /* the recording's faults on this side */
        w[n++] = (uac.missed & 0xFFFFu) | (uint32_t)uac.stalls << 16;
#else
        w[n++] = 0;
        w[n++] = 0;
#endif
    }
    a = (const uint32_t *)(const void *)&fm1_crash;
    for (i = 0; fm1_crash.magic == FM1_CRASH_MAGIC && i < sizeof fm1_crash / 4u && n < max; i++)
        w[n++] = a[i];
    if (n + 8u <= max)
        w[n++] = c1_stack_free() | engine_sound_restarts() << 16;   /* (eighth from the end) the second core's stack: bytes never
                                                      * touched above its limit; times the sound had to start anew */
    if (n + 7u <= max)
        w[n++] = spx_n;                             /* the spectrum's pictures so far: how smooth it is */
    if (n + 6u <= max)
        w[n++] = splash_n | (uint32_t)splash_max << 16;   /* the boot splash: its frames, the longest in ms */
    if (n + 5u <= max) {                            /* always the last five: the Bluetooth link's own counts */
        w[n++] = ble_hw_stat.events;
        w[n++] = ble_hw_stat.rx;
        w[n++] = (ble_hw_stat.rx_error & 0xFFFFu) | (uint32_t)ble_hw_stat.rx_repeat << 16;
        w[n++] = bc_w;                              /* clock, Start and Stop */
        w[n++] = ble_ll_interval() | (uint32_t)bhs.fast << 16;   /* fast 1: asked, 2: refused, asked again, 3: answered */
    }
    return n;
}
int plat_cpu2_barred(void) { return fm1_c1_bar.magic == FM1_C1_BAR_MAGIC && fm1_c1_bar.barred == 1u; }
uint32_t plat_xruns(void) { return audio_xruns; }

static int perf_cyc_ok, perf_stalls_on;
void plat_perf_init(void) { perf_cyc_ok = fm1_perf_cycles_run(); }
uint32_t plat_cycles(void) { return perf_cyc_ok ? fm1_perf_cycles() : fm1_ticks(); }
int plat_cycles_cpu(void) { return perf_cyc_ok; }
uint32_t plat_cycles_hz(void) { return 24000000u; }   /* the timer; the CPU's rate is measured */
uint32_t plat_ticks24(void) { return fm1_ticks(); }
/* the interrupts' stack (fm1_guard.h): filled with a mark before any interrupt runs (irq_stack_mark,
 * fm1_cstart), so the deepest point reached is the lowest word no longer marked */
#define IRQ_STACK_MARK 0x49525153u                  /* "IRQS" */
static void irq_stack_mark(void)
{
    uint32_t *p = (uint32_t *)(void *)_sstack_lo, *top = (uint32_t *)(void *)_sstack_top - 16;
    uint32_t here = (uint32_t)(uintptr_t)&p;        /* never mark below a live frame of our own */
    if (here > (uint32_t)(uintptr_t)p && here < (uint32_t)(uintptr_t)top)
        top = (uint32_t *)(uintptr_t)((here - 256u) & ~3u);
    for (; p < top; p++)
        *p = IRQ_STACK_MARK;
}
/* the main loop's stack, the same way: its deepest so far goes out with the black box (rack 63) */
static void main_stack_mark(void)
{
    uint32_t *p = (uint32_t *)(void *)_ustack_lo, *top;
    top = (uint32_t *)(uintptr_t)(((uint32_t)(uintptr_t)&p - 256u) & ~3u);
    if (top > (uint32_t *)(void *)_ustack_top - 16)
        top = (uint32_t *)(void *)_ustack_top - 256;
    for (; p < top; p++)
        *p = IRQ_STACK_MARK;
}
static uint32_t main_stack_used(void)
{
    const uint32_t *p = (const uint32_t *)(const void *)_ustack_lo, *top = (const uint32_t *)(const void *)_ustack_top;
    while (p < top && *p == IRQ_STACK_MARK)
        p++;
    return (uint32_t)((const char *)top - (const char *)p);
}
uint32_t plat_irq_stack_size(void) { return (uint32_t)(_sstack_top - _sstack_lo); }
uint32_t plat_irq_stack_used(void)
{
    const uint32_t *p = (const uint32_t *)(const void *)_sstack_lo, *top = (const uint32_t *)(const void *)_sstack_top;
    while (p < top && *p == IRQ_STACK_MARK)
        p++;
    return (uint32_t)((const char *)top - (const char *)p);
}

uint32_t plat_cpu_peak_pct(void)
{
    uint32_t p = audio_peak_pct;
    audio_peak_pct = 0;
    return p;
}
int plat_stalls(uint32_t s[3])
{
    if (!perf_stalls_on)
        return -1;
    fm1_perf_stalls(s);
    return 0;
}
void plat_stalls_enable(int on)
{
    perf_stalls_on = on;
    fm1_perf_stalls_enable(on);
}
