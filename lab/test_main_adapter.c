#include "main_adapter.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef struct{unsigned char mem[8192];uint16_t values[1280];int idle,unlocked,erases,writes,foreign;unsigned set_count;} sim;
static int rd(void*c,uint32_t a,void*out,size_t n){sim*s=c;assert(a>=0x30000&&a+n<=0x32000);memcpy(out,s->mem+a-0x30000,n);return 0;}
static int wr(void*c,uint32_t a,const void*p,size_t n){sim*s=c;assert(a>=0x30000&&a+n<=0x32000&&s->unlocked);s->writes++;const unsigned char*b=p;for(unsigned i=0;i<n;i++){unsigned char*x=s->mem+a-0x30000+i;assert((*x&b[i])==b[i]);*x&=b[i];}return 0;}
static int er(void*c,uint32_t a){sim*s=c;assert((a==0x30||a==0x31)&&s->unlocked);s->erases++;memset(s->mem+(a-0x30)*4096,255,4096);return 0;}
static int protect(void*c,int l){sim*s=c;s->unlocked=!l;return 0;}
static int idle(void*c){return ((sim*)c)->idle;}
static unsigned ix(uint16_t k){return (k>>8)*16+(k&15);}
static uint16_t get(void*c,uint16_t k){return ((sim*)c)->values[ix(k)];}
static void set(void*c,uint16_t k,uint16_t v){sim*s=c;s->set_count++;s->values[ix(k)]=v;}
static int edits(void*c,uint16_t v){(void)c;(void)v;return 6;}
static int ident(void*c,uint8_t id,uint16_t type,uint32_t*out){sim*s=c;*out=1u+((uint32_t)id<<16)+type+(s->foreign?1000:0);return 0;}
int main(void){
 sim s={0};memset(s.mem,255,sizeof s.mem);s.idle=1;
 mk1_storage o={{&s,rd,wr,er,protect,idle,get,set,ident,edits},0x30000,0};
 for(unsigned i=0;i<PS_PARAMS;i++){uint16_t k=ps_params[i].id*256+ps_params[i].sub;set(&s,k,i);}
 s.set_count=0;s.mem[700]=42;
 assert(mk1_save(&o,0)==PS_CORRUPT&&s.erases==0&&s.writes==0);s.mem[700]=255;
 s.idle=0;assert(mk1_save(&o,0)==PS_STALE&&s.erases==0);s.idle=1;
 assert(mk1_save(&o,0)==PS_OK&&!s.unlocked&&s.erases==1);
 for(unsigned i=0;i<PS_PARAMS;i++)set(&s,ps_params[i].id*256+ps_params[i].sub,0);
 s.set_count=0;s.foreign=1;
 assert(mk1_load(&o,0)==PS_STALE&&s.set_count==0);s.foreign=0;
 assert(mk1_load(&o,0)==PS_OK&&s.set_count==PS_PARAMS-2);
 for(unsigned i=0;i<PS_PARAMS;i++)assert(get(&s,ps_params[i].id*256+ps_params[i].sub)==(ps_params[i].id==40?0:i));
 o.base=0x1000;assert(mk1_save(&o,1)==PS_RANGE);
 /* r6: an active custom edit reported absent (0xffff) at save time must not make the preset unloadable. */
 {ps_patch q;for(unsigned i=0;i<PS_PARAMS;i++)set(&s,ps_params[i].id*256+ps_params[i].sub,i);
  set(&s,5*256+3,0xffff);assert(mk1_snapshot(&o.port,&q)==PS_OK);assert(!((q.present>>15)&1));
  set(&s,5*256+3,7);assert(mk1_recall(&o.port,&q)==PS_OK);assert(get(&s,5*256+3)==7);}
 printf("PASS main adapter: range/idle/foreign-data lock, transactional save/recall, unit mismatch before changes, relock\n");
}
