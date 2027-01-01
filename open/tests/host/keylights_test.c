/* SPDX-License-Identifier: GPL-3.0-only */
/* The drums' black keys while the sequencer plays (ui.c hits_look, drum_light): on STEPS and SOUND each lights up once for
 * every hit that is heard, the drum being edited too, as the sound starts and for about HIT_MS; between the hits the one
 * being edited is dim and the others are dark; a muted drum stays dark; stopped, they are as they were. Also with a screen
 * so busy that one picture takes longer than a step, and with hits as hard as the last or far softer. */
#define main x0x_host_main
#include "../../host/x0x_host.c"
#undef main

static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("FAIL %s, %s, load %d: ", VIEW_N[ui.view], kit ? "808" : "909", load_force); printf(__VA_ARGS__); printf("\n"); } } while (0)
static int light(int d) { return lit_keys >> BLACK_K[d] & 1u ? 2 : (int)(dim_keys >> BLACK_K[d] & 1u); }
static void tap(int b) { held_btn |= 1u << b; run_ms(40); held_btn &= ~(1u << b); run_ms(40); }

/* the drums' patterns: four on the floor, offbeats, every step, one a bar, two next to each other, none.. */
static const uint16_t PAT[NDRUM] = {0x1111, 0x1010, 0x8421, 0x0001, 0x8000, 0, 0x0030, 0xFFFF, 0x4444, 0x0101, 0x0F0F};
static void look(int kit, int view, int load, int mute)
{
    const int sel = 7, bars = 4;
    int d, ms, n[NDRUM] = {0}, was[NDRUM] = {0}, on[NDRUM] = {0}, least[NDRUM], most[NDRUM] = {0}, first = -1, total;
    load_force = load;
    ui.view = (uint8_t)view;
    ui.part = (uint8_t)kit;
    ui.sel[kit] = (uint8_t)sel;
    for (d = 0; d < NDRUM; d++)
        cur_pat()->drum[kit].hit[d][0] = PAT[d];
    seq.mute = mute >= 0 ? 1u << (kit * NDRUM + mute) : 0;
    run_ms(200);
    for (d = 0; d < NDRUM; d++)                          /* stopped: the one being edited bright, those with hits dim */
        CHECK(light(d) == (d == mute ? (d == sel ? light(d) : 0) : d == sel ? 2 : PAT[d] != 0), "stopped, key %d is %d", d, light(d));
    for (d = 0; d < NDRUM; d++)
        least[d] = 9999;
    held_btn |= 1u << B_PLAY;
    total = (int)(240000.0f / seq.bpm * (float)bars);
    for (ms = 0; ms < total + 2; ms++) {
        run_ms(1);
        if (ms == 40)
            held_btn &= ~(1u << B_PLAY);
        if (!seq.playing)
            continue;
        if (first < 0)
            first = ms;
        for (d = 0; d < NDRUM; d++) {
            const int l = light(d) == 2;
            if (l && !was[d])
                n[d]++, on[d] = 0;
            on[d] += l;
            if (!l && was[d]) {
                least[d] = on[d] < least[d] ? on[d] : least[d];
                most[d] = on[d] > most[d] ? on[d] : most[d];
            }
            if (!l && ms > first + 40 && d != mute)
                if (light(d) != (d == sel)) {
                    CHECK(0, "%d ms: key %d is %d between its hits", ms, d, light(d)); d = NDRUM; }
            if (d < NDRUM)
                was[d] = l;
        }
    }
    for (d = 0; d < NDRUM; d++) {
        const int want = d == mute ? 0 : __builtin_popcount(PAT[d]) * bars;
        /* (the next bar's first hit may be there already, or the last one not yet) */
        CHECK(n[d] >= want - (want > 0) && n[d] <= want + (want > 0), "key %d lit %d times, not %d", d, n[d], want);
        if (n[d] && want)
            CHECK(least[d] >= 40 && most[d] <= 75, "key %d lit for %d to %d ms", d, least[d], most[d]);
    }
    tap(B_PLAY);
    run_ms(300);
    CHECK(!seq.playing && light(sel) == (mute == sel ? light(sel) : 2), "stopped again, the chosen key is %d", light(sel));
}
int main(void)
{
    int kit, k, i;
    memset(&hits, 0xA5, sizeof hits);                    /* (.noinit: whatever a restart left there; ui_init clears it) */
    boot();
    for (i = 0; i < (int)sizeof hits; i++)
        bad += ((uint8_t *)&hits)[i] != 0;
    run_ms(300);
    for (kit = 0; kit < NKIT; kit++)
        for (k = 0; k < 2; k++) {
            look(kit, k ? V_SOUND : V_STEPS, 0, -1);
            look(kit, k ? V_SOUND : V_STEPS, 97, -1);
            look(kit, k ? V_SOUND : V_STEPS, 0, 0);
            look(kit, k ? V_SOUND : V_STEPS, 0, 7);      /* (the one being edited is muted) */
        }
    /* every pair of a hit and the next one, however far the first has fallen: seen, unless it is silent */
    seq.playing = 0;
    for (k = 1, kit = 0; k < 256; k++)
        for (i = 1; i < 256; i++) {
            int f, miss = 0;
            for (f = 0; f < 12; f++) {
                int j;
                eng_hit[0][0] = (uint8_t)k;
                hits_look(0);
                for (j = 0; j < f; j++)
                    hits_look(1);
                hits.on = 0;
                eng_hit[0][0] = (uint8_t)i;
                hits_look(f & 1);
                miss += !hits.on;
            }
            kit += miss;
        }
    printf("hits after hits: %d of %d not seen\n", kit, 255 * 255 * 12);
    if (kit > 255 * 255 * 12 / 100)
        bad++;
    for (k = 0; k < 256; k++) {                          /* it falls to nothing */
        eng_hit[0][0] = (uint8_t)k;
        for (i = 0; i < 64; i++)
            hits_look(1);
        bad += eng_hit[0][0] != 0;
    }
    printf("keylights: %s\n", bad ? "FAILED" : "ok");
    return bad != 0;
}
