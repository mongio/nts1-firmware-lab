/* Experimental integration for EXACT Korg M1.20, stock P1.00.
 * Do not enable physical flashing without independent integration review.
 * The patch hooks only native panel dispatch, panel task creation/poll.
 * No edit of bootloader, DSP or panel payload.
 */
#include "main_adapter.h"
#include "menu.h"
#include <stddef.h>
#include <stdint.h>
#define PTR8(a) (*(volatile uint8_t*)(uintptr_t)(a))
#define PTR32(a) (*(volatile uint32_t*)(uintptr_t)(a))
#define FN(a,T) ((T)(uintptr_t)((a)|1u))
#define STATE_BASE 0x2000ced8u
#define STACK_RESERVE 32u
#define MAGIC 0x4d4b3150u
#define BANK_BASE 0x30000u /* candidate 4 KiB QSPI sectors 0x30/31; never other sectors */
typedef struct{uint32_t magic;mk1_menu menu;} state;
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
 S->magic=0;menu_init(&S->menu);S->magic=MAGIC;
 return FN(0x080207a4,void*(*)(void*,uint32_t,uint32_t,void*,void*))( (uint8_t*)base+STACK_RESERVE,len-STACK_RESERVE,pri,entry,arg);
}
void preset_panel_dispatch(const uint8_t*msg){
 void (*stock)(const uint8_t*)=FN(0x08033e08,void(*)(const uint8_t*));
 if(PTR8(0x2000842au)||PTR8(0x42410238u)||S->magic!=MAGIC||FN(0x080273d0,uint32_t(*)(void))()!=3){stock(msg);return;}
 uint8_t cmd=msg[0]&7u,old=S->menu.mode;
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
int preset_panel_poll(void){
 int result=FN(0x080328d8,int(*)(void))();
 if(PTR8(0x2000842au)||PTR8(0x42410238u)||FN(0x080273d0,uint32_t(*)(void))()!=3||S->magic!=MAGIC||!S->menu.job)return result;
 uint32_t sp;__asm volatile("mov %0,sp":"=r"(sp));
 if(result){menu_done(&S->menu);return result;}
 const char* reason=(sp>STATE_BASE+STACK_RESERVE+680u&&sp<STATE_BASE+0x548u)?blocked():"STAK";
 if(reason){menu_done(&S->menu);popup(reason,2200);return result;}
 unsigned job=S->menu.job,slot=S->menu.job_slot;
 mk1_storage st=make_storage();
 int rc=job==MENU_SAVE?mk1_save(&st,slot):mk1_load(&st,slot);
 menu_done(&S->menu);
 if(rc==PS_OK)popup(job==MENU_SAVE?"SAVE":"LOAD",1000);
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
