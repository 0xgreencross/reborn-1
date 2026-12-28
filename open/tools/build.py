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
import os
import platform
import re
import struct
import subprocess
import sys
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
            "seq/motion.c", "app/engine.c"]
# The biggest functions every audio block runs, kept in RAM (.hot_text, app.ld; copied at start-up). Code runs from the
# flash through a 32 KB instruction cache; a full block touches more than that, so each block fetched much of it again
# (about 1 us per 32 bytes: over a tenth of a heavy pattern's time). With these out of the cache's way the rest fits.
HOT = {"x0x.c": ["fm1_timer5_irq", "uac_rd", "uac_wr"],
       "dsp/rb303.c": ["rb303_render", "filt_entry", "interpolate"],
       "dsp/rbdrum.c": ["rbd_render", "rbs_read", "src_read", "src_raw", "voice_run", "mix_moving", "d9_shape_other"],
       "dsp/fxbus.c": ["fx_room", "fx_rm_net_blk", "fx_rm_net_part", "fx_rm_commit_all", "fx_rm_fetch_all", "fx_delay"],
       "dsp/master.c": ["comp_filt"]}
OS_UNITS = ["seq/sequencer.c", "seq/tb3po.c", "seq/arp.c", "seq/pattern.c"]
# Units above that hold functions which run now and then (a knob turned, a note, an effect laid out), not for every
# sample: those are made as small as they go. "*": all of the unit.
SMALL = {"seq/arp.c": ["*"], "seq/tb3po.c": ["*"], "seq/pattern.c": ["*"],
         "app/engine.c": ["arp_look", "arp_set_of", "arp_midi_off", "arp_note_on", "arp_note_off", "arp_key_in", "engine_arp", "key_mode", "engine_arp_keys",
                          "engine_key_on", "engine_key_off", "engine_midi_held", "engine_init", "engine_cc_param", "engine_sound_rebirth_drums",
                          "engine_db10", "slots_plan"],
         "dsp/fxslot.c": ["update", "plate_update", "bbd_update", "echo_update", "spring_update", "fdn_update", "ep3_update", "bq_lowpass", "bq_retune",
                          "plate_layout", "fdn_layout", "fxslot_attach", "fxslot_init", "fxslot_set"],
         "dsp/fxins.c": ["update", "clip_update", "fat_update", "dyn_update", "flt_update", "fx2_update", "mod_update", "fxins_init"],
         "dsp/master.c": ["master_format"], "dsp/fxbus.c": ["fxbus_init", "fx_room_set"], "dsp/rb303.c": ["fixed_init"],
         "dsp/bass303.c": ["fixed_init", "bass303_init"]}
C1_FRAMES = {"fm1_c1_main", "core2_job", "bass_render", "bass303_render", "bass303_post", "drive_block", "drive_soft", "drive_rat",
             "run_control", "rb303_render", "drum808_render_st", "rbd_render", "src_read", "rbs_read",
             "mono_chain", "kit8_chain", "mx_strip_process", "strip_run", "strip_inserts", "fxins_process", "run", "dyn_process",
             "plat_usb_stem", "uac_stem", "uac_run", "uac_put", "rets_job", "rets_run", "ret_strip", "fxslot_process",
             "fxbus_ret_room", "fx_room", "fx_rm_net_part", "fx_rm_net_blk"}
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
    """The interface (ui.c and what it includes) is made as small as it goes: over half of x0x.c, and it works only when
    the sound leaves time. USB, Bluetooth and the timers, in the same unit, stay at -Os. This compiler has no pragma
    for that; it takes the functions' names. Not what draws pixel by pixel (the splash, the canvas): that size keeps their
    helpers as calls, one or more for every pixel, and the splash was choppy with them (BETA 9)."""
    todo, seen, names = ["ui.c"], set(), set()
    while todo:
        f = todo.pop()
        if f in seen or not (FW / "src" / "app" / f).exists():
            continue
        seen.add(f)
        t = (FW / "src" / "app" / f).read_text()
        todo += re.findall(r'^#include "(\w+\.c)"', t, re.M)
        if f in ("splash.c", "walnut_px.c"):
            continue
        if f == "pixel.c":
            head, mark, t = t.partition("- letters */")
            if not mark:
                raise SystemExit("pixel.c: where does its canvas end? (small_functions)")
        names |= set(FUNCTION.findall(t))
    return minsize(names)


FUNCTION = re.compile(r"^(?:static |inline |const |struct |unsigned )*\w+ \**(\w+)\([^;{]*\)\s*(?:/\*.*?\*/\s*)?\{", re.M | re.S)


