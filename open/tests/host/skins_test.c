/* SPDX-License-Identifier: GPL-3.0-only */
/* Every skin (ui.c SKIN_N) draws every screen, every knob's every value, every line of SETUP, every help card and
 * every colour: each text fits its place and has its letters. Built like the host simulator. */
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
    }
    printf("skins: %d texts do not fit\n", bad);
    return bad != 0;
}
