#ifndef NTS1_SYSEX_H
#define NTS1_SYSEX_H
#include <stdint.h>
#include "preset.h"
/* USB SysEx MK1 v1 (Preset LAB r6). Experimental manufacturer ID 7D.
 *   request  F0 7D 4D 4B 31 01 op args… F7
 *   reply    F0 7D 4D 4B 31 41 op status data… F7
 * op 00 INFO            -> data: proto, firmware revision, slots, record bytes, build
 * op 01 READ  slot      -> data: slot [+ record packed 7-bit, 128 bytes, when status OK]
 * op 02 WRITE slot rec  -> data: slot     (rec = 112-byte NPS1 record packed 7-bit)
 * op 03 CLEAR slot      -> data: slot
 * op 10 UNIT  m s       -> data: m s, length (5×7 bit), CRC-32 of the image (5×7 bit)
 * op 11 CHUNK m s lo hi -> data: m s lo hi + 112 image bytes packed (fewer at the end)
 *   (r7: logue unit images read straight from the synth's copy, paced by the panel loop,
 *    because Korg's own 4Ah dump loses bytes on USB)
 * Status: 0 OK, 1 EMPTY, 2 BUSY (+4 ASCII reason), 3 IO, 4 CK (data/lock), 5 bad request.
 * Native Korg SysEx (logue units, global) is untouched: every byte still reaches
 * the stock parser first. */
#define SX_PROTO 1
#define SX_REVISION 7
#define SX_BUILD 5      /* r7.5: shown by the editor, raise it on every firmware change */
#define SX_MAX 144u   /* request bytes after F0, F7 excluded */
#define SX_OUT 144u   /* reply bytes, F0..F7 included */
#define SX_PACKED 128u
#define SX_CHUNK 112u
enum { SX_OK=0,SX_EMPTY=1,SX_BUSY=2,SX_IO=3,SX_CK=4,SX_BAD=5 };
enum { SX_IDLE=0,SX_READY=1,SX_SEND=2 };
typedef struct { uint8_t st,pos,ready,out_len,tries,len; } sx_state;
/* USB receive context. Never touches buf while a request is pending. */
void sx_init(sx_state*);
void sx_feed(sx_state*,uint8_t*buf,uint8_t byte);
typedef struct {
 void *ctx;
 int (*read_raw)(void*,unsigned,uint8_t out[PS_REC_BYTES]);
 int (*write_rec)(void*,unsigned,const uint8_t rec[PS_REC_BYTES]); /* validates + stores */
 int (*clear)(void*,unsigned);
 const char* (*blocked)(void*); /* NULL when flash writes are allowed */
 const uint8_t* (*unit)(void*,unsigned module,unsigned slot,uint32_t*len); /* NULL if empty */
} sx_ops;
/* Panel context. rec: scratch of PS_REC_BYTES (kept off the panel stack).
 * Returns reply length (0 = no reply). */
unsigned sx_reply(const uint8_t*req,unsigned len,uint8_t out[SX_OUT],uint8_t*rec,const sx_ops*);
unsigned sx_pack(const uint8_t*in,unsigned n,uint8_t*out);
int sx_unpack(const uint8_t*in,unsigned n,uint8_t*out,unsigned max);
#endif
