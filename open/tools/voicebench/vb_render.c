/* SPDX-License-Identifier: GPL-3.0-only */
/* ReBorn-1 voice bench: render one hit or note of a voice, exactly as the firmware's DSP does,
 * as raw float32 mono at 44.1 kHz on stdout (bench.py reads it).
 *
 *   vb_render list                              every machine's voices and their knobs (JSON)
 *   vb_render 909 BD TUNE=64 DECAY=100 vel=1 len=1.5
 *   vb_render 808 SD TONE=40 SNAPPY=90
 *   vb_render 303 - CUTOFF=60 RESO=100 ENVMOD=80 DECAY=50 note=36 accent=1 gate=0.12 len=0.6
 *
 * Knobs by their panel name (case-insensitive), values 0..127 (a switch: its position). The kit's
 * knobs (909 / 808) go as KIT.NAME=value. Unknown names are an error, so a typo never measures
 * the default by mistake. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdint.h>
#include "drum909.h"
#include "drum808.h"
#include "bass303.h"
#include <stddef.h>

/* v.NAME=value: a 303 voicing constant (bass303_voicing_t), before the voice initialises */
static const struct { const char *name; size_t off; } VOICING[] = {
#define F(x) {#x, offsetof(bass303_voicing_t, x)}
    F(cut_lo_hz), F(cut_oct), F(reso_k), F(decay_lo_ms), F(decay_oct), F(env_slo_a), F(env_slo_b),
    F(env_shi_a), F(env_shi_b), F(env_off_a), F(env_off_b), F(att1_ms), F(att2_ms), F(amp_decay_ms),
    F(amp_rel_ms), F(amp_rel_acc_ms), F(amp_boost), F(amp_boost_acc), F(fc_min_hz), F(fbhp_hz), F(hp1_hz),
#undef F
};

#define SR 44100
static const char *const V909[DR_NUM] = {"BD", "SD", "LT", "MT", "HT", "RS", "CP", "CH", "OH", "CR", "RD"};
static const char *const V808[D8_NUM] = {"BD", "SD", "LT", "MT", "HT", "RS", "CP", "CB", "CY", "OH", "CH"};

static drum909_t d9;
static drum808_t d8;
static bass303_t b3;

static int find(const char *const *names, int n, const char *s)
{
    for (int i = 0; i < n; i++)
        if (!strcasecmp(names[i], s))
            return i;
    return -1;
}

static void json_params(const char *machine, const char *voice, int np, const x0x_param_t *(*get)(int, int), int v, int first)
{
    printf("%s  {\"machine\": \"%s\", \"voice\": \"%s\", \"params\": [", first ? "" : ",\n", machine, voice);
    for (int i = 0; i < np; i++) {
        const x0x_param_t *p = get(v, i);
        printf("%s{\"name\": \"%s\", \"max\": %d, \"def\": %d}", i ? ", " : "", p->name, p->max, p->def);
    }
    printf("]}");
}
static const x0x_param_t *p303(int v, int i) { (void)v; return bass303_param(i); }

static int list(void)
{
    int first = 1;
    printf("[\n");
    for (int v = 0; v <= DR_KIT; v++, first = 0)
        json_params("909", v == DR_KIT ? "KIT" : V909[v], drum909_nparams(v), drum909_param, v, first);
    for (int v = 0; v <= D8_KIT; v++)
        json_params("808", v == D8_KIT ? "KIT" : V808[v], drum808_nparams(v), drum808_param, v, 0);
    json_params("303", "-", bass303_nparams(), p303, 0, 0);
    printf("\n]\n");
    return 0;
}

