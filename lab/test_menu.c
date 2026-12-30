#include "menu.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
static void click(mk1_menu*m,unsigned k,uint32_t t){assert(!menu_key(m,k,1,t*1000u));assert(!menu_key(m,k,0,(t+60)*1000u));}
int main(void){
 mk1_menu m;menu_init(&m);click(&m,SW_OSC,100);click(&m,SW_OSC,300);assert(m.mode==MENU_LOAD);char out[5];menu_text(&m,out);assert(!strcmp(out,"LP01"));
 assert(menu_type(&m,31));menu_text(&m,out);assert(!strcmp(out,"LP32"));
 assert(menu_key(&m,SW_OSC,1,1000000u));assert(!m.job);assert(menu_key(&m,SW_OSC,0,1050000u));assert(m.mode==MENU_BUSY&&m.job==MENU_LOAD&&m.job_slot==31);menu_done(&m);assert(m.mode==MENU_OFF);
 click(&m,SW_FILTER,1500);click(&m,SW_FILTER,1700);assert(m.mode==MENU_SAVE);menu_text(&m,out);assert(!strcmp(out,"SP32"));
 assert(menu_key(&m,SW_EG,1,2000000u));assert(menu_key(&m,SW_EG,0,2060000u));assert(m.mode==MENU_OFF&&m.job==0);
 click(&m,SW_OSC,2500);assert(!menu_type(&m,1));click(&m,SW_OSC,2700);assert(m.mode==MENU_OFF);
 assert(!menu_key(&m,SW_OSC,1,3000000u));assert(!menu_key(&m,SW_OSC,0,3300000u));click(&m,SW_OSC,3400);assert(m.mode==MENU_OFF);
 click(&m,SW_FILTER,4000);click(&m,SW_FILTER,4500);assert(m.mode==MENU_OFF);
 menu_init(&m);assert(!menu_key(&m,SW_OSC,1,UINT32_MAX-150000u));assert(!menu_key(&m,SW_OSC,0,UINT32_MAX-90000u));assert(!menu_key(&m,SW_OSC,1,30000u));assert(!menu_key(&m,SW_OSC,0,90000u));assert(m.mode==MENU_LOAD);
 puts("PASS menu: LP/SP double click, 32 slots, confirm, cancel, busy, normal knob/long press, timer wrap");
}
