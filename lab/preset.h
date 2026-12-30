#ifndef NTS1_PRESET_H
#define NTS1_PRESET_H
#include <stdint.h>
#include <stddef.h>
#define PS_SLOTS 32
#define PS_PARAMS 36
#define PS_BANK_BYTES 4096u
#define PS_REC_BYTES 112u
#define PS_HEADER_BYTES 16u
/* Logical backend. Board adapter must verify, reserve and unlock its own pages.
 * No physical flash address is assumed. The two banks MUST be erase-independent.
 * Program operation is a single aligned little-endian halfword (1 -> 0 only).
 * Return 0 on success; power interruption is modeled as failure.
 */
typedef struct { void *ctx; int (*read)(void*,uint32_t,void*,size_t);
 int (*erase)(void*,uint32_t); int (*program)(void*,uint32_t,uint16_t);
 int (*program_range)(void*,uint32_t,const void*,size_t); /* optional, aligned */
} ps_flash;
typedef struct { uint8_t id, sub; } ps_param;
extern const ps_param ps_params[PS_PARAMS];
typedef struct {
 uint16_t values[PS_PARAMS];
 uint32_t units[4]; /* identity fingerprints OSC MOD DEL REV; calculated by board adapter */
 uint64_t present; /* bits 0..35; optional custom edit values can be absent, all other values required */
} ps_patch;
enum {PS_OK=0,PS_EMPTY=1,PS_STALE=2,PS_TORN=3,PS_IO=-1,PS_CORRUPT=-2,PS_RANGE=-3};
int ps_read(const ps_flash*, unsigned, ps_patch*);
int ps_save(const ps_flash*, unsigned, const ps_patch*);
int ps_clear(const ps_flash*, unsigned);
/* Raw 112-byte NPS1 record of the committed bank (backup) and validation for restore. */
int ps_read_raw(const ps_flash*, unsigned, uint8_t out[PS_REC_BYTES]);
int ps_record_check(const uint8_t rec[PS_REC_BYTES], unsigned, ps_patch*);
int ps_check(const ps_patch*);
uint32_t ps_crc(const uint8_t*,size_t);
#endif
