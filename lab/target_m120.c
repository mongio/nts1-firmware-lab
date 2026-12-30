/* Experimental integration for EXACT Korg M1.20, stock P1.00.
 * Do not enable physical flashing without independent integration review.
 * The patch hooks only native panel dispatch, panel task creation/poll.
 * No edit of bootloader, DSP or panel payload.
 */
#include "main_adapter.h"
#include "menu.h"
#include "sysex.h"
#include <stddef.h>
#include <stdint.h>
#define PTR8(a) (*(volatile uint8_t*)(uintptr_t)(a))
#define PTR32(a) (*(volatile uint32_t*)(uintptr_t)(a))
#define FN(a,T) ((T)(uintptr_t)((a)|1u))
#define STATE_BASE 0x2000ced8u
#define STACK_RESERVE 48u
#define MAGIC 0x4d4b3150u
#define BANK_BASE 0x30000u /* candidate 4 KiB QSPI sectors 0x30/31; never other sectors */
/* HOLD flags live here, in RAM we own from boot: the SDRAM top is only safe for
 * buffers written at the moment of use (Korg initialises SDRAM after this task starts). */
typedef struct{uint32_t press_at,last_click;uint8_t on,armed,click,ribbon,show,egdown,used;} hold_flags;
typedef struct{uint32_t magic;mk1_menu menu;sx_state sx;hold_flags hold;} state;
/* r6: MK1 SysEx buffers in the unused top of external SDRAM (Korg objects end
 * near 0xC078D0E0). Touched only while an MK1 request or reply is in flight. */
#define SX_RX ((uint8_t*)(uintptr_t)0xc07f0000u)
#define SX_TX ((uint8_t*)(uintptr_t)0xc07f0100u)
#define SX_TMP ((uint8_t*)(uintptr_t)0xc07f0200u)
#define SX_PATCH ((ps_patch*)(uintptr_t)0xc07f0280u)
/* r7 EG HOLD: double click on EG latches the notes, double click again releases them.
 * (A long press on EG is Korg's tremolo shift, so it cannot be used.) */
