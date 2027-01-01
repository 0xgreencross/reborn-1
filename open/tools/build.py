#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""Build X0X (a fork of Felucca): the app, the update loader and an installable .fwsc package.

  tools/build.py [--release X.Y[-suffix]]

Outputs in build/: x0x.bin (app), loader/ota.bin (update loader, Felucca's, unchanged),
x0x.fwsc (package). See BUILDING.md for the toolchain and the SDK.

The JieLi toolchain is Linux x86-64 only. JIELI_TOOLCHAIN points at it; on
macOS (or with JIELI_DOCKER=1) each tool runs in a linux/amd64 container.
"""
import argparse
import hashlib
import json
import os
import platform
import re
import struct
import subprocess
import sys
import zlib
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

SRC = Path(__file__).resolve().parents[1]
FW = SRC / "firmware"
OUT = SRC / "build"
GEN = OUT / "gen"
LDR = OUT / "loader"
sys.path.insert(0, str(SRC / "tools"))
import fm1pkg_make  # noqa: E402
import gen_rb_samples  # noqa: E402
import lz4blk  # noqa: E402
import stack2  # noqa: E402
import pack16  # noqa: E402

APP_XIP = 0x02000120                # app.bin offset 0 in the XIP map; the SPL jumps here
APP_SLOT = fm1pkg_make.APP_SLOT
LOADER_LOAD = 0x01C0A800
LOADER_NAME = b"usb_hid_ota.bin"    # the file name the SPL looks for
DOCKER_IMAGE = os.environ.get("JIELI_DOCKER_IMAGE", "debian:bookworm-slim")
CFLAGS = ["-Os", "-ffunction-sections", "-fno-builtin", "-Wall", "-Wno-unused-function"]
# X0X: the AC79's single-precision FPU (the SDK's own flags); no fused multiply-add, so the host
# build (-ffp-contract=off) computes the same samples
FPU = ["-mcpu=r3", "-mfprev1", "-ffp-contract=off"]
# the DSP, the sequencer and the audio engine: separate units at -O2 (OS_UNITS: separate, but -Os: the
# sequencer works per event, not per sample, and the generator and pattern helpers are not in the audio
# path; flash is nearly full)
O2_UNITS = ["dsp/rbdrum.c", "dsp/drum909.c", "dsp/drum808.c", "dsp/bass303.c", "dsp/rb303.c", "dsp/fxbus.c", "dsp/master.c", "dsp/mixer.c", "dsp/fxmem.c", "dsp/fxslot.c", "dsp/fxins.c",
            "seq/motion.c", "app/engine.c", "app/specfft.c"]
# The biggest functions every audio block runs, kept in RAM (.hot_text, app.ld; copied at start-up). Code runs from the
# flash through a 32 KB instruction cache; a full block touches more than that, so each block fetched much of it again
# (about 1 us per 32 bytes: over a tenth of a heavy pattern's time). With these out of the cache's way the rest fits.
HOT = {"seq/motion.c": ["motion_find_in"],
       "x0x.c": ["fm1_timer5_irq", "uac_rd", "uac_wr", "uac_chan", "uac_put", "uac_run", "uac_zero", "plat_usb_stem"],
       "dsp/rb303.c": ["rb303_render", "filt_entry", "interpolate"],
       "dsp/rbdrum.c": ["rbd_render", "rbs_read", "rbs_run", "rbs_one", "rbs_slow", "rbs_halve", "rbs_copy_odd", "rbs_copy", "rbs_more", "rbs_here", "rbs_next", "src_get", "src_gain", "src_read", "src_raw", "src_head", "rbd_fire", "voice_src", "voice_shape", "mix2", "mix_one", "gain2", "d9_shape_run", "pi32_tanh"],
       "dsp/fxbus.c": ["fx_room", "fx_rm_net_blk", "fx_rm_net_part", "fx_rm_commit_all", "fx_rm_fetch_all", "fx_rm_dif4", "fx_delay", "dl_read", "dl_out", "fxbus_tail", "fxbus_tail_rest", "fxbus_ret_room_on", "fxbus_ret_delay_add", "pi32_fxlog2", "pi32_fxgain", "pi32_fxdet", "fxbus_dist_early", "pi32_zero"],
       "dsp/bass303.c": ["bass303_note_on", "pi32_tanh_bias", "bq_pass", "bass303_render", "bass303_post", "run_control", "run_osc_saw", "run_osc_sqr", "sqr_edge", "run_decim", "run_post", "run_amp", "run_ladder", "calc_envmod", "step_edge", "drive_soft", "pi32_mulr"],
       "dsp/mixer.c": ["strip_run", "strip_after", "mx_strip_process_on", "mx_strip_flat", "mx_bq_run_on", "bus_run", "mx_buscomp_run", "pi32_log2", "pi32_mul2", "pi32_mul1", "pi32_mulk", "pi32_comp21", "pi32_peak2", "mx_blend", "mx_bq_pass", "dck_ease", "pi32_shape", "pi32_bus", "mx_strip_fader"],
       "dsp/master.c": ["comp_filt", "comp_even", "master_run", "limit", "pi32_ms", "pi32_down", "pi32_undb", "pi32_ride", "pi32_svf", "pi32_abs2", "pi32_line"],
       "dsp/fxins.c": ["run", "fxins_process_at", "tube_side", "dck_ease"],
       "dsp/drum909.c": ["drum909_trigger", "render", "drum909_render_some", "drum909_active", "drum909_pick", "drum909_cost"], "dsp/drum808.c": ["drum808_trigger", "drum808_hush", "render", "drum808_render_st", "drum808_active", "drum808_cost"],
       "app/engine.c": ["s_steptime", "s_bon", "bass_part", "stem_play", "mute_gate", "core2_job", "voices_job", "voices_wait", "voices808", "share909", "share909_add", "dry_clear", "rets_run", "ret_play", "rets_slices", "slices_run", "ret_slice", "bass_render", "mono_chain", "tail_part", "tail_run", "parts_send", "mix_side", "mix_targets", "kit9_mix", "kit_sends", "add_glide_on",
                        "scale_glide_on", "drum_mix", "slot_sends", "meter", "kit8_chain", "pi32_sum", "pi32_mid", "pi32_addk", "pi32_zero", "pi32_loudest", "render_sub", "ret_neutral", "strip_inserts", "stem_out", "mix_settle", "pi32_out", "pi32_scope", "pi32_addg", "pi32_mulg", "vel_apply", "part_on", "chan_cost"],
       "dsp/fxslot.c": ["fxslot_idle", "gate_run", "dck_ease", "fdn_tick", "fdn_ticks"]}
RESCHED = os.environ.get("X0X_RESCHED", "1") != "0"
TWINS = os.environ.get("X0X_TWINS", "1") != "0"
OS_UNITS = ["seq/sequencer.c", "seq/tb3po.c", "seq/arp.c", "seq/pattern.c"]
# Units above that hold functions which run now and then (a knob turned, a note, an effect laid out), not for every
# sample: those are made as small as they go. "*": all of the unit; "-name": but not that one.
SMALL = {"seq/sequencer.c": ["*"], "seq/arp.c": ["*"], "seq/tb3po.c": ["*"], "seq/pattern.c": ["*"], "seq/motion.c": ["*", "-motion_index", "-motion_tick"],
         "app/engine.c": ["heads_go", "engine_303_filter", "bass_on", "s_drum", "perf_unmute", "perf_let_go", "note_in_put", "cc_out", "fine_slot", "master_details", "engine_fine_of", "rets_split", "engine_render", "s_step", "s_early", "arp_look", "arp_set_of", "arp_midi_off", "arp_note_on", "arp_note_off", "arp_key_in", "engine_arp", "key_mode", "engine_arp_keys",
                          "engine_key_on", "engine_key_off", "engine_midi_held", "engine_init", "engine_cc_param", "engine_sound_rebirth_drums",
                          "engine_db10", "slots_plan", "rets_plan", "rets_split",
                          "apply_param", "engine_put", "engine_snd", "arp_mode", "engine_apply_sound", "engine_sound_defaults", "engine_sound_centre_drum_pans",
                          "engine_fine", "engine_fine_put", "engine_midi_let_go", "engine_cc_echo", "engine_drum_step", "engine_set", "echo_clear", "engine_param", "engine_voice_name", "engine_nparams", "engine_cc_of", "cond_eval", "engine_load", "sound_init", "sound_restart", "bad_rest", "bad_voices", "bad_ins", "bad_strip", "end_job", "sound_guard", "tail_cost", "eq_worth", "eq_go", "part_go", "part_rest", "bass_part", "kit8_go", "kit9_chain"],
         "dsp/fxslot.c": ["echo_slow", "update", "plate_update", "bbd_update", "echo_update", "spring_update", "fdn_update", "ep3_update", "bq_lowpass", "bq_retune",
                          "plate_layout", "fdn_layout", "fxslot_attach", "fxslot_init", "fxslot_set"],
         "dsp/fxins.c": ["update", "clip_update", "fat_update", "dyn_update", "flt_update", "fx2_update", "mod_update", "fxins_init",
                          "take_over", "tube_net", "a_root", "op_k", "tc_ms", "pot_out", "cx_sqrt", "j12", "muff_tone", "tube_retune", "fxins_set", "pw_make", "fxins_param"],
         "dsp/master.c": ["comp_part", "filt_part", "master_format", "master_set_fine", "comp_coefs", "master_init", "put_num", "attack_ms", "release_ms", "coef_ms", "master_comp1_pots", "filt_coefs"],
         "dsp/fxbus.c": ["fxbus_init", "fx_room_set", "fx_sync", "fx_take_over", "fxbus_set_delay_mem", "fxbus_set_bpm", "fx_retime", "fxbus_set"],
         "dsp/mixer.c": ["bq_matched", "strip_take_over", "bus_update", "mx_bq_mag_db", "mx_bq_highshelf_q", "mx_bq_lowshelf_q", "mx_bq_peak",
                         "ce_init", "cell", "mx_bq_highpass", "mx_bq_highshelf_m", "mx_bq_lowshelf_m", "mx_bq_peak_m", "mx_strip_set", "mx_strip_init", "mx_bq_lowshelf", "mx_bq_highshelf", "mx_buscomp_init",
                         "mx_strip_neq", "mx_strip_begin", "mx_strip_eq", "mx_eq_side", "mx_strip_end", "strip_run", "mx_strip_process", "mx_strip_fader"],
         "dsp/drum909.c": ["drum909_set", "drum909_hush", "drum909_init", "cock", "drum909_cock", "drum909_trigger", "drum909_next", "drum909_kit_pan", "drum909_pan_settle"],
         "dsp/drum808.c": ["drum808_set", "drum808_hush", "drum808_init", "cock", "drum808_cock", "drum808_trigger", "drum808_next", "drum808_kit_pan", "drum808_pan_settle"],
         "dsp/rb303.c": ["fixed_init"],
         "dsp/bass303.c": ["fixed_init", "bass303_init", "bass303_set", "bass303_pre_rescale", "bq_low_shelf", "env_tables", "drv_params"],
         "dsp/rbdrum.c": ["rbd_drive", "rbd_start", "rbd_noise", "rbd_pitch", "rbd_short", "rbd_decay", "rbd_attack", "rbd_sweep", "rbd_ext_info", "smp_find", "rbd_cock_put", "rbd_cock_go", "rbd_heads_step", "rbd_heads_want", "rbd_head_used", "src_start"]}
# Helpers that only such functions use, called instead of copied into each of them (the copies took more than their work is worth:
# they run when a knob moved or a note came, not for every sample). The results are the same to the bit.
LESS = ["dsp/fxslot.c", "dsp/drum909.c", "app/engine.c", "dsp/master.c", "dsp/mixer.c", "dsp/fxins.c"]
APART = {"dsp/fxbus.c": ["fm_expf", "d9_biquad_set"], "dsp/mixer.c": ["fm_sinf", "fm_cosf", "fm_tanf", "fm_sqrtf"], "dsp/fxins.c": ["tube_net", "a_root", "j12", "cx_sqrt", "muff_tone", "op_k"],
         "app/engine.c": ["s_bass_raw", "bass_on", "s_bon", "eq_go", "eq_worth", "kit9_chain", "part_go", "part_rest", "ret_fx", "tail_cost"]}
C1_FRAMES = {"fm1_c1_main", "part_go", "part_rest", "ret_fx", "eq_go", "bass_part", "kit8_go", "strip_after", "mx_strip_begin", "mx_strip_end", "mx_strip_eq", "mx_eq_side", "mx_eq_hiss", "plat_eq_start", "plat_eq_wait", "fm1_eq_step", "fm1_eq_go", "core2_job", "voices_job", "voices808", "share909", "bass_render", "bass303_render", "bass303_post", "drive_block", "drive_soft", "drive_rat",
             "run_control", "rb303_render", "drum808_render_st", "rbd_render", "src_read", "src_gain", "mix2", "gain2", "rbs_read", "rbs_more", "rbs_here", "rbs_next", "src_get", "src_raw", "src_head", "voice_src", "voice_shape", "rbs_copy", "rbs_run", "rbs_one", "rbs_slow",
             "mono_chain", "kit8_chain", "mx_strip_process", "mx_strip_process_on", "strip_run", "strip_inserts", "fxins_process", "dck_ease", "run", "dyn_process", "ott_process", "phaser_process", "eq_process", "fet_process",
             "plat_usb_stem", "uac_stem", "uac_run", "uac_chan", "uac_put", "rets_job", "rets_run", "rets_slices", "slices_run", "ret_slice", "ret_play", "share909", "drum909_render_some", "render", "ret_strip", "fxslot_process", "fxslot_process_on",
             "fxbus_ret_room_on", "fxbus_ret_delay_on", "fxbus_ret_delay_add", "tail_part", "mx_buscomp_run", "bus_run", "master_run", "comp_filt", "dyn_piece", "gain_side", "tube_side", "flt_process", "fx2_process", "fx2_piece", "crush_side", "trash_side", "oneknob_side", "comp_gain", "pump_gain", "mod_process", "mod_piece", "ph_c", "devil_process", "fat_process", "tape_process", "decap_process", "fx_room", "fx_rm_net_part", "fx_rm_net_blk", "fx_rm_dif4", "fx_rm_commit_all", "fx_rm_fetch_all", "fx_delay", "dl_read"}
LINE = re.compile(r"^\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*\t(.*)$")

# SDK files of AC79NN_SDK_V1.2.1_2023-12-13 (the tested version)
SDK_SHA256 = {
    "uboot.boot": "4e3b4c220dc96641cb5a723f41e68ce41d5261ae9434bb33fbd7f2c59976ded4",
    "cfg_tool.bin": "276579954f076886a6a7694f65dc71c034a63a2c204b76749065c0ac7b010d1b",
    "cfg/eq_cfg_hw.bin": "41167491bffed4651750719c973d2758adeb9021a5670d02d6a53c85ed80ea7d",
}

PRODUCT = "FM-1_900"                # package identity; release builds are FM-1_9XXYYZZ (see main)
VERSION = None                      # FELUCCA_VERSION for release builds (default: firmware/src/ui.c)


def toolchain():
    tc = os.environ.get("JIELI_TOOLCHAIN")
    if not tc or not (Path(tc) / "pi32v2" / "bin" / "clang").exists():
        raise SystemExit("JIELI_TOOLCHAIN must point at the JieLi Linux toolchain "
                         "(the directory with pi32v2/ and common/; see tools/get_toolchain.sh)")
    return Path(tc).resolve()


def use_docker():
    native = platform.system() == "Linux" and platform.machine() in ("x86_64", "AMD64")
    return os.environ.get("JIELI_DOCKER", "0" if native else "1") == "1"


_BUILDER = None
_BUILDER_LOCK = __import__("threading").Lock()


def builder():
    """one long-lived toolchain container per source tree (starting a container per tool call cost
    most of the build); it stops by itself after an hour without a build"""
    global _BUILDER
    with _BUILDER_LOCK:            # the loader and the app build in parallel: start it once
        return _builder_start()


def _builder_start():
    global _BUILDER
    if _BUILDER:
        return _BUILDER
    name = "jieli-" + hashlib.sha1(str(SRC).encode()).hexdigest()[:10]
    st = subprocess.run(["docker", "inspect", "-f", "{{.State.Running}}", name], capture_output=True, text=True)
    if st.stdout.strip() != "true":
        subprocess.run(["docker", "rm", "-f", name], capture_output=True)
        r = subprocess.run(["docker", "run", "-d", "--rm", "--name", name, "--platform", "linux/amd64",
                            "-v", f"{SRC}:/work", "-v", f"{toolchain()}:/opt/jieli:ro", "-w", "/work",
                            DOCKER_IMAGE, "sh", "-c", "sleep 3600"], capture_output=True, text=True)
        if r.returncode:
            sys.stderr.write(r.stderr)
            raise SystemExit("build: cannot start the toolchain container")
    else:                           # an hour from now again
        subprocess.run(["docker", "exec", "-d", name, "sh", "-c", "sleep 3600 && kill 1"], capture_output=True)
    _BUILDER = name
    return name


def tc(tool, *args):
    """run a toolchain binary (pi32v2/bin/..., common/bin/...) with cwd SRC; paths relative to SRC"""
    rel = [str(Path(a).resolve().relative_to(SRC)) if isinstance(a, Path) else a for a in args]
    if tool == "cc":                # the toolchain's cc wrapper needs python3; call clang directly
        tool, rel = "pi32v2/bin/clang", ["-target", "pi32v2", *rel]
    if use_docker():
        cmd = ["docker", "exec", "-w", "/work", builder(), f"/opt/jieli/{tool}", *rel]
    else:
        cmd = [str(toolchain() / tool), *rel]
    r = subprocess.run(cmd, cwd=SRC, capture_output=True, text=True)
    if r.returncode:
        sys.stderr.write(r.stdout + r.stderr)
        raise SystemExit(f"build: {tool} failed")
    if r.stderr.strip():
        sys.stderr.write(r.stderr)
    return r.stdout


def tc_all(*cmds):
    # at most 4 at once: a podman machine drops concurrent container connections (ssh EOF)
    with ThreadPoolExecutor(min(len(cmds), int(os.environ.get("X0X_JOBS", "4")))) as ex:
        return list(ex.map(lambda c: tc(*c), cmds))


def generate():
    """generated headers: the font (Felucca's), the drum machines' samples and tables"""
    GEN.mkdir(parents=True, exist_ok=True)
    tools = SRC / "tools"
    cmds = [[tools / "gen_font.py", GEN / "felucca_font.h"],
            [tools / "walnut_font.py", GEN / "walnut_font.h"],
            [tools / "gen_drum_tables.py", GEN / "x0x_drum_tables.h"],
            [tools / "gen_rb_samples.py", GEN / "x0x_rb_samples.h"],
            [tools / "gen_words.py", SRC / "firmware" / "words.tsv", SRC / "web" / "words", GEN / "ann_words.h"]]
    procs = [subprocess.Popen([sys.executable, *map(str, c)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                              text=True) for c in cmds]
    failed = []
    for c, p in zip(cmds, procs):
        sys.stdout.write(p.communicate()[0])
        if p.returncode:
            failed.append(c[0].name)
    if failed:
        raise SystemExit(f"build: {', '.join(failed)} failed")


# ---- update loader

def crc16(d, c=0):
    for b in d:
        c ^= b << 8
        for _ in range(8):
            c = ((c << 1) ^ 0x1021) if c & 0x8000 else c << 1
        c &= 0xFFFF
    return c


def ldr_head(dcrc, a, b, attr, name):
    body = struct.pack("<HIIBBH16s", dcrc, a, b, attr, 0, 0, name)
    return struct.pack("<H", crc16(body)) + body


def ldr_wrap(image):
    """ota.bin = outer JLFS head (32 B) + inner head (32 B, load address) +
    blocks [clen u32][dlen u32][LZ4 block], dlen 4096 except the last"""
    blocks = bytearray()
    for i in range(0, len(image), 4096):
        raw = image[i:i + 4096]
        c = lz4blk.compress(raw)
        if len(c) > 4096 or lz4blk.decompress(c) != raw:
            raise SystemExit(f"loader: block {i // 4096} does not compress below 4096 B")
        blocks += struct.pack("<II", len(c), len(raw)) + c
    inner = ldr_head(crc16(image), len(image), LOADER_LOAD, 0, LOADER_NAME)
    body = inner + bytes(blocks)
    return ldr_head(crc16(body), 0x20, len(body), 0x41, LOADER_NAME) + body


def build_loader():
    LDR.mkdir(parents=True, exist_ok=True)
    src = FW / "loader"
    flags = [*CFLAGS, "-Ifirmware/hal", "-Ifirmware/src"]
    tc_all(("cc", "-c", src / "crt0_ldr.S", "-o", LDR / "crt0_ldr.o"),
           ("cc", *flags, "-c", src / "loader.c", "-o", LDR / "loader.o"))
    elf = LDR / "loader.elf"
    tc("pi32v2/bin/ld", "--gc-sections", "-e", "_start", "-T", src / "loader.ld",
       LDR / "crt0_ldr.o", LDR / "loader.o", "-o", elf)
    _, dis, hdr, syms = tc_all(("common/bin/objcopy", "-O", "binary", "-j", ".text", elf, LDR / "loader.bin"),
                               ("common/bin/objdump", "-d", elf),
                               ("common/bin/objdump", "-h", elf),
                               ("common/bin/objdump", "-t", elf))
    (LDR / "loader.dis").write_text(dis)
    for ln in hdr.splitlines():     # the loader rewrites the flash: nothing may run from XIP
        p = ln.split()
        if len(p) > 4 and p[1].startswith(".") and int(p[3], 16) >= 0x02000000 and int(p[2], 16):
            raise SystemExit(f"loader: section {p[1]} at {p[3]} is outside RAM")
    image = (LDR / "loader.bin").read_bytes()
    if not image or len(image) > 0x14000:
        raise SystemExit("loader: image empty or too big")
    ota = ldr_wrap(image)
    (LDR / "ota.bin").write_bytes(ota)
    bss = [int(ln.split()[0], 16) for ln in syms.splitlines() if ln.rstrip().endswith("_bss_end")]
    print(f"loader: image {len(image)} B at {LOADER_LOAD:#x}" + (f", bss end {bss[0]:#x}" if bss else ""))
    print(f"loader: ota.bin {len(ota)} B")
    return ota


# ---- app

def too_big(flags, objs, elf):
    """the link failed: if for want of flash, say how much is missing (linked for a flash that is larger than it is)"""
    ld = (FW / "app.ld").read_text()
    big = OUT / "measure.ld"
    big.write_text(re.sub(r"(XIP .*LENGTH = )0x[0-9A-Fa-f]+", r"\g<1>0xF0000", ld))
    room = int(re.search(r"XIP .*LENGTH = (0x[0-9A-Fa-f]+)", ld).group(1), 16)

    def size(o, out):
        tc("pi32v2/bin/ld", "--gc-sections", "-e", "_start", "-T", big, *o, "-o", out)
        syms = tc("common/bin/objdump", "-t", out)
        v = {n: int(re.search(r"^([0-9a-f]+) .*\s" + n + r"$", syms, re.M).group(1), 16)
             for n in ("_data_load", "_data_start", "_data_end", "_bss_end", "_pool_start", "_pool_end")
             if re.search(r"^([0-9a-f]+) .*\s" + n + r"$", syms, re.M)}
        # (without .hot_text, which is packed behind it)
        n = v["_data_load"] - 0x02000120 + v.get("_data_end", 0) - v.get("_data_start", 0)
        return f"image {n} B of {room}: {n - room:+d} B; RAM to {v['_bss_end']:#x}; pool {v['_pool_end'] - v['_pool_start']} B"
    print("measured:", size(objs, elf))
    for u in ["x0x.c", *O2_UNITS, *OS_UNITS]:     # what each unit would take, by how it is compiled
        t = []
        for o in ("-O2", "-Os", "-Oz"):
            x = OUT / "trial.o"
            try:
                tc("cc", *[f if f != "-Os" else o for f in flags], "-w", "-c", FW / "src" / u, "-o", x)
            except SystemExit:                # (the compiler gives up on some)
                t.append(0)
                continue
            secs = re.findall(r"^\s*\d+ (\.(?:text|rodata)\S*)\s+([0-9a-f]+)", tc("common/bin/objdump", "-h", x), re.M)
            t.append(sum(int(n, 16) for _, n in secs))
        print(f"measured: {u:18} -O2 {t[0]:7} -Os {t[1]:7} -Oz {t[2]:7}", flush=True)


def small_functions():
    """The interface (ui.c and what it includes), the web pages' links, the backup and the project's storage are made as small as it goes: over half of x0x.c, and it works only when
    the sound leaves time. USB, Bluetooth and the timers, in the same unit, stay at -Os. This compiler has no pragma
    for that; it takes the functions' names. Not what draws pixel by pixel (the splash, the canvas): that size keeps their
    helpers as calls, one or more for every pixel, and the splash was choppy with them (BETA 9), then the spectrum (BETA 16)."""
    todo, seen, names = ["ui.c", "rackproto.c", "project.c", "editor.c", "rackwire.c", "../backup.c", "../announce.c", "../ota.c"], set(), set()
    while todo:
        f = todo.pop()
        if f in seen or not (FW / "src" / "app" / f).exists():
            continue
        seen.add(f)
        t = (FW / "src" / "app" / f).read_text()
        todo += re.findall(r'^#include "(\w+\.c)"', t, re.M)
        if f in ("splash.c", "walnut_px.c", "spectrum.c"):
            continue
        if f == "pixel.c":
            head, mark, t = t.partition("- letters */")
            if not mark:
                raise SystemExit("pixel.c: where does its canvas end? (small_functions)")
        names |= set(FUNCTION.findall(t))
    names |= {"spl_key", "spl_keynum", "plat_bbox", "safe_main", "fm1_main", "fm1_cstart"}      # (once a start: room for the sound)
    return minsize(names)


FUNCTION = re.compile(r"^(?:static |inline |const |struct |unsigned |NOINL |APART_FN |__attribute__\(\(noinline\)\) )*\w+ \**(\w+)\([^;{]*\)\s*(?:/\*.*?\*/\s*)?\{", re.M | re.S)


def minsize(names):
    return [a for n in sorted(names) for a in ("-mllvm", f"-force-attribute={n}:minsize")]


def small_of(unit):
    """SMALL's functions of a unit; one that isn't there any more is an error, so the list stays true"""
    have, want = set(FUNCTION.findall((FW / "src" / unit).read_text())), set(SMALL.get(unit, []))
    no = {n[1:] for n in want if n[0] == "-"}
    if "*" in want and no <= have:
        return minsize(have - no)
    if want - have:
        raise SystemExit(f"build.py: SMALL names what {unit} has not: {sorted(want - have)}")
    return minsize(want)


def less_of(unit):
    """LESS's units: what is not in HOT is made at -Os, but for the loops an effect runs for every sample (by their names)"""
    if unit not in LESS:
        return []
    have = {n for n in FUNCTION.findall((FW / "src" / unit).read_text()) if not re.search(r"_process|_side$|_piece$|_some$|_run$|_part$|_ticks?$|_ap2$|^half_", n)}
    return [a for n in sorted(have - set(HOT.get(unit, [])) - set(SMALL.get(unit, []))) for a in ("-mllvm", f"-force-attribute={n}:optsize")]


def apart_of(unit):
    return [a for n in APART.get(unit, []) for a in ("-mllvm", f"-force-attribute={n}:noinline")]


def flash_order():
    """app.ld with the functions of tools/flash_order.txt first and in that order: what every block of sound runs from the flash
    lies so that its lines share the instruction cache's 128 places evenly, and a block finds more of its code still there.
    (The order was searched for with a model of that cache and a record of what the blocks of 23 songs run. Only the place in
    the flash changes: an entry that no longer fits a function is passed over.)"""
    ld = (FW / "app.ld").read_text()
    names = [x.split(":") for x in (SRC / "tools" / "flash_order.txt").read_text().split() if ":" in x]
    at = "KEEP(*(.text.crt0))"
    if at not in ld:
        raise SystemExit("app.ld: no .text.crt0 to put the flash's order after")
    out = OUT / "app_order.ld"
    out.write_text(ld.replace(at, at + " " + " ".join(f"*{x[0]}.o(.text.{x[1]})" for x in names), 1))
    return out


def order_fits():
    """flash_order.txt's third word is the function's size when the order was searched for: a few bytes more or less move all behind it, and
    the order is worth half of what it was (3720089: one line of C, 25 to 76 lines fetched again). So it is said aloud."""
    at, name = {}, None
    for ln in (OUT / "x0x.map").read_text().splitlines():
        m = re.match(r"^ \.text\.(\S+)\s*(.*)$", ln)
        if m:
            name, ln = m[1], " " + m[2]
        m = re.match(r"^\s+0x0*([0-9a-f]+)\s+0x([0-9a-f]+)\s+\S*?(\w+)\.o$", ln)
        if m and name:
            if int(m[1], 16) >= 0x2000000:
                at[f"{m[3]}:{name}"] = int(m[2], 16)
            name = None
    was = [x.rsplit(":", 1) for x in (SRC / "tools" / "flash_order.txt").read_text().split()]
    off = [f"{n} {s}>{at.get(n, 0)}" for n, s in was if (at.get(n, 0) + 1) // 2 * 2 != int(s)]
    print(f"  {'note' if off else 'ok  '}  the flash's order " + (f"was made for other sizes, search again (fm1/power/engine/flash-order): {', '.join(off)}" if off else "fits its functions' sizes"))


def build_app():
    flags = [*CFLAGS, *FPU, "-Ifirmware/hal", "-Ifirmware/src", "-Ibuild/gen", "-DX0X_RB_EXT=1",
             *os.environ.get("X0X_EXTRA_CFLAGS", "").split()]   # test builds (CI's USB variants)
    if VERSION and os.environ.get("X0X_DEBUG") == "1":
        raise SystemExit("X0X_DEBUG=1 (register peek / poke over USB) is for development builds only")
    for flag in ("X0X_CDC", "X0X_DEBUG"):
        v = os.environ.get(flag)    # unset: the default in firmware/src/x0x.c
        if v in ("0", "1"):
            flags.append(f"-D{flag}={v}")
    flags.append(f'-DFELUCCA_ID="{PRODUCT}"')
    if VERSION:
        flags.append(f'-DX0X_VERSION="{VERSION}"')
    # the DSP and the engine call back and forth between the flash and the RAM code, 4 MB apart: every call full length
    o2 = [f if f != "-Os" else "-O2" for f in flags] + ["-mllvm", "-pi32v2-large-program=true"]
    units = [("cc", "-c", FW / "crt0.S", "-o", OUT / "crt0.o"),
             ("cc", "-c", FW / "hal" / "fm1_vec.S", "-o", OUT / "fm1_vec.o"),
             ("cc", "-c", FW / "hal" / "fm1_isr.S", "-o", OUT / "fm1_isr.o"),
             ("cc", "-c", FW / "hal" / "fm1_cpu1.S", "-o", OUT / "fm1_cpu1.o"),
             ("cc", *flags, *small_functions(), "-c", FW / "src" / "x0x.c", "-o", OUT / "x0x.o")]
    objs = [OUT / "crt0.o", OUT / "fm1_vec.o", OUT / "fm1_isr.o", OUT / "fm1_cpu1.o", OUT / "x0x.o"]
    (OUT / "o2").mkdir(parents=True, exist_ok=True)
    for u in O2_UNITS + OS_UNITS:
        o = OUT / "o2" / (u.replace("/", "_")[:-2] + ".o")
        units.append(("cc", *(o2 if u in O2_UNITS else flags), *small_of(u), *less_of(u), *apart_of(u), "-c", FW / "src" / u, "-o", o))
        objs.append(o)
    # everything through the assembler's text: tools/resched.py puts the sound's instructions in order, then tools/twins.py makes
    # calls to a function several units have made for themselves go to one of them (X0X_TWINS=0: not)
    # (variables called pc, sp or rep get other names: in the text, "r1 = pc" is the register. twins.py stops at such a name)
    asm = [x for x in units if str(x[-3]).endswith(".c")]
    tc_all(*[x if x not in asm else (x[0], "-Dpc=pc_", "-Dsp=sp_", "-Drep=rep_", *[a if a != "-c" else "-S" for a in x[1:-1]], x[-1].with_suffix(".s")) for x in units])
    texts = [x[-1].with_suffix(".s") for x in asm]
    dsp = [t for t in texts if t.name.startswith("dsp_") and RESCHED]
    for t in dsp:
        t.with_suffix(".s0").write_bytes(t.read_bytes())
    if dsp:
        subprocess.run([sys.executable, SRC / "tools" / "resched.py", *dsp], check=True)
        for t in dsp:
            subprocess.run([sys.executable, SRC / "tools" / "resched_check.py", t.with_suffix(".s0"), t], check=True)
    (OUT / "hot.json").write_text(json.dumps({"x0x" if u == "x0x.c" else u.replace("/", "_")[:-2]: f for u, f in HOT.items()} if TWINS else None))
    subprocess.run([sys.executable, SRC / "tools" / "twins.py", OUT / "hot.json", OUT / "one", *texts], check=True)
    tc_all(*[("cc", "-w", *FPU, *(["-mllvm", "-pi32v2-large-program=true"] if "-pi32v2-large-program=true" in x else []), "-c", OUT / "one" / t.name, "-o", x[-1])
             for x, t in zip(asm, texts)])
    for u, fns in HOT.items():
        o = OUT / "x0x.o" if u == "x0x.c" else OUT / "o2" / (u.replace("/", "_")[:-2] + ".o")
        obj = o.read_bytes()    # .text.NAME becomes .hotx.NAME in the object's own name table (its objcopy can't rename)
        for f in fns:           # (one that was inlined has no section of its own)
            # (.hotp: not packed. USB and the timer: safe mode goes without what is packed)
            obj = obj.replace(f".text.{f}\0".encode(), f".{'hotp' if u == 'x0x.c' else 'hotx'}.{f}\0".encode())
        o.write_bytes(obj)
        hot = False
        for ln in tc("common/bin/objdump", "-r", o).splitlines():   # what they refer to (a jump into the flash is too far)
            hot = ".hotx." in ln or ".hotp." in ln if ln.startswith("RELOCATION") else hot
            if hot and ("JUMP" in ln or "CALL" in ln):
                print("  hot  ", u, " ".join(ln.split()[1:]))
    elf = OUT / "x0x.elf"
    # unreferenced functions (each in its own section: -ffunction-sections) are dropped: the DSP keeps
    # mono reference paths for the host tests that the firmware no longer calls
    try:
        tc("pi32v2/bin/ld", "--gc-sections", "-e", "_start", "-T", flash_order(), "-Map", OUT / "x0x.map", *objs, "-o", elf)
    except SystemExit:
        too_big(flags, objs, elf)
        raise
    order_fits()
    for sect in ("text.bin", "data.bin", "ramtext.bin", "c1text.bin", "hottext.bin"):
        (OUT / sect).unlink(missing_ok=True)
    *_, syms, dis, rt = tc_all(("common/bin/objcopy", "-O", "binary", "-j", ".text", elf, OUT / "text.bin"),
                               ("common/bin/objcopy", "-O", "binary", "-j", ".data", elf, OUT / "data.bin"),
                               ("common/bin/objcopy", "-O", "binary", "-j", ".ram_text", elf, OUT / "ramtext.bin"),
                               ("common/bin/objcopy", "-O", "binary", "-j", ".c1_text", elf, OUT / "c1text.bin"),
                               ("common/bin/objcopy", "-O", "binary", "-j", ".hot_text", elf, OUT / "hottext.bin"),
                               ("common/bin/objdump", "-t", elf),
                               ("common/bin/objdump", "-d", elf),
                               ("common/bin/objdump", "-d", "-j", ".ram_text", elf))
    (OUT / "x0x.dis").write_text(dis)

    def symv(name):
        return int(re.search(r"^([0-9a-f]+) .*\s" + name + r"$", syms, re.M).group(1), 16)
    img = bytearray((OUT / "text.bin").read_bytes())
    # .ram_text, .c1_text (the second core's loop) and .data follow .text at their load addresses, in that order; the
    # start-up copies them by words. Last .hot_text, packed (pack16.py)
    for sect, lname in (("ramtext.bin", "_rt_load"), ("c1text.bin", "_c1_load"), ("data.bin", "_data_load"), ("hottext.bin", "_hot_load")):
        load = symv(lname)
        if load % 4:
            raise SystemExit(f"{lname} {load:#x} is not word aligned")
        blob = (OUT / sect).read_bytes() if (OUT / sect).exists() else b""
        if sect == "hottext.bin":
            blob = struct.pack("<I", zlib.crc32(blob)) + pack16.pack(blob)
        if blob:
            if load - APP_XIP < len(img):
                raise SystemExit(f"{lname} overlaps the image")
            img += b"\xff" * (load - APP_XIP - len(img))
            img += blob
    img += b"\xff" * (-len(img) % 4)
    (OUT / "x0x.bin").write_bytes(img)
    return bytes(img), syms, dis, rt


def check(img, syms, dis, rt):
    errors, notes = [], []
    m = re.search(r"^([0-9a-f]+) .*\s_start$", syms, re.M)
    if not m or int(m.group(1), 16) != APP_XIP:
        errors.append(f"_start is not at {APP_XIP:#x}")
    if img[:4] != bytes.fromhex("04818000"):
        errors.append(f"image starts with {img[:4].hex()}, not the entry stub")
    rt_calls = [ln for ln in rt.splitlines() if re.search(r"\bcall\b", ln)]
    if rt_calls:                    # RAM code runs with the flash off: no calls into XIP
        errors.append(f".ram_text contains calls: {rt_calls[:3]}")
    else:
        notes.append(f".ram_text: {len([ln for ln in rt.splitlines() if LINE.match(ln)])} insns, no calls")
    for ln in rt.splitlines():      # ... and what it names in XIP (addresses the driver works out: read them)
        for v in re.findall(r"= (-?\d+) <", ln):
            if 0x02000000 <= (int(v) & 0xFFFFFFFF) < 0x02100000:
                notes.append(f".ram_text names an XIP address: {' '.join(ln.split())}")
    fn = None                       # the frames of what the second core runs: its stack is 2816 B, 256 of them guard
    seen = 0
    for ln in dis.splitlines():
        mm = re.search(r"<(\w+)>:$", ln) or re.match(r"^(\w+):$", ln)
        if mm:
            fn, seen = mm.group(1), 0
        elif fn in C1_FRAMES and LINE.match(ln):
            seen += 1
            if seen <= 8 and re.search(r"\bsp \+= -", ln):
                notes.append(f"core 1 frame, {fn}: {LINE.match(ln).group(3)}")
    if (OUT / "x0x.elf").exists():  # ... and every path through them, counted
        bad, note, _ = stack2.check(tc("common/bin/objdump", "-d", "-mcpu=r3", OUT / "x0x.elf"), FW)
        errors += bad
        notes.append(note)
    for ln in dis.splitlines():     # nothing may call or load an address in the chip ROM
        mm = LINE.match(ln)
        if not mm:
            continue
        for v in re.findall(r"= (-?\d+) <|call -?\d+ <[^:>]*: ([0-9a-f]+) >", mm.group(3)):
            val = (int(v[0]) & 0xFFFFFFFF) if v[0] else int(v[1], 16) & 0xFFFFFFFF
            if 0xFFC00000 <= val < 0xFFD00000:
                errors.append(f"reference to ROM address {val:#010x}")
    if len(img) > APP_SLOT:
        errors.append(f"image {len(img)} B exceeds the app slot")
    # X0X: the FPU is single precision; a soft-double routine in the image means a double crept in
    soft = sorted(set(re.findall(r"\s(__(?:add|sub|mul|div|neg|cmp|eq|ne|lt|le|gt|ge|un|extendsf|truncdf|fixdf|fixunsdf|floatsidf|floatunsidf|floatdidf)\w*df\w*)$", syms, re.M)))
    if soft:
        errors.append(f"soft-double routines linked: {soft[:6]} (a double in the code)")
    else:
        notes.append("no soft-double routines (single-precision FPU only)")

    def sym(name):
        mm = re.search(r"^([0-9a-f]+) .*\s" + name + r"$", syms, re.M)
        return int(mm.group(1), 16) if mm else 0
    bss = sym("_bss_end") - 0x01C0EE00
    pool = sym("_pool_end") - sym("_pool_start")
    notes.append(f".hot_text {sym('_hot_end') - sym('_hot_start')} B in RAM, {sym('_c1_end') - sym('_c1_start')} B before it not packed; {0x01C0ED00 - sym('_hot_end')} B free; {0x01F2E000 - sym('_uac_ram_end')} B free in the cache's RAM")
    notes.append(f"image {len(img)} B; RAM .data+.bss {bss} B of {91648}; pool {pool} B of {0x54000}")
    if bss > 91648:
        errors.append("RAM region overflow")
    if 0x54000 - pool < 256:                      # nothing takes it at run time: a margin for the next change
        errors.append(f"pool headroom {0x54000 - pool} B < 256 B")
    return errors, notes


# Every hardware register access lives in hal/. In src/ and loader/ (comments stripped):
#  - no volatile pointer cast, except of a C object's address (`*(volatile T *)&x`: a read-once
#    of a RAM flag shared with an ISR, e.g. usb.c ota_wire_send);
#  - no literal in a register or reserved window (core SFRs 0x10000-0x13FFF, SFC 0x40000-0x43FFF,
#    GPIO/IOMAP 0x50000-0x51FFF, CPU 0x1EE0000-0x1EEFFFF, RAM top 0x01C7F000- (boot info,
#    mailbox, vectors), XIP 0x02000000-0x020FFFFF);
#  - no inline asm, except the empty compiler barrier RING_PUBLISH() (emits no instruction);
#  - no HAL register macro (a hal/ #define that is, or expands to, a volatile access).
# Linker symbols (_bss_start[], _rt_load[], ...) are plain C objects and pass.
MMIO_LIT = re.compile(r"\b0x0*(1[0-3][0-9a-f]{3}|4[0-3][0-9a-f]{3}|5[01][0-9a-f]{3}|1ee[0-9a-f]{4}|"
                      r"1c7f[0-9a-f]{3}|20[0-9a-f]{5})u?l?\b", re.I)
MMIO_CAST = re.compile(r"\(\s*(?:const\s+)?volatile\b[^()]*\*\s*\)(?!\s*&)")
MMIO_ASM = re.compile(r"\b(?:__asm__|asm)\b(?!\s+volatile\s*\(\s*\"\"\s*:::\s*\"memory\"\s*\))")


def mmio_check():
    def strip(s):
        s = re.sub(r"/\*.*?\*/", lambda m: "\n" * m.group(0).count("\n"), s, flags=re.S)
        return re.sub(r"//[^\n]*", "", s)
    defs = {}
    for h in sorted((FW / "hal").glob("*.h")):
        for m in re.finditer(r"^#define\s+(\w+)(?:\([^)]*\))?\s+(.*)$", strip(h.read_text()), re.M):
            defs[m.group(1)] = m.group(2)
    # (PI32_...: hal/pi32_dsp.h and pi32_room.h, sums in the processor's instructions, no register of the chip)
    regs = {n for n, b in defs.items() if re.search(r"\bvolatile\b", b) and not n.startswith("PI32_")}
    while True:                                   # macros built on register macros (FM1_WR_LIMIT_H -> FM1_X2)
        more = {n for n, b in defs.items() if n not in regs and set(re.findall(r"\w+", b)) & regs}
        if not more:
            break
        regs |= more
    errors = []
    for f in sorted([*(FW / "src").rglob("*.[ch]"), *(FW / "loader").glob("*.c")]):
        for no, ln in enumerate(strip(f.read_text()).splitlines(), 1):
            where = f"{f.relative_to(FW)}:{no}"
            for rx, what in ((MMIO_LIT, "register/window address"), (MMIO_CAST, "volatile pointer cast"),
                             (MMIO_ASM, "inline asm")):
                m = rx.search(ln)
                if m:
                    errors.append(f"{where}: {what} outside hal/ ({m.group(0).strip()}); add a hal/ helper")
            used = set(re.findall(r"\b[A-Z_][A-Z0-9_]*\b", ln)) & regs
            if used:
                errors.append(f"{where}: HAL register macro {sorted(used)[0]} outside hal/; use a hal/ helper")
    return errors


def main():
    global PRODUCT, VERSION
    ap = argparse.ArgumentParser()
    ap.add_argument("--release", metavar="X.Y[.Z]", help="release build: identity FM-1_9XXYYZZ, version string X.Y[.Z]")
    ap.add_argument("--sdk", type=Path, help="JieLi AC79 SDK checkout (default: $AC79_SDK)")
    a = ap.parse_args()
    name = "x0x.fwsc"
    if a.release:
        # identity FM-1_9 + major, minor, patch as two digits each (0.10 -> FM-1_9001000). FM-1 is the
        # model the update tools match on; the number is ours (X0X 0.3..0.9 were FM-1_9XY, one digit
        # each, which ran out at 0.9 and was also Felucca's own numbering). 12 of the 20 characters a
        # package's identity holds; digits only after the underscore, as the tools parse it.
        m = re.fullmatch(r"(\d{1,2})\.(\d{1,2})(?:\.(\d{1,2}))?(-[A-Za-z0-9]+)?", a.release)
        if not m:
            raise SystemExit(f"--release {a.release}: use X.Y[.Z][-suffix], up to two digits each")
        PRODUCT = "FM-1_9%02d%02d%02d" % (int(m[1]), int(m[2]), int(m[3] or 0))
        VERSION = a.release.upper() if "BETA" in a.release.upper() else a.release.upper() + " BETA"
        name = f"x0x-{a.release}.fwsc"
    fm1pkg_make.SDK = a.sdk
    for rel, sha in SDK_SHA256.items():          # fail early without the SDK
        if hashlib.sha256(fm1pkg_make.sdk_file(rel)).hexdigest() != sha:
            print(f"warning: SDK {rel} differs from AC79NN_SDK_V1.2.1; the package will not match the reference")
    OUT.mkdir(parents=True, exist_ok=True)
    with ThreadPoolExecutor(2) as ex:
        gen, ldr = ex.submit(generate), ex.submit(build_loader)
        gen.result()
        ota = ldr.result()
    img, syms, dis, rt = build_app()
    errors, notes = check(img, syms, dis, rt)
    hal_err = mmio_check()
    errors += hal_err
    if not hal_err:
        notes.append("register access: hal/ only (src/, loader/ clean)")
    for n in notes:
        print("  ok   ", n)
    for e in errors:
        print("  FAIL ", e)
    if errors:
        raise SystemExit("build: checks failed")
    pkg = fm1pkg_make.ufw(fm1pkg_make.flash_image(img, fm1pkg_make.KEY), ota, PRODUCT,
                          [(at, (GEN / f"x0x_rb_ext{k}.bin").read_bytes())   # the drum samples outside the image
                           for k, (at, _) in enumerate(gen_rb_samples.RB_EXT)])
    (OUT / name).write_bytes(pkg)
    print(f"app      {OUT / 'x0x.bin'}  {len(img)} B")
    print(f"loader   {LDR / 'ota.bin'}  {len(ota)} B")
    print(f"package  {OUT / name}  {len(pkg)} B, identity {PRODUCT}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
