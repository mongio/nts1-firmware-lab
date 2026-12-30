#include "main_adapter.h"
/* Candidate only, no physical board bindings and no actual firmware entry point.
 * Isolated bank window: 4 KiB aligned, exactly two adjacent external sectors.
 * This logic may not select a different address or erase unrelated flash. */
#define CANDIDATE 0x30000u
static const uint8_t selector_ix[4]={0,3,4,5};
static int ok_port(mk1_native*n){return n&&n->get_value&&n->set_value&&n->unit_identity&&n->idle&&n->edit_count;}
static uint16_t key(unsigned i){return (uint16_t)(((uint16_t)ps_params[i].id<<8)|ps_params[i].sub);}
int mk1_snapshot(mk1_native*n,ps_patch*p){
 if(!ok_port(n)||!p)return PS_RANGE;
 if(!n->idle(n->ctx))return PS_STALE;
 p->present=0;
 uint16_t osc=n->get_value(n->ctx,key(0));int edits=n->edit_count(n->ctx,osc);if(edits<0||edits>6)return PS_STALE;
 for(unsigned i=0;i<PS_PARAMS;i++){
  if(i>=12&&i<18&&(int)(i-12)>=edits){p->values[i]=0;continue;}uint16_t x=n->get_value(n->ctx,key(i));p->values[i]=0;
  if(x==0xffff&&i>=12&&i<18)continue;
  if(x>16383)return PS_CORRUPT;
  p->values[i]=x;p->present|=UINT64_C(1)<<i;
 }
 for(unsigned i=0;i<4;i++){unsigned j=selector_ix[i];if(n->unit_identity(n->ctx,ps_params[j].id,p->values[j],&p->units[i]))return PS_STALE;}
 /* Reject changing state rather than capture a mixed patch. */
 for(unsigned i=0;i<PS_PARAMS;i++){if(!((p->present>>i)&1))continue;if(n->get_value(n->ctx,key(i))!=p->values[i])return PS_STALE;}
 return n->idle(n->ctx)?ps_check(p):PS_STALE;
}
int mk1_recall(mk1_native*n,const ps_patch*p){
 if(!ok_port(n)||ps_check(p)!=PS_OK)return PS_RANGE;
 if(!n->idle(n->ctx))return PS_STALE;
 int edits=n->edit_count(n->ctx,p->values[0]);if(edits<0||edits>6)return PS_STALE;
 /* r6: an edit the synth reported as absent at save time is simply not recalled.
    A stored edit beyond the oscillator's edit count means a different unit. */
 for(unsigned i=12;i<18;i++)if(((p->present>>i)&1)&&(int)(i-12)>=edits)return PS_STALE;
 /* Preflight unit identities before touching sound state.  The adapter must
    return an error for unknown/changed slot (not just a display-name match). */
 for(unsigned i=0;i<4;i++){unsigned j=selector_ix[i];uint32_t h=0;if(n->unit_identity(n->ctx,ps_params[j].id,p->values[j],&h)||h!=p->units[i])return PS_STALE;}
 for(unsigned i=0;i<PS_PARAMS;i++){
  if(!((p->present>>i)&1))continue;
  /* M1.20 key 40 reads internal tempo but WRITES a scaled panel value.
   * Keep the original NPS1 record intact. Leave the live clock alone. */
  if(ps_params[i].id==40)continue;
  if(n->get_value(n->ctx,key(i))==p->values[i])continue;
  n->set_value(n->ctx,key(i),p->values[i]);
  if(n->get_value(n->ctx,key(i))!=p->values[i])return PS_PARAM_BASE-(int)ps_params[i].id;
 }
 return PS_OK;
}
static int within(mk1_storage*s,uint32_t a,size_t n){return s&&s->base==CANDIDATE&&a<=PS_BANK_BYTES*2&&n<=PS_BANK_BYTES*2-a;}
static int read_cb(void*ctx,uint32_t a,void*out,size_t n){mk1_storage*s=ctx;if(!within(s,a,n)||!s->port.read)return -1;return s->port.read(s->port.ctx,s->base+a,out,n);}
static int erase_cb(void*ctx,uint32_t a){mk1_storage*s=ctx;if(!within(s,a,PS_BANK_BYTES)||a%PS_BANK_BYTES||!s->port.erase_sector||!s->port.protection||!s->port.idle(s->port.ctx))return -1;
 if(!s->unlocked){/* Explicit unlock immediately before first guarded erase. */ if(s->port.protection(s->port.ctx,0))return -1;s->unlocked=1;}
 return s->port.erase_sector(s->port.ctx,(s->base+a)>>12);}
static int range_cb(void*ctx,uint32_t a,const void*p,size_t n){mk1_storage*s=ctx;if(!within(s,a,n)||!s->unlocked||!s->port.write||a%2||n%2||n==0)return -1;return s->port.write(s->port.ctx,s->base+a,p,n);}
static int word_cb(void*ctx,uint32_t a,uint16_t v){uint8_t b[2]={(uint8_t)v,(uint8_t)(v>>8)};return range_cb(ctx,a,b,2);}
static ps_flash flash_api(mk1_storage*s){ps_flash f={s,read_cb,erase_cb,word_cb,range_cb};return f;}
/* Unlock only for this transaction, relock whatever happened. p==NULL clears. */
static int guarded(mk1_storage*s,unsigned slot,const ps_patch*p){
 ps_flash f=flash_api(s);int rc=p?ps_save(&f,slot,p):ps_clear(&f,slot);
 if(s->unlocked){int lock=s->port.protection(s->port.ctx,1);s->unlocked=0;if(lock)return PS_IO;}
 return rc;
}
int mk1_save(mk1_storage*s,unsigned slot){
 if(!s||s->base!=CANDIDATE||slot>=PS_SLOTS||s->unlocked)return PS_RANGE;
 ps_patch p;int rc=mk1_snapshot(&s->port,&p);if(rc!=PS_OK)return rc;
 return guarded(s,slot,&p);
}
int mk1_put(mk1_storage*s,unsigned slot,const ps_patch*p){
 if(!s||s->base!=CANDIDATE||slot>=PS_SLOTS||s->unlocked||!ok_port(&s->port))return PS_RANGE;
 if(p&&ps_check(p)!=PS_OK)return PS_CORRUPT;
 if(!s->port.idle(s->port.ctx))return PS_STALE;
 return guarded(s,slot,p);
}
int mk1_read_raw(mk1_storage*s,unsigned slot,uint8_t out[PS_REC_BYTES]){if(!s||s->base!=CANDIDATE)return PS_RANGE;ps_flash f=flash_api(s);return ps_read_raw(&f,slot,out);}
int mk1_read(mk1_storage*s,unsigned slot,ps_patch*p){if(!s||s->base!=CANDIDATE)return PS_RANGE;ps_flash f=flash_api(s);return ps_read(&f,slot,p);}
int mk1_load(mk1_storage*s,unsigned slot){if(!s)return PS_RANGE;ps_patch p;int r=mk1_read(s,slot,&p);return r==PS_OK?mk1_recall(&s->port,&p):r;}
