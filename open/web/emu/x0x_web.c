/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X in the browser: the host simulator (host/x0x_host.c: the whole app, UI, sequencer, engines,
 * against a simulated FM-1) compiled to WebAssembly and run in an AudioWorklet. The worklet asks
 * for audio; producing it advances the device's clock one millisecond at a time, which runs the
 * engine every 256 samples (the I2S half buffer) and the UI every 16 ms, as on the FM-1. The page
 * sends input, and reads the screen, the lights and the saved objects back through these exports.
 *
 *   web/emu/build.sh   ->  build/emu/x0x.wasm (+ the page) */
#include <stdint.h>

static void web_audio(const int32_t *blk, uint32_t n);
static void web_stem(uint32_t ch, const float *l, const float *r, float g, uint32_t n);
static int web_rack_out(const uint8_t *p, uint32_t n);
#include "../../host/x0x_host.c"

#undef __attribute__

/* output ring, stereo float, filled by run_ms, drained by web_render */
#define RING 4096u
static float ring[RING * 2];
static uint32_t ring_w, ring_r;
static void web_audio(const int32_t *blk, uint32_t n)
{
    uint32_t k;
    for (k = 0; k < n; k++) {
        uint32_t i = (ring_w++ % RING) * 2u;
        ring[i] = (float)blk[2 * k] / 8388608.0f;
        ring[i + 1] = (float)blk[2 * k + 1] / 8388608.0f;
    }
}

static float out_l[1024], out_r[1024];
__attribute__((used, visibility("default"))) float *web_out_l(void) { return out_l; }
__attribute__((used, visibility("default"))) float *web_out_r(void) { return out_r; }

/* n frames (<= 1024) into out_l / out_r: the device runs until they exist */
__attribute__((used, visibility("default"))) void web_render(uint32_t n)
{
    uint32_t k;
    if (n > 1024u)
        n = 1024u;
    while (ring_w - ring_r < n)
        run_ms(1);
    for (k = 0; k < n; k++) {
        uint32_t i = (ring_r++ % RING) * 2u;
        out_l[k] = ring[i];
        out_r[k] = ring[i + 1];
    }
}

__attribute__((used, visibility("default"))) void web_boot(void) { boot(); }

/* the boot splash (app/splash.c) at ms since it began, into web_fb: 0 once it is over (then the first screen is drawn) */
__attribute__((used, visibility("default"))) int web_splash(uint32_t ms)
{
    if (ui_splash_frame(ms))
        return 1;
    ui_splash_end();
    ui_frame();
    return 0;
}

/* the screen reader (announce.c): the page hands the device a reader's SysEx (between F0 and F7) and takes
 * what it says back, whole F0..F7 frames, from web_said_buf (web_said_len bytes; web_said_clear when read) */
static uint8_t said_buf[4096], sx_in[64];
static uint32_t said_n;
static void web_said(const uint8_t *p, uint32_t n)
{
    if (said_n + n <= sizeof said_buf) {
        memcpy(said_buf + said_n, p, n);
        said_n += n;
    }
}
__attribute__((used, visibility("default"))) uint8_t *web_said_buf(void) { return said_buf; }
__attribute__((used, visibility("default"))) uint32_t web_said_len(void) { return said_n; }
__attribute__((used, visibility("default"))) void web_said_clear(void) { said_n = 0; }
__attribute__((used, visibility("default"))) uint8_t *web_sysex_in(void) { return sx_in; }
__attribute__((used, visibility("default"))) void web_sysex(uint32_t n) { ann_frame(sx_in, n > sizeof sx_in ? sizeof sx_in : n, now_ms); }
__attribute__((used, visibility("default"))) void web_buttons(uint32_t m) { held_btn = m; }
__attribute__((used, visibility("default"))) void web_keys(uint32_t m) { held_keys = m; }
__attribute__((used, visibility("default"))) void web_enc(int role, int32_t n)
{
    if (role >= 0 && role < NE)
        enc_acc[role] += n;
}
__attribute__((used, visibility("default"))) void web_master(uint32_t v) { master = v > 4096u ? 4096u : v; }
__attribute__((used, visibility("default"))) uint32_t web_lit_buttons(void) { return lit_btn; }
__attribute__((used, visibility("default"))) uint32_t web_lit_keys(void) { return lit_keys; }
__attribute__((used, visibility("default"))) uint32_t web_dim_keys(void) { return dim_keys & ~lit_keys; }
__attribute__((used, visibility("default"))) uint16_t *web_fb(void) { return fb; }
__attribute__((used, visibility("default"))) uint32_t web_blits(void) { return blits; }
__attribute__((used, visibility("default"))) uint32_t web_now(void) { return now_ms; }
__attribute__((used, visibility("default"))) uint32_t web_cpu(void) { return cpu_pct; }

