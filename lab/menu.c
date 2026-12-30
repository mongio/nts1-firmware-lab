#include "menu.h"
#define NONE 0xffu
#define DOUBLE_US 350000u
#define SHORT_US 250000u
void menu_init(mk1_menu*m){m->press_at=m->last_at=0;m->pressed=m->last_key=NONE;m->click=m->mode=m->slot=m->swallow=m->job=m->job_slot=0;}
static void reset_click(mk1_menu*m){m->click=0;m->last_key=NONE;m->pressed=NONE;}
int menu_key(mk1_menu*m,unsigned k,int down,uint32_t now){
 if(k>7)return 0;
 uint8_t bit=(uint8_t)(1u<<k);
 if(!down&&(m->swallow&bit)){
  m->swallow&=(uint8_t)~bit;
  if(m->pressed==k && (m->mode==MENU_SAVE||m->mode==MENU_LOAD)){
   m->job=m->mode;m->job_slot=m->slot;m->mode=MENU_BUSY;m->pressed=NONE;
  }
  return 1;
 }
 if(m->mode!=MENU_OFF){
  if(down){m->swallow|=bit;
   if(m->mode==MENU_BUSY)return 1;
   if((m->mode==MENU_LOAD&&k==SW_OSC)||(m->mode==MENU_SAVE&&k==SW_FILTER)){m->pressed=(uint8_t)k;}
   else if(k==SW_EG||k==SW_OSC||k==SW_FILTER){m->mode=MENU_OFF;reset_click(m);}
  }
  return 1;
 }
 if(k!=SW_OSC&&k!=SW_FILTER){reset_click(m);return 0;}
 if(down){
  if(m->pressed!=NONE){reset_click(m);return 0;}
  m->pressed=(uint8_t)k;m->press_at=now;return 0;
 }
 if(m->pressed!=k){reset_click(m);return 0;}
 m->pressed=NONE;
 if(now-m->press_at>SHORT_US){reset_click(m);return 0;}
 if(m->click&&m->last_key==k&&now-m->last_at<=DOUBLE_US){
  m->mode=k==SW_OSC?MENU_LOAD:MENU_SAVE;
  reset_click(m);
  /* Release must still reach stock so its pressed-mask is not latched. */
  return 0;
 }
 m->last_key=(uint8_t)k;m->last_at=now;m->click=1;return 0;
}
int menu_type(mk1_menu*m,int delta){
 if(m->mode==MENU_OFF){reset_click(m);return 0;}
 if(m->mode==MENU_BUSY||m->pressed!=NONE)return 1;
 if(delta>32)delta=32;
 if(delta< -32)delta=-32;
 int v=(int)m->slot+delta;
 if(v<0)v=0;
 if(v>31)v=31;
 m->slot=(uint8_t)v;return 1;
}
int menu_other(mk1_menu*m){if(m->mode==MENU_OFF){reset_click(m);return 0;}return 1;}
void menu_done(mk1_menu*m){m->job=0;m->mode=MENU_OFF;reset_click(m);}
void menu_text(const mk1_menu*m,char out[5]){
 unsigned s=m->slot+1;out[0]=m->mode==MENU_SAVE?'S':'L';out[1]='P';out[2]=(char)('0'+s/10);out[3]=(char)('0'+s%10);out[4]=0;
}