int main(int argc, char **argv)
{
    int machine, voice = 0, note = 36, accent = 0, slide = 0;
    float vel = 0.5f, len = 1.0f, gate = 0.15f;
    if (argc >= 2 && !strcmp(argv[1], "list"))
        return list();
    if (argc < 3) {
        fprintf(stderr, "usage: vb_render list | vb_render 909|808|303 VOICE [KNOB=v ...] [vel= len= note= accent= slide= gate=]\n");
        return 2;
    }
    machine = atoi(argv[1]);
    for (int a = 3; a < argc; a++) {                 /* voicing first: the init reads it */
        if (strncmp(argv[a], "v.", 2))
            continue;
        char *eq = strchr(argv[a], '=');
        size_t k, nl = eq ? (size_t)(eq - argv[a] - 2) : 0;
        for (k = 0; eq && k < sizeof VOICING / sizeof VOICING[0]; k++)
            if (strlen(VOICING[k].name) == nl && !strncmp(VOICING[k].name, argv[a] + 2, nl))
                break;
        if (!eq || k == sizeof VOICING / sizeof VOICING[0]) {
            fprintf(stderr, "vb_render: unknown voicing constant %s\n", argv[a]);
            return 2;
        }
        *(float *)((char *)&bass303_voicing + VOICING[k].off) = (float)atof(eq + 1);
    }
    drum909_init(&d9);
    drum808_init(&d8);
    bass303_init(&b3);
    if (machine == 909)
        voice = find(V909, DR_NUM, argv[2]);
    else if (machine == 808)
        voice = find(V808, D8_NUM, argv[2]);
    else if (machine != 303)
        voice = -1;
    if (voice < 0) {
        fprintf(stderr, "vb_render: unknown machine or voice %s %s\n", argv[1], argv[2]);
        return 2;
    }
    for (int a = 3; a < argc; a++) {
        char key[64], *eq = strchr(argv[a], '=');
        int v, kv = voice, np, i, found = -1;
        const char *name = key;
        if (!eq || eq - argv[a] >= (int)sizeof key) {
            fprintf(stderr, "vb_render: expected NAME=value, got %s\n", argv[a]);
            return 2;
        }
        memcpy(key, argv[a], (size_t)(eq - argv[a]));
        key[eq - argv[a]] = 0;
        if (!strncmp(key, "v.", 2)) continue;
        if (!strcmp(key, "vel")) { vel = (float)atof(eq + 1); continue; }
        if (!strcmp(key, "len")) { len = (float)atof(eq + 1); continue; }
        if (!strcmp(key, "gate")) { gate = (float)atof(eq + 1); continue; }
        if (!strcmp(key, "note")) { note = atoi(eq + 1); continue; }
        if (!strcmp(key, "accent")) { accent = atoi(eq + 1); continue; }
        if (!strcmp(key, "slide")) { slide = atoi(eq + 1); continue; }
        v = atoi(eq + 1);
        if (!strncasecmp(key, "KIT.", 4)) {
            kv = machine == 909 ? DR_KIT : D8_KIT;
            name = key + 4;
        }
        np = machine == 909 ? drum909_nparams(kv) : machine == 808 ? drum808_nparams(kv) : bass303_nparams();
        for (i = 0; i < np && found < 0; i++) {
            const x0x_param_t *p = machine == 909 ? drum909_param(kv, i) : machine == 808 ? drum808_param(kv, i) : bass303_param(i);
            if (!strcasecmp(p->name, name))
                found = i;
        }
        if (found < 0) {
            fprintf(stderr, "vb_render: %s %s has no knob %s (vb_render list)\n", argv[1], argv[2], name);
            return 2;
        }
        if (machine == 909)
            drum909_set(&d9, kv, found, v);
        else if (machine == 808)
            drum808_set(&d8, kv, found, v);
        else
            bass303_set(&b3, found, v);
    }
    {
        long total = (long)(len * SR), done = 0, off_at = (long)(gate * SR);
        static float out[256], rv[256], dl[256];
        if (machine == 909)
            drum909_trigger(&d9, voice, vel);
        else if (machine == 808)
            drum808_trigger(&d8, voice, vel);
        else
            bass303_note_on(&b3, note, accent, slide);
        while (done < total) {
            int n = total - done > 256 ? 256 : (int)(total - done);
            if (machine == 303 && done <= off_at && off_at < done + n) {
                int pre = (int)(off_at - done);      /* the gate ends inside this block */
                if (pre)
                    bass303_render(&b3, out, pre);
                bass303_note_off(&b3);
                bass303_render(&b3, out + pre, n - pre);
            } else if (machine == 303) {
                bass303_render(&b3, out, n);
            } else {
                memset(out, 0, sizeof out);
                memset(rv, 0, sizeof rv);
                memset(dl, 0, sizeof dl);
                if (machine == 909)
                    drum909_render(&d9, out, rv, dl, n);
                else
                    drum808_render(&d8, out, rv, dl, n);
            }
            fwrite(out, sizeof(float), (size_t)n, stdout);
            done += n;
        }
    }
    return 0;
}