/* saved objects: the page keeps them (localStorage) and gives them back before boot */
__attribute__((used, visibility("default"))) uint8_t *web_store(uint32_t obj) { return obj < OBJ_NOBJ ? store[obj] : 0; }
__attribute__((used, visibility("default"))) int web_store_len(uint32_t obj) { return obj < OBJ_NOBJ ? store_len[obj] : -1; }
__attribute__((used, visibility("default"))) void web_store_set_len(uint32_t obj, int n)
{
    if (obj < OBJ_NOBJ)
        store_len[obj] = n < 0 ? -1 : n > (int)PLAT_STORE_MAX ? (int)PLAT_STORE_MAX : n;
}
__attribute__((used, visibility("default"))) uint32_t web_store_writes(void) { return store_writes; }
__attribute__((used, visibility("default"))) uint32_t web_nobj(void) { return OBJ_NOBJ; }
__attribute__((used, visibility("default"))) uint32_t web_store_max(void) { return PLAT_STORE_MAX; }

/* the rack protocol (web/rack/PROTOCOL.md): a request's cmd and args are put in web_sysex_in; replies and pushes come
 * back as whole F0..F7 frames in web_rack_buf (web_rack_len bytes; web_rack_clear when read) */
static uint8_t rack_buf[8192];
static uint32_t rack_n;
static int web_rack_out(const uint8_t *p, uint32_t n)
{
    if (rack_n + n > sizeof rack_buf)
        return -1;                                    /* a push stays for later, as on the wire */
    memcpy(rack_buf + rack_n, p, n);
    rack_n += n;
    return 0;
}
__attribute__((used, visibility("default"))) uint8_t *web_rack_buf(void) { return rack_buf; }
__attribute__((used, visibility("default"))) uint32_t web_rack_len(void) { return rack_n; }
__attribute__((used, visibility("default"))) void web_rack_clear(void) { rack_n = 0; }
__attribute__((used, visibility("default"))) void web_rack(uint32_t n) { rk_handle(sx_in, n > sizeof sx_in ? sizeof sx_in : n); }

/* what a pattern editor needs beside it: the parts' lengths and the swing of the patterns they play, a new 303 line from
 * the generator with this seed, and a save at once (0: kept) */
__attribute__((used, visibility("default"))) void web_set_len(uint32_t part, uint32_t len)
{
    if (len < 1u || len > NSTEPS || part >= NPARTS)
        return;
    if (part < NKIT)
        pat_of(part)->drum[part].len = (uint8_t)len;
    else
        pat_of(part)->bass[part - NKIT].len = (uint8_t)len;
    mark_dirty();
}
__attribute__((used, visibility("default"))) uint32_t web_swing(void) { return pat_of(PART_909)->swing; }
__attribute__((used, visibility("default"))) void web_set_swing(uint32_t v) { pref_set(PR(R_SWING, 0, 0, 0), v > 100u ? 100 : (int)v); }
__attribute__((used, visibility("default"))) void web_new_line(uint32_t b, uint32_t seed)
{
    if (b >= NBASS)
        return;
    pat_of(NKIT + b)->bass[b].gen.seed = seed;
    tb3po_generate(&pat_of(NKIT + b)->bass[b]);
    mark_dirty();
}
/* a drum or a 303's note, heard at once: what a page plays when a pad or a key is touched (note 0: the note ends) */
__attribute__((used, visibility("default"))) void web_hit(uint32_t kit, uint32_t v)
{
    if (kit < NKIT && v < NDRUM)
        engine_drum((int)kit, (int)v, 0.75f);
}
__attribute__((used, visibility("default"))) void web_note(uint32_t b, uint32_t note)
{
    if (b >= NBASS || note > 127u)
        return;
    if (note)
        engine_bass_on((int)b, (int)note, 0, 0);
    else
        engine_bass_off((int)b);
}
/* the trig conditions of the pattern a part plays (sequencer.h: 1-99 a chance, PROB_COND.., COND_*; 0 none): NDRUM rows of
 * NSTEPS (the 303s: the first row). web_set_cond: 0 kept, -1 when there is no lane left (MOTION FULL) */