#define HOLD_SHORT_US 250000u
#define HOLD_DOUBLE_US 350000u
#define H ((volatile hold_flags*)&S->hold)
#define HELD ((volatile uint8_t*)(uintptr_t)0xc07f0300u) /* 160-bit map, cleared each time HOLD starts */
_Static_assert(sizeof(state)<=STACK_RESERVE,"state exceeds reserved space");
#define S ((state*)(uintptr_t)STATE_BASE)
static int phys_read(void*unused,uint32_t a,void*out,size_t n){
 (void)unused;return FN(0x0802d104,int(*)(uint32_t,void*,size_t))(a,out,n);
}
static int phys_write(void*unused,uint32_t a,const void*p,size_t n){
 (void)unused;return FN(0x0802d130,int(*)(uint32_t,const void*,size_t))(a,p,n);
}
static int phys_erase(void*unused,uint32_t sector){
 (void)unused;return FN(0x0802d15c,int(*)(uint32_t))(sector);
}
static int phys_protect(void*unused,int lock){
 (void)unused;FN(0x0802d0c8,void(*)(int))(lock);return 0;
}
static const char* blocked(void){
 uint32_t ipsr,pri,mask;
 __asm volatile("mrs %0,ipsr\n mrs %1,basepri\n mrs %2,primask":"=r"(ipsr),"=r"(pri),"=r"(mask));
 if(ipsr||pri||mask)return "IRQ ";
 if(PTR8(0x42410238u)||FN(0x080273d0,uint32_t(*)(void))()!=3)return "MODE";
 if(!(PTR8(0x2000b4b3u)&1u))return "RDY1";
 if(!(PTR32(0x2000ae88u)&0x40u))return "RDY2";
 if(PTR8(0x2000af6du)&4u)return "UNIT";
 if(PTR8(0x2000bd12u)||PTR8(0x2000bd13u))return "NOTE";
 return NULL;
}
static int native_idle(void*unused){(void)unused;return !blocked();}
static uint16_t native_get(void*unused,uint16_t key){
 (void)unused;return FN(0x0802fd38,uint16_t(*)(uint32_t,uint32_t))(key,1);
}
static void native_set(void*unused,uint16_t key,uint16_t val){
 (void)unused;/* r2=2 inhibits the native extra MIDI feedback dispatch, preserving synth setter. */
 FN(0x0802fa70,void(*)(uint32_t,uint32_t,uint32_t,uint32_t))(key,val,2,0);
}
static const uint8_t* payload(unsigned id,unsigned type,unsigned*bound){
 unsigned built=0;uintptr_t fn=0;unsigned max=0;
 switch(id){
 case 0:built=4;fn=0x0802a9d0;max=0x8ff0;break;
 case 18:built=5;fn=0x0802a004;max=0x1ff4;break;
 case 24:built=6;fn=0x0802a310;max=0x3ff0;break;
 case 30:built=6;fn=0x0802a648;max=0x3ff0;break;
 default:return NULL;
 }
 *bound=built;
 if(type<built)return NULL;
 if(type>=built+16)return NULL;
 const uint8_t*p=FN(fn,const uint8_t*(*)(unsigned))(type-built);
 if(!p||(uintptr_t)p<0xc0680008u||(uintptr_t)p>0xc0771bf0u)return NULL;
 uint32_t size=*(const uint32_t*)(p-8);
 if(size<36||size>max)return NULL;
 return p;
}
static int native_identity(void*unused,uint8_t id,uint16_t type,uint32_t*out){
 (void)unused;unsigned built=0;const uint8_t*p=payload(id,type,&built);
 if(built&&type<built){*out=0x4b000001u|((uint32_t)id<<16)|((uint32_t)type<<8);return 0;}
 if(!p)return -1;
 /* Stock unit image header includes data size, program CRC32, developer ID,
  * program ID and version. Fold the exact 40-byte fingerprint, not just name. */
 uint32_t h=ps_crc(p-8,40);*out=h?h:1;return 0;
}
static int native_edits(void*unused,uint16_t osc){
 (void)unused;unsigned built=0;const uint8_t*p=payload(0,osc,&built);
 if(osc<built)return 0;
 if(!p)return -1;
 unsigned n=p[0x20];return n<=6?(int)n:-1;
}
static mk1_storage make_storage(void){
 mk1_storage st={{NULL,phys_read,phys_write,phys_erase,phys_protect,native_idle,native_get,native_set,native_identity,native_edits},BANK_BASE,0};return st;
}
static void popup(const char*t,uint32_t ms){FN(0x0802e920,void(*)(const char*,uint32_t,uint32_t,uint32_t))(t,4,0,ms);}
static void draw_menu(void){char t[5];menu_text(&S->menu,t);popup(t,0x7fffffffu);}
static uint32_t micros_now(void){uintptr_t timer=PTR32(0x20010534u);return PTR32(timer+0x24u);}
/* ChibiOS static thread creator: original stack end preserved, first 32 bytes
 * reserved; task state initialized before task starts. */
