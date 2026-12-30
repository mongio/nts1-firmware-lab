#include "sysex.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef struct {uint8_t flash[PS_BANK_BYTES*2];const char*why;int writes;} model;
static int rd(void*c,uint32_t a,void*out,size_t n){model*m=c;if(a+n>sizeof m->flash)return -1;memcpy(out,m->flash+a,n);return 0;}
static int er(void*c,uint32_t a){model*m=c;memset(m->flash+a,255,PS_BANK_BYTES);m->writes++;return 0;}
static int pg(void*c,uint32_t a,uint16_t v){model*m=c;m->flash[a]&=(uint8_t)v;m->flash[a+1]&=(uint8_t)(v>>8);return 0;}
static model m;static ps_flash F={&m,rd,er,pg,NULL};
static int o_read(void*c,unsigned s,uint8_t*out){(void)c;return ps_read_raw(&F,s,out);}
static int o_write(void*c,unsigned s,const uint8_t*r){(void)c;ps_patch p;int rc=ps_record_check(r,s,&p);if(rc!=PS_OK)return rc==PS_EMPTY?PS_RANGE:rc;return ps_save(&F,s,&p);}
static int o_clear(void*c,unsigned s){(void)c;return ps_clear(&F,s);}
static const char*o_blocked(void*c){(void)c;return m.why;}
static uint8_t img[6000];static uint32_t img_len=0;
static const uint8_t*o_unit(void*c,unsigned m,unsigned sl,uint32_t*len){(void)c;if(m==4&&sl==1&&img_len){*len=img_len;return img;}return NULL;}
static const sx_ops ops={NULL,o_read,o_write,o_clear,o_blocked,o_unit};
static sx_state st;static uint8_t buf[SX_MAX],out[SX_OUT],tmp[PS_REC_BYTES];
static void feed(const uint8_t*b,unsigned n){for(unsigned i=0;i<n;i++)sx_feed(&st,buf,b[i]);}
static unsigned request(const uint8_t*body,unsigned n){
 uint8_t msg[200];unsigned k=0;msg[k++]=0xf0;msg[k++]=0x7d;msg[k++]=0x4d;msg[k++]=0x4b;msg[k++]=0x31;msg[k++]=0x01;
 memcpy(msg+k,body,n);k+=n;msg[k++]=0xf7;feed(msg,k);
 assert(st.ready==SX_READY);unsigned r=sx_reply(buf,st.len,out,tmp,&ops);st.ready=SX_IDLE;
 assert(r<=SX_OUT&&out[0]==0xf0&&out[r-1]==0xf7);for(unsigned i=1;i<r-1;i++)assert(out[i]<0x80);return r;
}
static ps_patch patch(unsigned n){ps_patch p={0};p.present=(UINT64_C(1)<<PS_PARAMS)-1;for(unsigned i=0;i<PS_PARAMS;i++)p.values[i]=(uint16_t)(n*100+i);for(unsigned i=0;i<4;i++)p.units[i]=n*10+i+1;return p;}
int main(void){
 memset(&m,255,sizeof m);m.why=NULL;m.writes=0;sx_init(&st);
 /* Foreign and Korg SysEx never become requests; realtime bytes may interleave. */
 const uint8_t korg[]={0xf0,0x42,0x30,0x00,0x01,0x57,0x19,0x04,0x00,0xf7};feed(korg,sizeof korg);assert(st.ready==SX_IDLE);
 const uint8_t other[]={0xf0,0x7d,0x4d,0x54,0x58,0x01,0x00,0x01,0xf7};feed(other,sizeof other);assert(st.ready==SX_IDLE);
 const uint8_t cut[]={0xf0,0x7d,0x4d,0x4b,0x31,0x01,0x00,0x90,0x40,0x7f};feed(cut,sizeof cut);assert(st.ready==SX_IDLE);
 const uint8_t rt[]={0xf0,0x7d,0xf8,0x4d,0x4b,0xfe,0x31,0x01,0x00,0xf7};feed(rt,sizeof rt);assert(st.ready==SX_READY);
 /* While a request is pending, the buffer is left alone. */
 uint8_t keep[SX_MAX];memcpy(keep,buf,sizeof buf);const uint8_t other2[]={0xf0,0x7d,0x4d,0x4b,0x31,0x01,0x01,0x05,0xf7};feed(other2,sizeof other2);assert(!memcmp(keep,buf,sizeof buf));
 unsigned r=sx_reply(buf,st.len,out,tmp,&ops);st.ready=SX_IDLE;
 const uint8_t info[]={0xf0,0x7d,0x4d,0x4b,0x31,0x41,0,0,1,7,32,112,SX_BUILD,0xf7};assert(r==sizeof info&&!memcmp(out,info,r));
 /* Overflow is dropped. */
 uint8_t big[200];memset(big,0,sizeof big);big[0]=0xf0;memcpy(big+1,"\x7d\x4d\x4b\x31\x01\x02",6);big[199]=0xf7;feed(big,sizeof big);assert(st.ready==SX_IDLE);
 /* Empty store */
 uint8_t q[1+SX_PACKED+1];q[0]=1;q[1]=4;r=request(q,2);assert(out[6]==1&&out[7]==SX_EMPTY&&out[8]==4&&r==10);
 /* Save through the panel path, then back up and restore into other slots. */
 ps_patch p=patch(7);assert(ps_save(&F,4,&p)==PS_OK);
 r=request(q,2);assert(out[7]==SX_OK&&r==8+1+SX_PACKED+1);
 uint8_t rec[PS_REC_BYTES];assert(sx_unpack(out+9,SX_PACKED,rec,sizeof rec)==PS_REC_BYTES);
 uint8_t raw[PS_REC_BYTES];assert(ps_read_raw(&F,4,raw)==PS_OK&&!memcmp(raw,rec,sizeof rec));
 /* Restoring a record to another slot is refused: the slot index is inside the CRC. */
 q[0]=2;q[1]=9;sx_pack(rec,PS_REC_BYTES,q+2);r=request(q,2+SX_PACKED);assert(out[7]==SX_CK&&out[8]==9);
 /* Restore to the same slot after clearing it. */
 q[0]=3;q[1]=4;r=request(q,2);assert(out[7]==SX_OK);assert(ps_read_raw(&F,4,raw)==PS_EMPTY);
 q[0]=2;q[1]=4;sx_pack(rec,PS_REC_BYTES,q+2);r=request(q,2+SX_PACKED);assert(out[7]==SX_OK);
 ps_patch back;assert(ps_read(&F,4,&back)==PS_OK&&!memcmp(back.values,p.values,sizeof p.values));
 /* Corrupted record */
 rec[30]^=1;sx_pack(rec,PS_REC_BYTES,q+2);r=request(q,2+SX_PACKED);assert(out[7]==SX_CK);rec[30]^=1;
 /* Writes wait for an idle synth, reads do not. */
 m.why="NOTE";int w=m.writes;q[0]=3;q[1]=4;r=request(q,2);assert(out[7]==SX_BUSY&&!memcmp(out+9,"NOTE",4)&&m.writes==w);
 q[0]=1;r=request(q,2);assert(out[7]==SX_OK);m.why=NULL;
 /* Bad requests */
 q[0]=1;q[1]=32;r=request(q,2);assert(out[7]==SX_BAD);
 q[0]=2;q[1]=0;r=request(q,5);assert(out[7]==SX_BAD);
 q[0]=9;r=request(q,1);assert(out[7]==SX_BAD);
 /* Foreign data in the bank locks backup and restore alike. */
 memset(&m,255,sizeof m);m.why=NULL;m.flash[5000]=0x11;q[0]=1;q[1]=0;r=request(q,2);assert(out[7]==SX_CK);
 q[0]=2;q[1]=0;memset(rec,0,sizeof rec);sx_pack(rec,PS_REC_BYTES,q+2);r=request(q,2+SX_PACKED);assert(out[7]==SX_CK&&m.flash[5000]==0x11);
 /* 7-bit packing round trip */
 uint8_t all[PS_REC_BYTES],pk[SX_PACKED],un[PS_REC_BYTES];for(unsigned i=0;i<sizeof all;i++)all[i]=(uint8_t)(i*37+200);
 assert(sx_pack(all,sizeof all,pk)==SX_PACKED);assert(sx_unpack(pk,SX_PACKED,un,sizeof un)==PS_REC_BYTES&&!memcmp(all,un,sizeof un));
 /* r7 unit read: info then all chunks rebuild the exact image */
 q[0]=0x10;q[1]=4;q[2]=1;r=request(q,3);assert(out[7]==SX_EMPTY);
 img_len=4096+0x400+0x84;for(unsigned i=0;i<img_len;i++)img[i]=(uint8_t)(i*13+(i>>7));
 r=request(q,3);assert(out[7]==SX_OK&&out[8]==4&&out[9]==1);
 uint32_t L=0,C=0;for(unsigned i=0;i<5;i++){L|=(uint32_t)out[10+i]<<(7*i);C|=(uint32_t)out[15+i]<<(7*i);}assert(L==img_len&&C==ps_crc(img,img_len));
 uint8_t back2[6000];unsigned got=0;
 for(unsigned c=0;;c++){q[0]=0x11;q[1]=4;q[2]=1;q[3]=c&127;q[4]=c>>7;r=request(q,5);if(out[7]!=SX_OK){assert(out[7]==SX_BAD&&c*SX_CHUNK>=img_len);break;}
  assert(r<=SX_OUT&&out[10]==(c&127)&&out[11]==(c>>7));int k=sx_unpack(out+12,r-13,back2+got,sizeof back2-got);assert(k>0&&(k==SX_CHUNK||got+k==img_len));got+=(unsigned)k;}
 assert(got==img_len&&!memcmp(img,back2,img_len));
 q[0]=0x10;q[1]=2;q[2]=8;r=request(q,3);assert(out[7]==SX_BAD); /* DELAY has 8 slots */
 puts("PASS sysex r7: unit info + chunked image read rebuilds the exact unit, slot limits");
 puts("PASS sysex: MK1 parser ignores Korg/foreign/broken frames, INFO, backup/restore/clear round trip, busy gate, lock");
}