static uint8_t cond_out[NDRUM][NSTEPS];
__attribute__((used, visibility("default"))) uint8_t *web_conds(uint32_t part)
{
    int v, s, k;
    memset(cond_out, 0, sizeof cond_out);
    if (part >= NPARTS)
        return cond_out[0];
    for (v = 0; v < (part < NKIT ? NDRUM : 1); v++) {
        k = motion_find(proj.arr.lane, seq.ppat[part], (int)part, T_PROB, (int)part << 4 | v, 0);
        for (s = 0; k >= 0 && s < NSTEPS; s++)
            if (proj.arr.lane[k].val[s] != MOT_NONE)
                cond_out[v][s] = proj.arr.lane[k].val[s];
    }
    return cond_out[0];
}
__attribute__((used, visibility("default"))) int web_set_cond(uint32_t part, uint32_t v, uint32_t step, uint32_t c)
{
    int k, s, any = 0, none = c == 0 || c == 100u || c >= COND_END;
    if (part >= NPARTS || v >= (part < NKIT ? NDRUM : 1u) || step >= NSTEPS)
        return -1;
    k = motion_find(proj.arr.lane, seq.ppat[part], (int)part, T_PROB, (int)(part << 4 | v), 0);
    if (k < 0 && none)
        return 0;
    if (k < 0 && (k = motion_alloc(proj.arr.lane, seq.ppat[part], (int)part, T_PROB, (int)(part << 4 | v), 0)) < 0)
        return -1;
    proj.arr.lane[k].val[step] = (uint8_t)(none ? MOT_NONE : c);
    for (s = 0; s < NSTEPS; s++)
        any |= proj.arr.lane[k].val[s] != MOT_NONE;
    if (!any)
        motion_clear(proj.arr.lane, k);
    mark_dirty();
    return 0;
}
/* the p-locks (and recorded knobs) of the pattern a part plays: web_locks gives how many knobs have some, each 3 + NSTEPS
 * bytes in web_locks_buf: target, voice, index, then a value per step (MOT_NONE: the knob's own). web_set_lock: val above
 * 127 takes the step's lock away; 0 kept, -1 when there is no lane left (MOTION FULL) */
static uint8_t lock_out[NLANE][3 + NSTEPS];
__attribute__((used, visibility("default"))) uint8_t *web_locks_buf(void) { return lock_out[0]; }
__attribute__((used, visibility("default"))) int web_locks(uint32_t part)
{
    int k, n = 0;
    for (k = 0; k < NLANE; k++) {
        const lane_t *l = &proj.arr.lane[k];
        if (!l->used || part >= NPARTS || l->part != part || l->pat != seq.ppat[part] || l->t >= NTARGETS)
            continue;
        lock_out[n][0] = l->t;
        lock_out[n][1] = l->v;
        lock_out[n][2] = l->i;
        memcpy(lock_out[n++] + 3, l->val, NSTEPS);
    }
    return n;
}
__attribute__((used, visibility("default"))) int web_set_lock(uint32_t part, uint32_t t, uint32_t v, uint32_t i, uint32_t step, uint32_t val)
{
    const x0x_param_t *d;
    int k, s, any = 0;
    if (part >= NPARTS || t >= NTARGETS || v >= NVOICES_MAX || i >= NPARAMS_MAX || step >= NSTEPS || !(d = engine_param((int)t, (int)v, (int)i)) ||
        engine_motion_part((int)t, (int)v) != (int)part)
        return -1;
    k = motion_find(proj.arr.lane, seq.ppat[part], (int)part, (int)t, (int)v, (int)i);
    if (k < 0 && val > 127u)
        return 0;
    if (k < 0 && (k = motion_alloc(proj.arr.lane, seq.ppat[part], (int)part, (int)t, (int)v, (int)i)) < 0)
        return -1;
    proj.arr.lane[k].val[step] = (uint8_t)(val > 127u ? MOT_NONE : val > d->max ? d->max : val);
    for (s = 0; s < NSTEPS; s++)
        any |= proj.arr.lane[k].val[s] != MOT_NONE;
    if (!any)
        motion_clear(proj.arr.lane, k);
    mark_dirty();
    return 0;
}
__attribute__((used, visibility("default"))) int web_save(void)
{
    int rc = project_save(0);                 /* (all of it, now) */
    if (!rc)
        ui.dirty = 0;
    return rc;
}

/* the USB channels' lowest and highest sample since the last web_peaks_clear: web_peaks()[ch * 2 .. + 1], ch as USB_CH_*
 * (the mean of a stereo pair) */
static float stem_pk[10][2];
static void web_stem(uint32_t ch, const float *l, const float *r, float g, uint32_t n)
{
    uint32_t i;
    if (ch >= 10u || !l)
        return;
    for (i = 0; i < n; i++) {
        float v = (r ? (l[i] + r[i]) * 0.5f : l[i]) * g;
        if (v < stem_pk[ch][0])
            stem_pk[ch][0] = v;
        if (v > stem_pk[ch][1])
            stem_pk[ch][1] = v;
    }
}
__attribute__((used, visibility("default"))) float *web_peaks(void) { return stem_pk[0]; }
__attribute__((used, visibility("default"))) void web_peaks_clear(void) { memset(stem_pk, 0, sizeof stem_pk); }