void* preset_panel_create(void*base,uint32_t len,uint32_t pri,void*entry,void*arg){
 if((uintptr_t)base!=STATE_BASE||len!=0x548u||PTR8(0x2000842au)||PTR8(0x42410238u))return FN(0x080207a4,void*(*)(void*,uint32_t,uint32_t,void*,void*))(base,len,pri,entry,arg);
 S->magic=0;menu_init(&S->menu);sx_init(&S->sx);
 H->on=0;H->armed=0;H->click=0;H->last_click=0;H->press_at=0;H->ribbon=0;H->show=0;H->egdown=0;H->used=0;
 S->magic=MAGIC;
 return FN(0x080207a4,void*(*)(void*,uint32_t,uint32_t,void*,void*))( (uint8_t*)base+STACK_RESERVE,len-STACK_RESERVE,pri,entry,arg);
}
static void hold_toggle(void);
void preset_panel_dispatch(const uint8_t*msg){
 void (*stock)(const uint8_t*)=FN(0x08033e08,void(*)(const uint8_t*));
 if(PTR8(0x2000842au)||PTR8(0x42410238u)||S->magic!=MAGIC||FN(0x080273d0,uint32_t(*)(void))()!=3){stock(msg);return;}
 uint8_t cmd=msg[0]&7u,old=S->menu.mode;
 if(cmd==0&&msg[1]<7){uint32_t now=micros_now();
  if(msg[1]!=SW_EG)H->click=0;                                   /* any other key breaks the double click */
  else if(msg[2]&1){H->egdown=1;H->used=0;H->armed=S->menu.mode==MENU_OFF;H->press_at=now;}
  else{H->egdown=0;
   if(H->armed&&!H->used){H->armed=0;
    if(now-H->press_at>HOLD_SHORT_US)H->click=0;                 /* long press = tremolo shift, not a click */
    else if(H->click&&now-H->last_click<=HOLD_DOUBLE_US){H->click=0;hold_toggle();}
    else{H->click=1;H->last_click=now;}}
   else{H->armed=0;H->click=0;}}}
 /* As on MTXT-1 (mkII): EG held + TYPE one step back toggles HOLD. That TYPE step is
  * not passed on, so the EG type does not change. */
 if(cmd==1&&msg[1]==0&&H->egdown&&S->menu.mode==MENU_OFF){int d=msg[2]&127;if(d>=64){H->used=1;H->click=0;hold_toggle();return;}}
 if(cmd==0&&msg[1]<7){int swallow=menu_key(&S->menu,msg[1],msg[2]&1,micros_now());if(!swallow)stock(msg);
  if(S->menu.mode==MENU_LOAD||S->menu.mode==MENU_SAVE){if(old!=S->menu.mode)draw_menu();}
  else if(S->menu.mode==MENU_BUSY&&old!=MENU_BUSY)popup("BUSY",1500);
  else if(S->menu.mode==MENU_OFF&&old!=MENU_OFF)popup("EXIT",500);
  return;
 }
 if(cmd==1&&msg[1]==0){int delta=msg[2]&127;if(delta>=64)delta-=128;
  if(menu_type(&S->menu,delta)){if(S->menu.mode!=MENU_BUSY)draw_menu();return;}}
 if(cmd==2&&msg[1]<2&&menu_other(&S->menu))return;
 /* All note/ribbon events, release events from unrelated sources, ACK etc. pass. */
 if(cmd==2||cmd==0)menu_other(&S->menu);
 stock(msg);
}
/* Korg slot getters (SDRAM copy of each installed unit: [len][crc][image]). */
static const uint8_t* unit_image(void*c,unsigned m,unsigned slot,uint32_t*len){
 (void)c;static const uint32_t ptr[5]={0,0x08029fd0u,0x0802a2d4u,0x0802a60cu,0x0802a994u},sz[5]={0,0x0802a04cu,0x0802a35cu,0x0802a694u,0x0802aa6eu};
 if(m<1||m>4||slot>15)return NULL;
 const uint8_t*p=FN(ptr[m],const uint8_t*(*)(uint32_t))(slot);uint32_t n=FN(sz[m],uint32_t(*)(uint32_t))(slot);
 if(!p||!n||n>0x8ff0u||(uintptr_t)p<0xc0680000u||(uintptr_t)p+n>0xc0784070u)return NULL;
 *len=n;return p;
}
static int hold_ready(void){return S->magic==MAGIC&&!PTR8(0x2000842au)&&!PTR8(0x42410238u);}
static void stock_off(uint32_t note){FN(0x08030760,void(*)(uint32_t))(note);}
static void stock_on(uint32_t note,uint32_t vel){FN(0x080306dc,void(*)(uint32_t,uint32_t))(note,vel);}
static uint32_t lock(void){uint32_t old;__asm volatile("mrs %0,basepri":"=r"(old));__asm volatile("msr basepri,%0"::"r"(0x20u):"memory");return old;}
static void unlock(uint32_t old){__asm volatile("msr basepri,%0"::"r"(old):"memory");}
/* Take every latched note except keep (0xff = none) out of the set; returns them as a 160-bit map. */
static void take_latched(uint8_t keep,uint8_t out[20]){
 uint32_t k=lock();for(unsigned i=0;i<20;i++){out[i]=HELD[i];HELD[i]=0;}
 if(keep<160&&(out[keep>>3]>>(keep&7)&1u)){out[keep>>3]&=(uint8_t)~(1u<<(keep&7));}
 unlock(k);
}
static void release_map(const uint8_t m[20]){for(unsigned n=0;n<160;n++)if(m[n>>3]>>(n&7)&1u)stock_off(n);}
/* Note hooks (MIDI and keyboard). Stock first for note on, so a latched legato line
 * never empties the note stack; the previously latched notes are dropped after it. */
