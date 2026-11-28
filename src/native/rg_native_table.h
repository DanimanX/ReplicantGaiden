#ifndef RG_NATIVE_TABLE_H
#define RG_NATIVE_TABLE_H

#include <stdint.h>
#include "f3regs.h"

/* The machine already declares the same EEPROM state and operations.
 * Give the decomp's duplicate EEPROM declarations local names in that TU. */
#if defined(RG_EEPROM93C46_H) && !defined(TAITOF3_COMMON_F3MEM_H)
#define f3_eeprom_t rg_decomp_eeprom_t
#define f3_eeprom_advance rg_decomp_eeprom_advance
#define f3_eeprom_do rg_decomp_eeprom_do
#define F3_EEP_IDLE RG_DECOMP_EEP_IDLE
#define F3_EEP_START RG_DECOMP_EEP_START
#define F3_EEP_COMMAND RG_DECOMP_EEP_COMMAND
#define F3_EEP_READ RG_DECOMP_EEP_READ
#define F3_EEP_DATA RG_DECOMP_EEP_DATA
#define F3_EEP_COMPLETE RG_DECOMP_EEP_COMPLETE
#define F3_EEP_INVALID RG_DECOMP_EEP_INVALID
#define F3_EEP_READ_WORD RG_DECOMP_EEP_READ_WORD
#define F3_EEP_WRITE_WORD RG_DECOMP_EEP_WRITE_WORD
#define F3_EEP_ERASE_WORD RG_DECOMP_EEP_ERASE_WORD
#define F3_EEP_EWDS RG_DECOMP_EEP_EWDS
#define F3_EEP_EWEN RG_DECOMP_EEP_EWEN
#define F3_EEP_WRITE_ALL RG_DECOMP_EEP_WRITE_ALL
#define F3_EEP_ERASE_ALL RG_DECOMP_EEP_ERASE_ALL
#include "f3mem.h"
#undef F3_EEP_ERASE_ALL
#undef F3_EEP_WRITE_ALL
#undef F3_EEP_EWEN
#undef F3_EEP_EWDS
#undef F3_EEP_ERASE_WORD
#undef F3_EEP_WRITE_WORD
#undef F3_EEP_READ_WORD
#undef F3_EEP_INVALID
#undef F3_EEP_COMPLETE
#undef F3_EEP_DATA
#undef F3_EEP_READ
#undef F3_EEP_COMMAND
#undef F3_EEP_START
#undef F3_EEP_IDLE
#undef f3_eeprom_do
#undef f3_eeprom_advance
#undef f3_eeprom_t
#else
#include "f3mem.h"
#endif

#ifdef __cplusplus
extern "C" {
#endif

enum { RG_KIND_FN = 0, RG_KIND_SEG = 1, RG_KIND_EXC = 2 };

typedef struct {
    uint32_t addr;
    uint8_t kind;
    int (*fn)(const f3mem_t *, f3regs_t *);
    const char *name;
    uint32_t check_mask[18];   /* D0-D7, A0-A6, SP, PC, SR */
} rg_native_entry_t;

extern const rg_native_entry_t rg_native_table[];
extern const unsigned rg_native_count;
const void *rg_native_fm(void);

#ifdef __cplusplus
}
#endif

#endif
