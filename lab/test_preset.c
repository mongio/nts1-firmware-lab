#include "preset.h"
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include <stdlib.h>
typedef struct {uint8_t flash[PS_BANK_BYTES*2]; int fail_after,ops,half;} model;
static int rd(void*c,uint32_t a,void*out,size_t n){model*m=c;if(a+n>sizeof m->flash)return -1;memcpy(out,m->flash+a,n);return 0;}
static int fail(model*m){return m->fail_after>=0&&m->ops++>=m->fail_after;}
static int er(void*c,uint32_t a){model*m=c;if(a%PS_BANK_BYTES||a+PS_BANK_BYTES>sizeof m->flash||fail(m))return -1;memset(m->flash+a,255,PS_BANK_BYTES);return 0;}
static int pg(void*c,uint32_t a,uint16_t v){model*m=c;if(a%2||a+2>sizeof m->flash)return -1;if(fail(m)){if(m->half)m->flash[a]&=(uint8_t)v;return -1;}uint8_t b[2]={v,v>>8};for(unsigned i=0;i<2;i++)if((m->flash[a+i]&b[i])!=b[i])return -1;for(unsigned i=0;i<2;i++)m->flash[a+i]&=b[i];return 0;}
static ps_patch patch(unsigned n){ps_patch p={0};p.present=(UINT64_C(1)<<PS_PARAMS)-1;for(unsigned i=0;i<PS_PARAMS;i++)p.values[i]=(uint16_t)(n*100+i);for(unsigned i=0;i<4;i++)p.units[i]=n*10+i+1;return p;}
static void eq(const ps_patch*a,const ps_patch*b){assert(a->present==b->present);assert(!memcmp(a->values,b->values,sizeof a->values));assert(!memcmp(a->units,b->units,sizeof a->units));}
int main(void){
 model m;memset(&m,255,sizeof m);m.fail_after=-1;m.ops=0;m.half=0;ps_flash f={&m,rd,er,pg,NULL};ps_patch out,p;
 assert(ps_crc((const uint8_t*)"123456789",9)==0xcbf43926);
 assert(ps_read(&f,0,&out)==PS_EMPTY);m.flash[200]=0x42;p=patch(1);assert(ps_save(&f,0,&p)==PS_CORRUPT);assert(m.flash[200]==0x42);m.flash[200]=0xff;assert(ps_read(&f,32,&out)==PS_RANGE);
 for(unsigned i=0;i<PS_SLOTS;i++){p=patch(i);assert(ps_save(&f,i,&p)==PS_OK);}
 for(unsigned i=0;i<PS_SLOTS;i++){p=patch(i);assert(ps_read(&f,i,&out)==PS_OK);eq(&p,&out);}
 model initial=m;p=patch(55);ps_patch old=patch(8);unsigned n=0;
 for(int k=0;k<2000;k++){
  m=initial;m.fail_after=k;m.ops=0;int rc=ps_save(&f,8,&p);
  assert(ps_read(&f,8,&out)==PS_OK);if(rc==PS_OK){eq(&p,&out);n=(unsigned)k;break;}eq(&old,&out);
  for(unsigned i=0;i<PS_SLOTS;i++)if(i!=8){ps_patch t=patch(i);assert(ps_read(&f,i,&out)==PS_OK);eq(&t,&out);}
 }
 assert(n>1000);
 m=initial;p=patch(55);assert(ps_save(&f,8,&p)==PS_OK);assert(ps_read(&f,8,&out)==PS_OK);eq(&p,&out);
 p.present &=~(UINT64_C(1)<<0);assert(ps_save(&f,0,&p)==PS_RANGE);
 p=patch(55);p.values[0]=0xffff;assert(ps_save(&f,0,&p)==PS_RANGE);
 /* r6: interrupted FIRST save (both banks blank before) must recover on the next save,
    including a half-programmed halfword at the failure point. */
 unsigned torn=0;
 for(int k=0;k<400;k++){
  for(int half=0;half<2;half++){
   memset(&m,255,sizeof m);m.fail_after=k;m.ops=0;m.half=half;p=patch(3);int rc=ps_save(&f,5,&p);
   m.fail_after=-1;m.half=0;
   if(rc==PS_OK){assert(ps_read(&f,5,&out)==PS_OK);eq(&p,&out);continue;}
   torn++;
   int r1=ps_read(&f,5,&out);assert(r1==PS_EMPTY);
   p=patch(4);assert(ps_save(&f,6,&p)==PS_OK);assert(ps_read(&f,6,&out)==PS_OK);eq(&p,&out);assert(ps_read(&f,5,&out)==PS_EMPTY);
  }
 }
 assert(torn>100);
 /* Foreign data still locks even with the other bank blank (in either bank, header or body). */
 unsigned offs[]={0,3,14,200,4000,4096+0,4096+14,4096+700,8191};
 for(unsigned j=0;j<sizeof offs/sizeof offs[0];j++){
  memset(&m,255,sizeof m);m.fail_after=-1;m.flash[offs[j]]=0x42;p=patch(1);
  assert(ps_save(&f,0,&p)==PS_CORRUPT);assert(m.flash[offs[j]]==0x42);assert(ps_read(&f,0,&out)==PS_CORRUPT);
 }
 /* Foreign data that happens to start like our header magic but has a committed-looking tail is not ours. */
 memset(&m,255,sizeof m);memcpy(m.flash,"NPB1",4);m.flash[13]=0;p=patch(1);assert(ps_save(&f,0,&p)==PS_CORRUPT);
 /* Clear, raw read and record validation for backup/restore. */
 memset(&m,255,sizeof m);m.fail_after=-1;
 for(unsigned i=0;i<4;i++){p=patch(i);assert(ps_save(&f,i,&p)==PS_OK);}
 uint8_t raw[PS_REC_BYTES];assert(ps_read_raw(&f,2,raw)==PS_OK);
 ps_patch back;assert(ps_record_check(raw,2,&back)==PS_OK);p=patch(2);eq(&p,&back);
 assert(ps_record_check(raw,3,NULL)==PS_CORRUPT); /* slot index is part of the record */
 raw[20]^=1;assert(ps_record_check(raw,2,NULL)==PS_CORRUPT);raw[20]^=1;
 assert(ps_clear(&f,2)==PS_OK);assert(ps_read(&f,2,&out)==PS_EMPTY);assert(ps_read_raw(&f,2,raw)==PS_EMPTY);
 for(unsigned i=0;i<4;i++)if(i!=2){p=patch(i);assert(ps_read(&f,i,&out)==PS_OK);eq(&p,&out);}
 assert(ps_clear(&f,32)==PS_RANGE);
 printf("PASS r6: %u interrupted first saves recovered, foreign data still locks, clear/raw/record check\n",torn);
 printf("PASS: 32 slots, CRC32, validation, %u simulated interrupted erase/program boundaries, old bank intact, other slots verified\n",n);
}