void preset_note_on(uint32_t note,uint32_t vel){
 if(!hold_ready()||!H->on){stock_on(note,vel);return;}
 uint8_t was[20];take_latched(0xff,was);
 uint8_t n=(uint8_t)(note<160?note:159);
 if(was[n>>3]>>(n&7)&1u){was[n>>3]&=(uint8_t)~(1u<<(n&7));stock_off(note);} /* re-pressed latched note */
 stock_on(note,vel);release_map(was);
}
void preset_note_off(uint32_t note){
 if(!hold_ready()||!H->on||note>=160){stock_off(note);return;}
 uint32_t k=lock();HELD[note>>3]|=(uint8_t)(1u<<(note&7));unlock(k);
}
/* Touch keyboard (ribbon): Korg's handler takes the position, 0 = finger lifted.
 * In HOLD the lift is kept back; a new touch moves the held note (legato). */
static void stock_ribbon(uint32_t pos){FN(0x08030628,void(*)(uint32_t))(pos);}
void preset_ribbon(uint32_t pos){
 if(!hold_ready()||!H->on){stock_ribbon(pos);return;}
 if(!pos){H->ribbon=1;return;}
 H->ribbon=0;stock_ribbon(pos);
}
static void hold_toggle(void){
 /* The message is shown from the next panel poll: Korg redraws the EG page right after
    this button event and would cover it at once. */
 if(!H->on){for(unsigned i=0;i<20;i++)HELD[i]=0;H->ribbon=0;H->on=1;H->show=1;return;}
 H->on=0;uint8_t was[20];take_latched(0xff,was);release_map(was);
 if(H->ribbon){H->ribbon=0;stock_ribbon(0);}
 H->show=2;
}
/* Stock page redraw (OSC, FILTER, EG, MOD, DELAY, REVERB, ARP, edits): the same
 * routine the panel uses when a section button is pressed. It reads the live
 * state, so after LOAD the display matches what is playing. */
static void redraw_page(void){
 unsigned pg=FN(0x0802f19c,uint32_t(*)(void))();
 if(pg>=1&&pg<=17)FN(0x0802ed80,void(*)(uint32_t))(pg);
}
/* USB MIDI input, cable 0. Stock parser first, always; MK1 frames are only
 * copied when the stock parser accepted the byte. */
