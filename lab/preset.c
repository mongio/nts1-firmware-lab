#include "preset.h"
#ifdef NTS1_FREESTANDING
void *memcpy(void*,const void*,size_t);
void *memset(void*,int,size_t);
int memcmp(const void*,const void*,size_t);
#else
#include <string.h>
#endif
/* Ordered: selectors first; then values. Global parameters, arp running state,
 * notes and physical knob positions are not serialized. */
const ps_param ps_params[PS_PARAMS]={
 {0,15},{6,15},{12,15},{18,15},{24,15},{30,15},{36,15},{37,15},
 {1,15},{2,15},{3,15},{4,15},
 {5,0},{5,1},{5,2},{5,3},{5,4},{5,5},
 {7,15},{8,15},{9,15},{10,15},{13,15},{14,15},{15,15},{16,15},
 {19,15},{20,15},{25,15},{26,15},{28,15},{31,15},{32,15},{34,15},{38,15},{40,15}
};
_Static_assert(PS_HEADER_BYTES+PS_SLOTS*PS_REC_BYTES<=PS_BANK_BYTES,"bank exceeds reserved space");
static const uint64_t allmask=(UINT64_C(1)<<PS_PARAMS)-1;
static const uint64_t optional=UINT64_C(0x3f)<<12;
static uint16_t u16(const uint8_t *p){return (uint16_t)p[0]|((uint16_t)p[1]<<8);}
static uint32_t u32(const uint8_t *p){return (uint32_t)u16(p)|((uint32_t)u16(p+2)<<16);}
static void p16(uint8_t*p,uint16_t x){p[0]=(uint8_t)x;p[1]=(uint8_t)(x>>8);}
static void p32(uint8_t*p,uint32_t x){p16(p,(uint16_t)x);p16(p+2,(uint16_t)(x>>16));}
uint32_t ps_crc(const uint8_t*p,size_t n){uint32_t c=~UINT32_C(0);while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^((0u-(c&1u))&UINT32_C(0xedb88320));}return ~c;}
int ps_check(const ps_patch*p){
 if(!p || (p->present&~allmask) || ((p->present&~optional)!=(allmask&~optional)))return PS_RANGE;
 for(unsigned i=0;i<PS_PARAMS;i++)if((p->present>>i)&1){if(p->values[i]>16383u)return PS_RANGE;}
 for(unsigned i=0;i<4;i++)if(p->units[i]==0)return PS_RANGE; /* missing identity requires explicit handling */
 return PS_OK;
}
static void encode(uint8_t*r,unsigned slot,const ps_patch*p){
 memset(r,0,PS_REC_BYTES);memcpy(r,"NPS1",4);r[4]=(uint8_t)slot;r[5]=1;
 p32(r+8,(uint32_t)p->present);p32(r+12,(uint32_t)(p->present>>32));
 for(unsigned i=0;i<PS_PARAMS;i++)p16(r+16+2*i,(p->present>>i)&1?p->values[i]:0);
 for(unsigned i=0;i<4;i++)p32(r+88+4*i,p->units[i]);
 p32(r+108,ps_crc(r,108));
}
static int erased(const uint8_t*p,size_t n){while(n--)if(*p++!=255)return 0;return 1;}
static int decode(const uint8_t*r,unsigned slot,ps_patch*p){
 if(erased(r,PS_REC_BYTES))return PS_EMPTY;
 if(memcmp(r,"NPS1",4)||r[4]!=slot||r[5]!=1||r[6]!=0||r[7]!=0||u32(r+104)!=0||u32(r+108)!=ps_crc(r,108)) return PS_CORRUPT;
 uint64_t present=(uint64_t)u32(r+8)|((uint64_t)u32(r+12)<<32);
 if((present&~allmask)||((present&~optional)!=(allmask&~optional)))return PS_CORRUPT;
 if(p)p->present=present;
 for(unsigned i=0;i<PS_PARAMS;i++){uint16_t v=u16(r+16+2*i);if(((present>>i)&1)&&v>16383)return PS_CORRUPT;if(p)p->values[i]=v;}
 for(unsigned i=0;i<4;i++){uint32_t v=u32(r+88+4*i);if(!v)return PS_CORRUPT;if(p)p->units[i]=v;}
 return PS_OK;
}
/* Bank header: magic, sequence, CRC over first 8 bytes, reserved 0xffff,
 * final commit halfword 0xA55A. Never erase selected bank. */
