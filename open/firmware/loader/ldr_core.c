/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Felucca update loader, the portable part (step 2 of the M-UPGRADE update
 * protocol).
 *
 * The host serves the package ("logical image") with cmd 0x30 reads (ota.c).
 * The loader:
 *   1. reads the UFW header and finds flash.bin;
 *   2. checks that the package's app area decrypts with THIS chip's key
 *      (taken from isd_config.ini in the device's own flash head), so a
 *      package for another key is refused before anything is erased;
 *   3. writes ONLY the app area [0x4000, 0x93000), sector by sector, skipping
 *      sectors that are already equal, and verifies each one; the flash head
 *      (SPL, isd_config) is never written;
 *   3b. writes the package's extra regions (UFW entries of type 102: the
 *      app's read-only data, ReBorn-1's last drum samples) the same way,
 *      only inside [0xE5000, 0xFC000), where the store has nothing;
 *   4. asks 0xF0000000 ("success"), then invalidates the update record (RAM
 *      and flash) so the SPL boots the new app, and resets.
 * Power loss during 3: the record is still there, the SPL runs the loader
 * again on the next power-on and the host can resume.
 *
 * Hooks from the platform (loader.c, tests/ldr_test.c):
 *   ldr_fread(off, p, n)  ldr_erase(off)  ldr_prog(off, p, n)   flash, 0 = ok
 *   ldr_record_clear()    forget the RAM update record
 *   ldr_progress(done, total)
 * plus the ota.c hooks (frames, time, idle). */
#define LDR_APP_LO 0x4000u
#define LDR_APP_HI 0x93000u
#define LDR_XRES_TYPE 102u                      /* an extra region: its flash address at LDR_XRES_AT of its entry */
#define LDR_XRES_AT 0x14u
#define LDR_X_LO 0xE5000u                       /* where one may go: past the staging area (ota.c OTA_AREA) */
#define LDR_X_HI 0xFC000u
#define LDR_REC_LO 0x93000u                     /* update records live above the app ... */
#define LDR_REC_HI 0xFC000u                     /* ... and below Felucca's globals */

static int ldr_fread(uint32_t off, void *p, uint32_t n);
static int ldr_erase(uint32_t off);
static int ldr_prog(uint32_t off, const void *p, uint32_t n);
static void ldr_record_clear(void);
static void ldr_progress(uint32_t done, uint32_t total);

/* SFC cipher: per 32-byte block, key ^ (block offset >> 2) */
static void ldr_sfc(uint8_t *p, uint32_t n, uint32_t base_off, uint32_t key)
{
    uint32_t i, j;
    for (i = 0; i < n; i += 32u) {
        uint32_t k = key ^ ((base_off + i) >> 2);
        for (j = 0; j < 32u && i + j < n; j++) {
            p[i + j] ^= (uint8_t)k;
            k = ((k << 1) ^ (k & 0x8000u ? 0x1021u : 0u)) & 0xFFFFu;
        }
    }
}

/* chip key from the device's flash head: JLFS top entries (ENC 0xFFFF) -> isd_config.ini blob */
static int ldr_chip_key(uint32_t *key)
{
    uint8_t e[32], blob[34];
    uint32_t off, i, sum, k;
    for (off = 32; off < 0x400u; off += 32u) {
        if (ldr_fread(off, e, 32))
            return -1;
        ota_jl_enc(e, 32);
        if (ota_crc16(e + 2, 30, 0) != ota_rd16(e))
            return -2;
        if (!ota_memeq(e + 16, (const uint8_t *)"isd_config.ini", 15)) {
            if (ota_rd16(e + 14))
                return -3;                               /* last entry, not found */
            continue;
        }
        if (ldr_fread(ota_rd32(e + 4), blob, 34) || ota_crc16(blob, 32, 0) != ota_rd16(blob + 32))
            return -4;
        for (i = 0, sum = 0; i < 16u; i++)
            sum += blob[i];
        sum &= 0xFFu;
        sum = sum >= 0xE0u ? 0xAAu : sum <= 0x10u ? 0x55u : sum;
        for (i = 0, k = 0; i < 16u; i++)
            if ((uint32_t)(blob[16 + i] ^ blob[15 - i]) < sum)
                k |= 1u << i;
        *key = k;
        return 0;
    }
    return -3;
}

