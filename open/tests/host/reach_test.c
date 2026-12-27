/* SPDX-License-Identifier: GPL-3.0-only */
/* Every pot of the sound has a knob somewhere: all the pages of all the parts and drums, with every model of the send
 * slots and the inserts, against what the engine has. */
#define main x0x_host_main
#include "../../host/x0x_host.c"
#undef main
static uint8_t on[NTARGETS][NVOICES_MAX][NPARAMS_MAX];
/* those with no knob of their own, on purpose: the 808 kit's level (the mixer's does it), what the one TAPE knob and WIDTH
 * set together, the returns' own DRIVE and the feeds back into themselves or backwards, what the master's FILTER sets */
static int known(int t, int v, int i)
{
    if (t == T_808)
        return v == NDRUM && i == 0;
    if (t == T_FX && v == 0)
        return i >= 13 && i <= 15;
    if (t == T_FX && v == 1)
        return i == 0;
    if (t == T_FX && v >= FX_RET_V && v < FX_RET_V + 4)
        return i == MXS_DRIVE || i >= 11;
    return t == T_MST && v == 0 && (i == MST_MODE || i == MST_CUTOFF);
}
static void look(void)
{
    int i, k;
    build_pages();
    for (i = 0; i < pg.n; i++)
        for (k = 0; k < 4; k++)
            if (pg.r[i][k].kind == R_ENG)
                on[pg.r[i][k].a][pg.r[i][k].b][pg.r[i][k].c] = 1;
}
int main(void)
{
    int m, p, d, s, t, v, i, bad = 0;
    freopen("/dev/null", "w", stderr);
    boot();
    run_ms(50);
    for (m = 0; m < 48; m++) {                            /* each model in every insert and slot */
        for (v = 0; v < engine_nvoices(T_MIX); v++)
            for (i = 0; i < engine_nparams(T_MIX, v); i++)
                if (v >= MIX_INS_V && i % FXI_NPOTS == FXI_MODEL && engine_param(T_MIX, v, i) && m <= engine_param(T_MIX, v, i)->max)
                    proj.sound.v[T_MIX][v][i] = (uint8_t)m;
        for (s = 0; s < 2; s++)
            if (m <= engine_param(T_FX, FX_SLOT_V + s, FXS_MODEL)->max)
                proj.sound.v[T_FX][FX_SLOT_V + s][FXS_MODEL] = (uint8_t)m;
        for (ui.view = 0; ui.view < NVIEWS; ui.view++)
            for (p = 0; p < NPARTS; p++)
                for (d = 0; d < (p < NKIT ? NDRUM : 1); d++) {
                    ui.part = (uint8_t)p;
                    if (p < NKIT)
                        ui.sel[p] = (uint8_t)d;
                    look();
                }
    }
    for (t = 0; t < NTARGETS; t++)
        for (v = 0; v < engine_nvoices(t); v++)
            for (i = 0; i < engine_nparams(t, v) && i < NPARAMS_MAX; i++)
                if (engine_param(t, v, i) && !on[t][v][i] && !known(t, v, i)) {
                    printf("no knob: %d %d %d %s %s\n", t, v, i, engine_voice_name(t, v), engine_param(t, v, i)->name);
                    bad++;
                }
    puts(bad ? "FAIL" : "ok");
    return bad != 0;
}
