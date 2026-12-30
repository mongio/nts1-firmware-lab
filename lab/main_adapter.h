#ifndef NTS1_MAIN_ADAPTER_H
#define NTS1_MAIN_ADAPTER_H
#include "preset.h"
#define PS_PARAM_BASE (-100)
/* The following addresses are from static analysis of M1.20 only.
 * All tests must inject a mock native-port implementation. The actual flash
 * region has not been approved for physical writes. */
typedef struct {
 void *ctx;
 int (*read)(void*,uint32_t,void*,size_t);
 int (*write)(void*,uint32_t,const void*,size_t);
 int (*erase_sector)(void*,uint32_t);
 int (*protection)(void*,int);
 int (*idle)(void*);
 uint16_t (*get_value)(void*,uint16_t);
 void (*set_value)(void*,uint16_t,uint16_t);
 int (*unit_identity)(void*,uint8_t,uint16_t,uint32_t*);
 int (*edit_count)(void*,uint16_t); /* queried against current/target OSC */
} mk1_native;
typedef struct { mk1_native port; uint32_t base; uint8_t unlocked; } mk1_storage;
int mk1_snapshot(mk1_native*,ps_patch*);
int mk1_recall(mk1_native*,const ps_patch*);
int mk1_save(mk1_storage*,unsigned);
int mk1_load(mk1_storage*,unsigned);
int mk1_read(mk1_storage*,unsigned,ps_patch*);
/* r6 backup/restore: raw committed record, store a validated patch or clear (NULL). */
int mk1_read_raw(mk1_storage*,unsigned,uint8_t out[PS_REC_BYTES]);
int mk1_put(mk1_storage*,unsigned,const ps_patch*);
#endif
