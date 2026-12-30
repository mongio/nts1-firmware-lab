#include "sysex.h"
static const uint8_t prefix[5]={0x7d,0x4d,0x4b,0x31,0x01};
enum { P_IDLE=0,P_COLLECT=1,P_SKIP=2 };
void sx_init(sx_state*s){s->st=P_IDLE;s->pos=0;s->ready=SX_IDLE;s->out_len=0;s->tries=0;s->len=0;}
void sx_feed(sx_state*s,uint8_t*buf,uint8_t b){
 if(b>=0xf8)return;                       /* realtime may interleave */
 if(s->ready!=SX_IDLE){if(b==0xf0||b==0xf7)s->st=P_IDLE;return;}
 if(b==0xf0){s->st=P_COLLECT;s->pos=0;return;}
 if(s->st==P_IDLE)return;
 if(b==0xf7){
  if(s->st==P_COLLECT&&s->pos>=6){s->len=s->pos;s->st=P_IDLE;__atomic_signal_fence(__ATOMIC_SEQ_CST);s->ready=SX_READY;}
  else s->st=P_IDLE;
  return;
 }
 if(b&0x80){s->st=P_IDLE;return;}        /* any other status ends the message */
 if(s->st!=P_COLLECT)return;
 if(s->pos<sizeof prefix&&b!=prefix[s->pos]){s->st=P_SKIP;return;}
 if(s->pos>=SX_MAX){s->st=P_SKIP;return;}
 buf[s->pos++]=b;
}
unsigned sx_pack(const uint8_t*in,unsigned n,uint8_t*out){
 unsigned o=0;
 for(unsigned i=0;i<n;i+=7){unsigned k=n-i<7?n-i:7;uint8_t msb=0;for(unsigned j=0;j<k;j++)msb|=(uint8_t)((in[i+j]>>7)<<j);
  out[o++]=msb;for(unsigned j=0;j<k;j++)out[o++]=in[i+j]&0x7f;}
 return o;
}
int sx_unpack(const uint8_t*in,unsigned n,uint8_t*out,unsigned max){
 unsigned o=0;
 for(unsigned i=0;i<n;){uint8_t msb=in[i++];unsigned k=n-i<7?n-i:7;if(!k||msb>>k)return -1;
  for(unsigned j=0;j<k;j++){uint8_t v=in[i++];if(v&0x80||o>=max)return -1;out[o++]=(uint8_t)(v|(((msb>>j)&1)<<7));}}
 return (int)o;
}
static int status(int rc){
 switch(rc){case PS_OK:return SX_OK;case PS_EMPTY:return SX_EMPTY;case PS_STALE:return SX_BUSY;
 case PS_IO:return SX_IO;case PS_CORRUPT:return SX_CK;default:return SX_BAD;}
}
static unsigned head(uint8_t*out,uint8_t op,uint8_t st){
 out[0]=0xf0;out[1]=0x7d;out[2]=0x4d;out[3]=0x4b;out[4]=0x31;out[5]=0x41;out[6]=op;out[7]=st;return 8;
}
static unsigned busy(uint8_t*out,uint8_t op,uint8_t slot,const char*why){
 unsigned n=head(out,op,SX_BUSY);out[n++]=slot;for(unsigned i=0;i<4;i++)out[n++]=(uint8_t)(why[i]&0x7f);out[n++]=0xf7;return n;
}
unsigned sx_reply(const uint8_t*req,unsigned len,uint8_t out[SX_OUT],uint8_t*rec,const sx_ops*ops){
 if(len<6)return 0;
 for(unsigned i=0;i<sizeof prefix;i++)if(req[i]!=prefix[i])return 0;
 uint8_t op=req[5];const uint8_t*a=req+6;unsigned n=len-6;
 if(op==0){unsigned o=head(out,0,SX_OK);out[o++]=SX_PROTO;out[o++]=SX_REVISION;out[o++]=PS_SLOTS;out[o++]=PS_REC_BYTES;out[o++]=SX_BUILD;out[o++]=0xf7;return o;}
 if(op==0x10||op==0x11){
  static const uint8_t slots[5]={0,16,8,8,16};
  unsigned want=op==0x10?2:4;uint8_t m=n>0?a[0]:0,s=n>1?a[1]:0;
  unsigned o=head(out,op,SX_BAD);out[o++]=m&0x7f;out[o++]=s&0x7f;
  if(n!=want||m<1||m>4||s>=slots[m]||!ops->unit){out[o++]=0xf7;return o;}
  uint32_t len=0;const uint8_t*p=ops->unit(ops->ctx,m,s,&len);
  if(!p||!len){out[7]=SX_EMPTY;out[o++]=0xf7;return o;}
  if(op==0x10){uint32_t c=ps_crc(p,len);out[7]=SX_OK;
   for(unsigned i=0;i<5;i++)out[o++]=(uint8_t)((len>>(7*i))&0x7f);
   for(unsigned i=0;i<5;i++)out[o++]=(uint8_t)((c>>(7*i))&0x7f);
   out[o++]=0xf7;return o;}
  uint32_t chunk=(uint32_t)a[2]|((uint32_t)a[3]<<7),off=chunk*SX_CHUNK;
  out[o++]=a[2];out[o++]=a[3];
  if(off>=len){out[o++]=0xf7;return o;}
  uint32_t k=len-off<SX_CHUNK?len-off:SX_CHUNK;out[7]=SX_OK;
  o+=sx_pack(p+off,k,out+o);out[o++]=0xf7;return o;
 }
 if(op>3){unsigned o=head(out,op&0x7f,SX_BAD);out[o++]=0xf7;return o;}
 uint8_t slot=n?a[0]:0x7f;
 if(!n||slot>=PS_SLOTS||(op==2&&n!=1+SX_PACKED)||(op!=2&&n!=1)){unsigned o=head(out,op,SX_BAD);out[o++]=slot&0x7f;out[o++]=0xf7;return o;}
 if(op==1){
  int rc=ops->read_raw(ops->ctx,slot,rec);
  unsigned o=head(out,1,(uint8_t)status(rc));out[o++]=slot;
  if(rc==PS_OK)o+=sx_pack(rec,PS_REC_BYTES,out+o);
  out[o++]=0xf7;return o;
 }
 const char*why=ops->blocked(ops->ctx);if(why)return busy(out,op,slot,why);
 int rc;
 if(op==2){if(sx_unpack(a+1,SX_PACKED,rec,PS_REC_BYTES)!=(int)PS_REC_BYTES)rc=PS_RANGE;else rc=ops->write_rec(ops->ctx,slot,rec);}
 else rc=ops->clear(ops->ctx,slot);
 unsigned o=head(out,op,(uint8_t)status(rc));out[o++]=slot;out[o++]=0xf7;return o;
}