def minsize(names):
    return [a for n in sorted(names) for a in ("-mllvm", f"-force-attribute={n}:minsize")]


def small_of(unit):
    """SMALL's functions of a unit; one that isn't there any more is an error, so the list stays true"""
    have, want = set(FUNCTION.findall((FW / "src" / unit).read_text())), set(SMALL.get(unit, []))
    if want == {"*"}:
        return minsize(have)
    if want - have:
        raise SystemExit(f"build.py: SMALL names what {unit} has not: {sorted(want - have)}")
    return minsize(want)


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
    o2 = [f if f != "-Os" else "-O2" for f in flags]
    units = [("cc", "-c", FW / "crt0.S", "-o", OUT / "crt0.o"),
             ("cc", "-c", FW / "hal" / "fm1_vec.S", "-o", OUT / "fm1_vec.o"),
             ("cc", "-c", FW / "hal" / "fm1_isr.S", "-o", OUT / "fm1_isr.o"),
             ("cc", "-c", FW / "hal" / "fm1_cpu1.S", "-o", OUT / "fm1_cpu1.o"),
             ("cc", *flags, *small_functions(), "-c", FW / "src" / "x0x.c", "-o", OUT / "x0x.o")]
    objs = [OUT / "crt0.o", OUT / "fm1_vec.o", OUT / "fm1_isr.o", OUT / "fm1_cpu1.o", OUT / "x0x.o"]
    (OUT / "o2").mkdir(parents=True, exist_ok=True)
    for u in O2_UNITS + OS_UNITS:
        o = OUT / "o2" / (u.replace("/", "_")[:-2] + ".o")
        units.append(("cc", *(o2 if u in O2_UNITS else flags), *small_of(u), "-c", FW / "src" / u, "-o", o))
        objs.append(o)
    tc_all(*units)
    for u, fns in HOT.items():
        o = OUT / "x0x.o" if u == "x0x.c" else OUT / "o2" / (u.replace("/", "_")[:-2] + ".o")
        obj = o.read_bytes()    # .text.NAME becomes .hotx.NAME in the object's own name table (its objcopy can't rename)
        for f in fns:           # (one that was inlined has no section of its own)
            obj = obj.replace(f".text.{f}\0".encode(), f".hotx.{f}\0".encode())
        o.write_bytes(obj)
        hot = False
        for ln in tc("common/bin/objdump", "-r", o).splitlines():   # what they refer to (a jump into the flash is too far)
            hot = ".hotx." in ln if ln.startswith("RELOCATION") else hot
            if hot and ("JUMP" in ln or "CALL" in ln):
                print("  hot  ", u, " ".join(ln.split()[1:]))
    elf = OUT / "x0x.elf"
    # unreferenced functions (each in its own section: -ffunction-sections) are dropped: the DSP keeps
    # mono reference paths for the host tests that the firmware no longer calls
    try:
        tc("pi32v2/bin/ld", "--gc-sections", "-e", "_start", "-T", FW / "app.ld", *objs, "-o", elf)
    except SystemExit:
        too_big(flags, objs, elf)
        raise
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
    # .ram_text, .c1_text (the second core's loop), .hot_text and .data follow .text at their load addresses, in
    # that order; the start-up copies them by words
    for sect, lname in (("ramtext.bin", "_rt_load"), ("c1text.bin", "_c1_load"), ("hottext.bin", "_hot_load"), ("data.bin", "_data_load")):
        load = symv(lname)
        if load % 4:
            raise SystemExit(f"{lname} {load:#x} is not word aligned")
        blob = (OUT / sect).read_bytes() if (OUT / sect).exists() else b""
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
    bss = sym("_bss_end") - 0x01C0C800
    pool = sym("_pool_end") - sym("_pool_start")
    notes.append(f".hot_text {sym('_hot_end') - sym('_hot_start')} B in RAM; {0x01C0C700 - sym('_uac_ram_end')} B free behind the USB ring")
    notes.append(f"image {len(img)} B; RAM .data+.bss {bss} B of 98304; pool {pool} B of {0x54000}")
    if bss > 96 * 1024:
        errors.append("RAM region overflow")
    if 0x54000 - pool < 1024:                     # nothing takes it at run time: a margin for the next change
        errors.append(f"pool headroom {0x54000 - pool} B < 1024 B")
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
    regs = {n for n, b in defs.items() if re.search(r"\bvolatile\b", b)}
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
