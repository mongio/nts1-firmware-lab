#ifndef NTS1_MENU_H
#define NTS1_MENU_H
#include <stdint.h>
enum { MENU_OFF=0,MENU_LOAD=1,MENU_SAVE=2,MENU_BUSY=3 };
enum { SW_OSC=0,SW_FILTER=1,SW_EG=2 };
typedef struct{
 uint32_t press_at,last_at;
 uint8_t pressed,click,last_key,mode,slot,swallow,job,job_slot;
} mk1_menu;
/* All events occur in the foreground panel task, using monotonic microseconds.
 * Return 1 to swallow stock event. Draw/flash are separate foreground actions. */
void menu_init(mk1_menu*);
int menu_key(mk1_menu*,unsigned key,int down,uint32_t now);
int menu_type(mk1_menu*,int delta);
int menu_other(mk1_menu*);
void menu_done(mk1_menu*);
void menu_text(const mk1_menu*,char out[5]);
#endif
