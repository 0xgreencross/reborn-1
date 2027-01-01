/* SPDX-License-Identifier: GPL-3.0-only */
/* Every skin (ui.c SKIN_N) draws every screen, every knob's every value, every line of SETUP, every help card and
 * every colour: each text fits its place and has its letters;
 * and SCENES follows its crossfader without leaving anything of the last picture. Built like the host simulator. */
#define main x0x_host_main
#include "../../host/x0x_host.c"
#undef main

static int bad;
static void look(const char *what)
{
    static char seen[400][40];
    static int n;
    char t[40];
    int i;
    fit_over = 0;
    w_look();
    if (!fit_over)
        return;
    snprintf(t, sizeof t, "%s", fit_over);
    for (i = 0; i < n; i++)
        if (!strcmp(seen[i], t))
            return;
    if (n < 400)
        memcpy(seen[n++], t, sizeof t);
    printf("skin %d, %s, %s: does not fit: \"%s\"\n", skin_now(), VIEW_N[ui.view], what, t);
    bad++;
}
int main(void)
{
    int k, v, p, q, i, x, h, d;
    boot();
    perf.mhz10 = 3200;                                   /* PERFORMANCE: the widest numbers */
    perf.load = perf.peak = 100;
    for (i = 0; i < 3; i++) {
        perf.stall[i] = 88;
        perf.res_load[i] = 999;
        perf.res_peak[i] = 100;
        perf.res_cps[i] = 8888;
    }
    for (i = 0; i < ENG_PROF_N; i++)
        perf.stage[i] = 888;
    for (k = 0; k < NSKIN; k++) {
        skin_set(k);
        for (h = 0; h <= HUE_P[k].max; h++) {
            skin_hue(h);
            ui.skins = 1;
            look("the skins");
            ui.skins = 0;
        }
        skin_hue(0);
        for (v = 0; v < NVIEWS; v++)
            for (p = 0; p < NPARTS; p++)
                for (d = 0; d < (p < NKIT ? NDRUM : 1); d++)
                    for (h = 0; h < (v == V_STEPS || v == V_SOUND ? 2 : 1); h++) {
                        if (d && v != V_SOUND && v != V_STEPS)
                            continue;
                        ui.view = (uint8_t)v;
                        ui.part = (uint8_t)p;
                        if (v >= V_ARP && v <= V_LINE && !is_303())
                            continue;
                        if (p < NKIT)
                            ui.sel[p] = (uint8_t)d;
                        ui.hold_step = ui.held_step = (int8_t)(h ? 4 : -1);
                        ui.stepshow = (uint8_t)h;
                        build_pages();
                        for (q = 0; q < pg.n; q++) {
                            *page_of(ui.view) = (uint8_t)q;
                            ui.touched = -1;
                            look("the page");
                            for (x = 0; v == V_PERF && x < 5; x++) {
                                perf.stalls_on = x == 4;
                                perf.test = (int8_t)(x < 3 ? x : -1);
                                perf.phase = x == 2 ? 4 : 0;
                                look("its numbers");
                            }
                            perf.stalls_on = perf.phase = 0;
                            for (i = 0; i < 4; i++) {
                                const pref_t r = pg.r[q][i];
                                const x0x_param_t *a = pref_desc(r);
                                const int was = r.kind == R_NONE ? 0 : pref_get(r);
                                if (r.kind == R_NONE || r.kind == R_ACT || r.kind == R_LIVE || !a)
                                    continue;
                                for (x = 0; x <= a->max && !d; x++) {
                                    pref_set(r, x);
                                    build_pages();           /* (a model has its own knobs) */
                                    *page_of(ui.view) = (uint8_t)q;
                                    if (a->names)
                                        ui.touched = -1, look("the model's page");
                                    if (a->names && q + 1 < pg.n) {       /* (or on the page after) */
                                        *page_of(ui.view) = (uint8_t)(q + 1);
                                        look("the model's next page");
                                        *page_of(ui.view) = (uint8_t)q;
                                    }
                                    show(r, i);
                                    look(pref_name(r));
                                }
                                pref_set(r, was);
                                build_pages();
                            }
                        }
                        *page_of(ui.view) = 0;
                    }
        ui.hold_step = ui.held_step = -1;
        ui.stepshow = 0;
        ui.touched = -1;
        ui.view = V_LIVE;
        ui.part = PART_909;
        build_pages();
        for (i = 0; i < NB; i++) {
            ui.help = (uint8_t)(i + 1);
            look("help");
        }
        ui.help = 0;
        for (i = 0; i < NPAT; i++) {
            seq.ppat[ui.part] = (uint8_t)i;
            look("LIVE");
            for (ui.over = OV_PAT; ui.over <= OV_REC; ui.over++) {
                build_pages();
                look("the patterns, or how it records");
            }
            ui.over = OV_NONE;
            build_pages();
        }
        for (p = 0; p < NPARTS; p++)                     /* REC held, every value; step recording, every step */
            for (v = 0; v <= RC_LEN; v++) {
                const pref_t r = PR(R_REC, v, 0, 0);
                ui.part = (uint8_t)p;
                ui.view = V_STEPS;
                ui.rec = v >= RC_STEP;
                ui.over = v >= RC_STEP ? OV_NONE : OV_REC;
                ui.rpage = v == RC_KNOBS;
                build_pages();
                for (x = 0; x <= pref_desc(r)->max; x++) {
                    pref_set(r, x);
                    ui.touched = -1;
                    look("how it records");
                    show(r, v < 4 ? v : 0);
                    look(pref_name(r));
                }
                pref_set(r, v == RC_MODE || v == RC_QUANT);
            }
        ui.rec = ui.rpage = 0;
        ui.over = OV_NONE;
        ui.view = V_LIVE;
        ui.part = PART_909;
        build_pages();
        seq.ppat[ui.part] = 0;
        ui.view = V_GLO;
        build_pages();
        for (i = 0; i < NSETUP; i++) {
            const x0x_param_t *a = pref_desc(SETUP[i]);
            const int was = pref_get(SETUP[i]);
            ui.list_sel = (uint8_t)i;
            for (x = 0; x <= (SETUP[i].kind == R_ACT || SETUP[i].kind == R_SKIN || SETUP[i].kind == R_BATT || SETUP[i].kind == R_BT ? 0 : a->max); x++) {
                if (SETUP[i].kind != R_ACT && a->max)
                    pref_set(SETUP[i], SETUP[i].kind == R_SKIN ? k : x);
                ui.msg_until = 0;
                look(pref_name(SETUP[i]));
            }
            if (SETUP[i].kind != R_ACT)
                pref_set(SETUP[i], was);
        }
        for (i = 0; K && i <= 300; i++) {                /* the splash */
            p_t = (float)i * 0.01f;
            look("the splash");
        }
        p_t = -1.0f;
        for (v = 0; v < NVIEWS; v++)                     /* every page paints all of the screen: nothing of the last one stays */
            for (p = 0; p < NPARTS; p++) {
                ui.view = (uint8_t)v;
                ui.part = (uint8_t)p;
                if (v >= V_ARP && v <= V_LINE && !is_303())
                    continue;
                build_pages();
                bad += screen_whole(3000 + v);
            }
        seq.playing = 1;                                 /* another part's drum while the runner's other leg is in front */
        ui.view = V_STEPS;
        for (p = 0; p < NKIT; p++)
            ws.dstep[p] = 3;
        for (p = 0; p < NPARTS; p++)
            for (v = 0; v < NPARTS; v++)
                for (i = 0; i < 4; i++) {
                    ui.part = (uint8_t)p;
                    build_pages();
                    p_cnt = (float)(i & 1) * 0.5f;
                    bad += screen_whole(4000 + p * 16 + v);
                    ui.part = (uint8_t)v;
                    build_pages();
                    p_cnt = (float)(i >> 1) * 0.5f;
                    bad += screen_whole(4000 + p * 16 + v);
                }
        seq.playing = 0;
        p_cnt = 0.0f;
        for (p = 0; p < NKIT; p++)
            ws.dstep[p] = 255;
        ui.part = PART_909;
        ui.view = V_SCENES;                              /* the crossfader, a detent at a time: nothing of the last picture stays */
        build_pages();
        for (i = 0; i <= 254; i++) {
            live.scene_x = (uint8_t)(i < 128 ? i : 254 - i);
            bad += screen_whole(1000 + i);
        }
        live.scene_x = 0;
        ui.view = V_SOUND;                               /* a 303's curve while its note fades, in steps smaller than a dot */
        ui.part = PART_303A;
        ui.touched = -1;
        for (v = 40; v <= 80; v += 8)
            for (h = 1; h <= 13; h += 3) {
                const int env = proj.sound.v[T_303][0][BASS303_ENVMOD], cut = proj.sound.v[T_303][0][BASS303_CUTOFF];
                proj.sound.v[T_303][0][BASS303_ENVMOD] = (uint8_t)h;
                proj.sound.v[T_303][0][BASS303_CUTOFF] = (uint8_t)v;
                build_pages();
                engine_set(T_303, 0, BASS303_ENVMOD, h);
                engine_set(T_303, 0, BASS303_CUTOFF, v);
                engine_set(T_303, 0, BASS_MODEL, h > 6);
                engine_key_on(0, 48, 0, 0);
                for (i = 0; i < 40; i++) {
                    static int32_t o[2 * 1024];
                    engine_render(o, 1024);
                    bad += screen_whole(2000 + v);
                }
                engine_key_off(0, 48);
                proj.sound.v[T_303][0][BASS303_ENVMOD] = (uint8_t)env;
                proj.sound.v[T_303][0][BASS303_CUTOFF] = (uint8_t)cut;
            }
        ui.part = PART_909;
        ui.view = V_LIVE;
        build_pages();
    }
    for (v = 0; v < 2; v++) {                            /* the curve is the filter: a note takes it to the faint curve, and */
        int rest[2], top[2];                             /* ENV MOD takes that up and the place it falls back to down */
        for (h = 0; h < 2; h++) {
            static int32_t o[2 * 1024];
            engine_set(T_303, 0, BASS303_ENVMOD, h ? 127 : 0);
            engine_set(T_303, 0, BASS303_CUTOFF, 64);
            engine_set(T_303, 0, BASS303_DECAY, 20);
            engine_set(T_303, 0, BASS_MODEL, v);
            for (i = 0; i < 400; i++)
                engine_render(o, 256);
            w_snap();
            engine_key_on(0, 48, 0, 0);
            engine_render(o, 1024);
            engine_render(o, 512);
            w_snap();
            top[h] = ws.top[0];
            if (ws.cut[0] != ws.top[0])
                printf("model %d: the curve at %d, its top %d\n", v, ws.cut[0], ws.top[0]), bad++;
            for (i = 0; i < 400; i++)
                engine_render(o, 256);
            engine_key_off(0, 48);
            for (i = 0; i < 400; i++)
                engine_render(o, 256);
            w_snap();
            rest[h] = ws.cut[0];
        }
        printf("model %d: ENV MOD 0: %d to %d, 127: %d to %d\n", v, rest[0], top[0], rest[1], top[1]);
        bad += !(rest[1] < rest[0] - 30 && top[1] > top[0] + 100 && rest[0] < top[0]);
    }
    printf("skins: %d texts do not fit, or pictures left stale\n", bad);
    return bad != 0;
}
