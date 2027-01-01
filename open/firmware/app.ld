/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Felucca memory map.
 * Code + constants execute in place from XIP (app.bin offset 0 = 0x02000120).
 * 0x01C00000..0x01C0ED00 holds .ram_text (code that must run while the flash
 * is busy: the flash driver) and .hot_text (the audio code that runs in every block: HOT, tools/build.py; USB's
 * and the timer's part of it, .hotp, stands with the second core's loop: safe mode needs it, and it isn't packed);
 * the USB audio ring (.uac_ram, ReBorn-1) is in CACHERAM: only the two cores may reach that, no DMA;
 * 0x01C0ED00..0x01C0EE00: crt0's status words.
 * RAM  : .data/.bss (89.5 KiB)
 * POOL : big zero-initialised buffers (FX lines, canvases), section .pool
 * STACKS with 256-byte guard bands; NOINIT survives resets and UBOOT entry.
 * 0x01C7FD50.. is reserved: boot_info, boot-state mailbox, vector table. */
MEMORY
{
    XIP    (rx)  : ORIGIN = 0x02000120, LENGTH = 0x8DFBC
    RAMTEXT (rwx): ORIGIN = 0x01C00000, LENGTH = 0xED00
    RAM    (rwx) : ORIGIN = 0x01C0EE00, LENGTH = 91648
    POOL   (rw)  : ORIGIN = 0x01C25400, LENGTH = 0x54000
    NOINIT (rw)  : ORIGIN = 0x01C7C000, LENGTH = 0x3D50
    PACKED (r)   : ORIGIN = 0x03000000, LENGTH = 0xED00  /* no memory: where the linker puts .hot_text before tools/pack16.py packs it */
    CACHERAM (rw): ORIGIN = 0x01F28000, LENGTH = 24K    /* six of the data cache's eight ways: hal/fm1_cacheram.h */
}
SECTIONS
{
    .text : { KEEP(*(.text.crt0)) *(.text*) *(.rodata.gap*) *(.rodata*) . = ALIGN(4); _etext = .; } > XIP
    .ram_text : { _rt_start = .; KEEP(*(.ram_text*)) . = ALIGN(4); } > RAMTEXT AT > XIP
    _rt_load = LOADADDR(.ram_text);
    .c1_text : { _c1_start = .; KEEP(*(.c1_text*)) *(.hotp.*) . = ALIGN(4); _c1_end = .; } > RAMTEXT AT > XIP
    _c1_load = LOADADDR(.c1_text);
    .hot_text : { _hot_start = .; *(.hotx.*) . = ALIGN(4); _hot_end = .; } > RAMTEXT AT > PACKED
    _rt_end = _hot_end;                 /* the guard's RAM code window covers all three */
    .uac_ram (NOLOAD) : { . = ALIGN(4); *(.uac_ram*) . = ALIGN(4); _uac_ram_end = .; } > CACHERAM
                                        /* ReBorn-1: the USB audio ring; its old room behind the RAM code holds more code */
    .data : { . = ALIGN(4); _data_start = .; *(.data*) *(.sdata*) . = ALIGN(4); _data_end = .; } > RAM AT > XIP
    _data_load = LOADADDR(.data);
    _hot_load = LOADADDR(.data) + SIZEOF(.data);   /* packed, the image's last part (tools/build.py; src/unpack.h) */
    .bss (NOLOAD) : { _bss_start = .; *(.bss*) *(.sbss*) *(COMMON) . = ALIGN(4); _bss_end = .; } > RAM
    .pool (NOLOAD) : { _pool_start = .; *(.pool*) . = ALIGN(4); _pool_end = .; } > POOL
    .noinit (NOLOAD) : { *(.noinit*) } > NOINIT
    _guard0 = 0x01C79400; _ustack_lo = 0x01C79500; _ustack_top = 0x01C7AC00;
    _guard1 = 0x01C7AC00; _sstack_lo = 0x01C7AD00; _sstack_top = 0x01C7C000;
    /DISCARD/ : { *(.comment) *(.note*) }
}