uint32_t preset_usb_byte(uint32_t port,uint32_t byte){
 uint32_t r=FN(0x0802b718,uint32_t(*)(uint32_t,uint32_t))(port,byte);
 if(r&&port==0&&S->magic==MAGIC&&!PTR8(0x2000842au)&&!PTR8(0x42410238u))sx_feed(&S->sx,SX_RX,(uint8_t)byte);
 return r;
}
static int usb_send(const uint8_t*p,unsigned n){
 if(!FN(0x0802caa0,uint32_t(*)(void))())return -1;           /* USB not configured */
 unsigned room=FN(0x0802caac,uint32_t(*)(void))();           /* 3/4 of free packets */
 unsigned need=(n+2)/3+2;
 if(room*4u<need*3u)return 1;
 uint32_t old;__asm volatile("mrs %0,basepri":"=r"(old));
 __asm volatile("msr basepri,%0"::"r"(0x20u):"memory");
 for(unsigned i=0;i<n;i++)FN(0x0802c748,uint32_t(*)(uint32_t,uint32_t))(0,p[i]);
 __asm volatile("msr basepri,%0"::"r"(old):"memory");
 return 0;
}
static int sx_read(void*c,unsigned slot,uint8_t*out){return mk1_read_raw((mk1_storage*)c,slot,out);}
static int sx_write(void*c,unsigned slot,const uint8_t*rec){
 int rc=ps_record_check(rec,slot,SX_PATCH);if(rc==PS_EMPTY)return PS_RANGE;if(rc!=PS_OK)return rc;
 return mk1_put((mk1_storage*)c,slot,SX_PATCH);
}
static int sx_clear(void*c,unsigned slot){return mk1_put((mk1_storage*)c,slot,NULL);}
static const char* sx_blocked(void*c){(void)c;return blocked();}
static void sysex_service(uint32_t sp){
 sx_state*x=&S->sx;
 if(x->ready==SX_READY){
  unsigned n;
  if(!(sp>STATE_BASE+STACK_RESERVE+680u&&sp<STATE_BASE+0x548u))n=0;
  else if(S->menu.mode!=MENU_OFF){
   /* Panel menu open: answer BUSY "MENU" without touching flash. */
   uint8_t*o=SX_TX;unsigned k=0;o[k++]=0xf0;o[k++]=0x7d;o[k++]=0x4d;o[k++]=0x4b;o[k++]=0x31;o[k++]=0x41;o[k++]=SX_RX[5]&0x7f;o[k++]=SX_BUSY;
   o[k++]=(x->len>6?SX_RX[6]:0x7f)&0x7f;o[k++]='M';o[k++]='E';o[k++]='N';o[k++]='U';o[k++]=0xf7;n=k;
  }else{
   mk1_storage st=make_storage();sx_ops ops={&st,sx_read,sx_write,sx_clear,sx_blocked,unit_image};
   n=sx_reply(SX_RX,x->len,SX_TX,SX_TMP,&ops);
  }
  if(!n){x->ready=SX_IDLE;return;}
  x->out_len=(uint8_t)n;x->tries=0;x->ready=SX_SEND;
 }
 if(x->ready==SX_SEND){
  int rc=usb_send(SX_TX,x->out_len);
  if(rc==1&&++x->tries<50)return;                            /* about 1 s of panel polls */
  x->ready=SX_IDLE;
 }
}
int preset_panel_poll(void){
 int result=FN(0x080328d8,int(*)(void))();
 if(PTR8(0x2000842au)||PTR8(0x42410238u)||FN(0x080273d0,uint32_t(*)(void))()!=3||S->magic!=MAGIC)return result;
 uint32_t sp;__asm volatile("mov %0,sp":"=r"(sp));
 /* Nonzero means the stock panel loop is ending (shutdown/mode change). */
 if(result){if(S->menu.job)menu_done(&S->menu);S->sx.ready=SX_IDLE;return result;}
 if(H->show){popup(H->show==1?"HOLD":"HOFF",1500);H->show=0;}
 if(!S->menu.job){if(S->sx.ready!=SX_IDLE)sysex_service(sp);return result;}
 const char* reason=(sp>STATE_BASE+STACK_RESERVE+680u&&sp<STATE_BASE+0x548u)?blocked():"STAK";
 if(reason){menu_done(&S->menu);popup(reason,2200);return result;}
 unsigned job=S->menu.job,slot=S->menu.job_slot;
 mk1_storage st=make_storage();
 int rc=job==MENU_SAVE?mk1_save(&st,slot):mk1_load(&st,slot);
 menu_done(&S->menu);
 if(rc==PS_OK){if(job==MENU_LOAD)redraw_page();popup(job==MENU_SAVE?"SAVE":"LOAD",1000);}
 else if(rc<=PS_PARAM_BASE){
  unsigned n=(unsigned)(PS_PARAM_BASE-rc);
  char t[5]={'P','-',(char)('0'+n/10),(char)('0'+n%10),0};popup(t,3000);
 }
 else if(rc==PS_EMPTY)popup("EMPT",1800);
 else if(rc==PS_STALE)popup("WAIT",2000);
 else if(rc==PS_IO)popup(job==MENU_SAVE?"S-IO":"L-IO",3000);
 else if(rc==PS_CORRUPT)popup(job==MENU_SAVE?"S-CK":"L-CK",3000);
 else popup("RANG",3000);
 return result;
}