static int head(const ps_flash*f,unsigned bank,uint32_t*seq){
 uint8_t h[PS_HEADER_BYTES];if(f->read(f->ctx,bank*PS_BANK_BYTES,h,sizeof h))return PS_IO;
 if(erased(h,sizeof h)){
  uint8_t page[64];
  for(uint32_t off=PS_HEADER_BYTES;off<PS_BANK_BYTES;){
   size_t n=PS_BANK_BYTES-off;if(n>sizeof page)n=sizeof page;
   if(f->read(f->ctx,bank*PS_BANK_BYTES+off,page,n))return PS_IO;
   if(!erased(page,n))return PS_CORRUPT;
   off+=(uint32_t)n;
  }
  return PS_EMPTY;
 }
 if(memcmp(h,"NPB1",4)||u32(h+8)!=ps_crc(h,8)||u16(h+12)!=0xffff||u16(h+14)!=0xa55a)return PS_CORRUPT;
 *seq=u32(h+4);return PS_OK;
}
static int current(const ps_flash*f,unsigned*bank,uint32_t*seq){
 uint32_t a=0,b=0;int x=head(f,0,&a),y=head(f,1,&b);if(x==PS_IO||y==PS_IO)return PS_IO;
 if(x!=PS_OK&&y!=PS_OK){if(x==PS_EMPTY&&y==PS_EMPTY)return PS_EMPTY;
 /* During first write a torn header cannot constitute a valid bank.
  * Fail closed on ambiguous media rather than destroy possible contents. */
 return PS_CORRUPT;}
 if(y==PS_OK&&(x!=PS_OK||((b-a)!=0u&&(b-a)<UINT32_C(0x80000000)))){*bank=1;*seq=b;}
 else {*bank=0;*seq=a;}
 return PS_OK;
}
int ps_read(const ps_flash*f,unsigned slot,ps_patch*p){
 if(!f||!f->read||!p||slot>=PS_SLOTS)return PS_RANGE;
 unsigned bank;uint32_t seq;int rc=current(f,&bank,&seq);if(rc!=PS_OK)return rc;
 uint8_t r[PS_REC_BYTES];if(f->read(f->ctx,bank*PS_BANK_BYTES+PS_HEADER_BYTES+slot*PS_REC_BYTES,r,sizeof r))return PS_IO;
 return decode(r,slot,p);
}
static int write_checked(const ps_flash*f,uint32_t addr,const uint8_t*p,size_t n){
 if(f->program_range){if(f->program_range(f->ctx,addr,p,n))return PS_IO;}
 else for(size_t i=0;i<n;i+=2){uint16_t w=u16(p+i);if(w!=0xffff&&f->program(f->ctx,addr+(uint32_t)i,w))return PS_IO;}
 uint8_t r[16];for(size_t off=0;off<n;){size_t len=n-off;if(len>sizeof r)len=sizeof r;if(f->read(f->ctx,addr+(uint32_t)off,r,len)||memcmp(p+off,r,len))return PS_IO;off+=len;}
 return PS_OK;
}
int ps_save(const ps_flash*f,unsigned slot,const ps_patch*p){
 if(!f||!f->read||!f->erase||!f->program||slot>=PS_SLOTS||ps_check(p)!=PS_OK)return PS_RANGE;
 unsigned bank=0;uint32_t seq=0;int rc=current(f,&bank,&seq);if(rc!=PS_OK&&rc!=PS_EMPTY)return rc;
 unsigned dst=1u-bank;uint32_t base=dst*PS_BANK_BYTES;
 if(f->erase(f->ctx,base))return PS_IO;
 uint8_t r[PS_REC_BYTES];
 for(unsigned i=0;i<PS_SLOTS;i++){
  if(i==slot)encode(r,i,p);
  else if(rc==PS_EMPTY)continue;
  else {
   if(f->read(f->ctx,bank*PS_BANK_BYTES+PS_HEADER_BYTES+i*PS_REC_BYTES,r,sizeof r))return PS_IO;
   int t=decode(r,i,NULL);if(t==PS_EMPTY)continue;if(t!=PS_OK)return t;
  }
  if(write_checked(f,base+PS_HEADER_BYTES+i*PS_REC_BYTES,r,sizeof r)!=PS_OK)return PS_IO;
 }
 uint8_t h[PS_HEADER_BYTES];memset(h,255,sizeof h);memcpy(h,"NPB1",4);p32(h+4,seq+1);p32(h+8,ps_crc(h,8));
 if(write_checked(f,base,h,14)!=PS_OK)return PS_IO;
 if(f->program(f->ctx,base+14,0xa55a))return PS_IO;
 uint32_t actual;if(head(f,dst,&actual)!=PS_OK||actual!=seq+1)return PS_IO;
 return PS_OK;
}
