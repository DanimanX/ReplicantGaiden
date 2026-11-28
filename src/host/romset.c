#include "romset.h"
#include "miniz.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum { L_STRAIGHT, L_BYTE16, L_BYTE32, L_WORD32 } load_t;
typedef enum { R_MAIN, R_SPR, R_SPRHI, R_TILE, R_TILEHI, R_AUDIO, R_ENS } region_t;

typedef struct {
    uint32_t crc;
    const char *name;     /* MAME name, for messages only */
    region_t region;
    load_t load;
    size_t offset;        /* ROM_LOAD offset inside the region */
    size_t size;
} rom_t;

/* ROM_START( dariusg ) in MAME's taito_f3.cpp */
static const rom_t ROMS[] = {
    {0xde78f328, "d87-12", R_MAIN,   L_BYTE32, 0x000000, 0x080000},
    {0xf7bed18e, "d87-11", R_MAIN,   L_BYTE32, 0x000001, 0x080000},
    {0x4149f66f, "d87-10", R_MAIN,   L_BYTE32, 0x000002, 0x080000},
    {0x8f7e5901, "d87-16", R_MAIN,   L_BYTE32, 0x000003, 0x080000},
    {0x4be1666e, "d87-03", R_SPR,    L_BYTE16, 0x000000, 0x200000},
    {0x2616002c, "d87-04", R_SPR,    L_BYTE16, 0x000001, 0x200000},
    {0x4e5891a9, "d87-05", R_SPRHI,  L_STRAIGHT, 0x000000, 0x200000},
    {0x3b97a07c, "d87-06", R_TILE,   L_WORD32, 0x000000, 0x200000},
    {0xe601d63e, "d87-17", R_TILE,   L_WORD32, 0x000002, 0x200000},
    {0x76d23602, "d87-08", R_TILEHI, L_STRAIGHT, 0x000000, 0x200000},
    {0x15b1fff4, "d87-13", R_AUDIO,  L_BYTE16, 0x100000, 0x040000},
    {0xeecda29a, "d87-14", R_AUDIO,  L_BYTE16, 0x100001, 0x040000},
    {0x3848a110, "d87-01", R_ENS,    L_BYTE16, 0x000000, 0x200000},
    {0x9250abae, "d87-02", R_ENS,    L_BYTE16, 0x400000, 0x200000},
};
#define NROMS (sizeof ROMS / sizeof ROMS[0])

static uint8_t **region_ptr(rg_romset_t *rs, region_t r, size_t **sz) {
    switch (r) {
    case R_MAIN:   *sz = &rs->maincpu_size;    return &rs->maincpu;
    case R_SPR:    *sz = &rs->sprites_size;    return &rs->sprites;
    case R_SPRHI:  *sz = &rs->sprites_hi_size; return &rs->sprites_hi;
    case R_TILE:   *sz = &rs->tilemap_size;    return &rs->tilemap;
    case R_TILEHI: *sz = &rs->tilemap_hi_size; return &rs->tilemap_hi;
    case R_AUDIO:  *sz = &rs->audiocpu_size;   return &rs->audiocpu;
    default:       *sz = &rs->ensoniq_size;    return &rs->ensoniq;
    }
}

static void place(uint8_t *dst, const rom_t *r, const uint8_t *src) {
    switch (r->load) {
    case L_STRAIGHT:
        memcpy(dst + r->offset, src, r->size);
        break;
    case L_BYTE16:
        for (size_t i = 0; i < r->size; i++) dst[r->offset + 2 * i] = src[i];
        break;
    case L_BYTE32:
        for (size_t i = 0; i < r->size; i++) dst[r->offset + 4 * i] = src[i];
        break;
    case L_WORD32:
        for (size_t i = 0; i < r->size / 2; i++) {
            dst[r->offset + 4 * i]     = src[2 * i];
            dst[r->offset + 4 * i + 1] = src[2 * i + 1];
        }
        break;
    }
}

static void set_err(char *err, size_t n, const char *fmt, const char *a, unsigned b) {
    if (err && n) snprintf(err, n, fmt, a, b);
}

int rg_romset_load(rg_romset_t *rs, const char *zip_path, char *err, size_t err_size) {
    static const size_t SIZES[] = {0x200000, 0x400000, 0x200000, 0x400000, 0x200000, 0x180000, 0x800000};
    memset(rs, 0, sizeof *rs);

    mz_zip_archive zip;
    memset(&zip, 0, sizeof zip);
    if (!mz_zip_reader_init_file(&zip, zip_path, 0)) {
        set_err(err, err_size, "cannot open zip '%s' (miniz %u)", zip_path, 0);
        return -1;
    }
    for (size_t i = 0; i < sizeof SIZES / sizeof SIZES[0]; i++) {
        size_t *sz;
        uint8_t **p = region_ptr(rs, (region_t)i, &sz);
        *p = (uint8_t *)calloc(1, SIZES[i]);
        *sz = SIZES[i];
        if (!*p) { mz_zip_reader_end(&zip); rg_romset_free(rs); return -1; }
    }

    int rc = 0;
    mz_uint nfiles = mz_zip_reader_get_num_files(&zip);
    for (size_t k = 0; k < NROMS && !rc; k++) {
        const rom_t *r = &ROMS[k];
        int found = -1;
        for (mz_uint f = 0; f < nfiles; f++) {
            mz_zip_archive_file_stat st;
            if (mz_zip_reader_file_stat(&zip, f, &st) && !st.m_is_directory &&
                st.m_crc32 == r->crc) { found = (int)f; break; }
        }
        if (found < 0) {
            set_err(err, err_size, "missing ROM %s (CRC %08x)", r->name, r->crc);
            rc = -1; break;
        }
        size_t got = 0;
        uint8_t *buf = (uint8_t *)mz_zip_reader_extract_to_heap(&zip, (mz_uint)found, &got, 0);
        if (!buf || got != r->size) {
            set_err(err, err_size, "bad size or extract failure for %s (%u bytes)", r->name, (unsigned)got);
            free(buf); rc = -1; break;
        }
        size_t *sz;
        uint8_t **dst = region_ptr(rs, r->region, &sz);
        place(*dst, r, buf);
        free(buf);
    }
    mz_zip_reader_end(&zip);
    if (rc) rg_romset_free(rs);
    return rc;
}

void rg_romset_free(rg_romset_t *rs) {
    free(rs->maincpu); free(rs->sprites); free(rs->sprites_hi); free(rs->tilemap);
    free(rs->tilemap_hi); free(rs->audiocpu); free(rs->ensoniq);
    memset(rs, 0, sizeof *rs);
}
