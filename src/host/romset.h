#ifndef RG_ROMSET_H
#define RG_ROMSET_H
#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Regions of the Darius Gaiden (dariusg) set, laid out as MAME does. All byte arrays are in
   memory (big-endian bus) order. */
typedef struct {
    uint8_t *maincpu;      size_t maincpu_size;      /* 0x200000, 32-bit interleaved */
    uint8_t *sprites;      size_t sprites_size;      /* 0x400000 */
    uint8_t *sprites_hi;   size_t sprites_hi_size;   /* 0x200000 */
    uint8_t *tilemap;      size_t tilemap_size;      /* 0x400000 */
    uint8_t *tilemap_hi;   size_t tilemap_hi_size;   /* 0x200000 */
    uint8_t *audiocpu;     size_t audiocpu_size;     /* 0x180000 */
    uint8_t *ensoniq;      size_t ensoniq_size;      /* 0x800000 */
} rg_romset_t;

/* Loads dariusg.zip, matching files by CRC32 (not by name). Returns 0 on success; on failure
   returns -1 and writes a message to err. */
int  rg_romset_load(rg_romset_t *rs, const char *zip_path, char *err, size_t err_size);
void rg_romset_free(rg_romset_t *rs);

#ifdef __cplusplus
}
#endif
#endif