static int ldr_is_record(const uint8_t *r)      /* 80 B: a valid update record */
{
    return ota_rd16(r + 6) == 0x5441u && ota_rd16(r) && ota_rd16(r) == ota_crc16(r + 2, 78, 0);
}

static uint8_t ldr_sec[0x1000], ldr_cur[0x1000];

/* the package's 4 KiB at off into the flash sector s, unless it is there already; verified */
static int ldr_sector(uint32_t off, uint32_t s)
{
    uint32_t k, tries;
    for (k = 0; k < 0x1000u; k += 512u)
        if (ota_read(off + k, ldr_sec + k, 512))
            return -7;
    if (ldr_fread(s, ldr_cur, 0x1000u))
        return -8;
    for (tries = 0; !ota_memeq(ldr_sec, ldr_cur, 0x1000u); tries++) {
        if (tries == 2u)
            return -11;                                  /* verify failed twice */
        if (ldr_erase(s))
            return -9;
        for (k = 0; k < 0x1000u; k += 256u)
            if (ldr_prog(s + k, ldr_sec + k, 256))
                return -10;
        if (ldr_fread(s, ldr_cur, 0x1000u))
            return -8;
    }
    return 0;
}

/* entry i of the package's list, if it is an extra region: 1 and its place; 0 another entry; -12 one that may not go
 * where it asks */
static int ldr_region(const uint8_t *hdr, uint32_t i, uint32_t *off, uint32_t *len, uint32_t *at)
{
    const uint8_t *e = hdr + 0x40 + i * 0x50u;
    if (ota_rd16(e) != LDR_XRES_TYPE)
        return 0;
    *off = ota_rd32(e + 8);
    *len = ota_rd32(e + 12);
    *at = ota_rd32(e + LDR_XRES_AT);
    return *off && *len && !((*len | *at) & 0xFFFu) && *at >= LDR_X_LO && *at < LDR_X_HI && *len <= LDR_X_HI - *at
           ? 1 : -12;
}

static int ldr_session(void)
{
    static uint8_t hdr[0x400];
    uint8_t *const sec = ldr_sec;
    uint32_t i, fl_off, fl_size, ota_off, ota_len, key, s, done = 0, total = LDR_APP_HI - LDR_APP_LO, off, len, at;
    int rc;
    /* 1. UFW header + entry list (ota.c) */
    if ((rc = ota_ufw(hdr, &fl_off, &fl_size, &ota_off, &ota_len)) != 0)
        return rc;
    if (!fl_off || fl_size < LDR_APP_HI)
        return -3;
    /* 2. the package's app area must decrypt with this chip's key */
    if ((rc = ldr_chip_key(&key)) != 0)
        return -40 + rc;
    if (ota_read(fl_off + LDR_APP_LO, sec, 32))
        return -5;
    ldr_sfc(sec, 32, 0, key);
    if (ota_crc16(sec + 2, 30, 0) != ota_rd16(sec))
        return -6;                                       /* package for another chip key */
    for (i = 0; i < ota_rd16(hdr + 8); i++) {            /* the extra regions' places, before anything is erased */
        if ((rc = ldr_region(hdr, i, &off, &len, &at)) < 0)
            return rc;
        if (rc)
            total += len;
    }
    /* 3. app area, sector by sector */
    for (s = LDR_APP_LO; s < LDR_APP_HI; s += 0x1000u) {
        if ((rc = ldr_sector(fl_off + s, s)) != 0)
            return rc;
        ldr_progress(done += 0x1000u, total);
    }
    /* 3b. the extra regions */
    for (i = 0; i < ota_rd16(hdr + 8); i++) {
        if (ldr_region(hdr, i, &off, &len, &at) <= 0)
            continue;
        for (s = 0; s < len; s += 0x1000u) {
            if ((rc = ldr_sector(off + s, at + s)) != 0)
                return rc;
            ldr_progress(done += 0x1000u, total);
        }
    }
    /* 4. finish: the host confirms, the record goes, the SPL boots the app */
    for (i = 0; i < 4u; i++)
        if (!ota_read(0xF0000000u, sec, 8))
            break;
    ldr_record_clear();
    for (s = LDR_REC_HI; s > LDR_REC_LO; s -= 0x1000u) {   /* flash records: 4K boundary - 256 */
        uint8_t r[80];
        if (ldr_fread(s - 0x100u, r, 80))
            break;
        if (ldr_is_record(r))
            ldr_erase(s - 0x1000u);
    }
    return 0;
}
