// ATORCH S1BW v1.1.0: all screens are new, Ukrainian and English. The firmware keeps measuring, protection, timers, Wi-Fi module and settings.
#include "common.h"
#include "home.h"

#include "energy.h"
#include "ble.h"
#include "link.h"
#include "bt.h"
#include "logic.h"
#include "dials.h"
#include "shot.h"
#include "ctrl.h"
#include "pair.h"
#include "menu.h"
#include "alarm.h"
typedef struct{top_t t;union{home_t h;energy_t e;smart_t s;timer_t c;}u;u8 sig,off;}screen_t;
static void __attribute__((noinline)) draw(screen_t*s,int v,int all){
  int lang=LANG==1,sig=running()?PAGE|PHASE<<4:SEL_S|SEL_T<<4|128;
  if(lang!=s->t.lang||s->off!=cap->off)all=1;
  s->off=cap->off;
  if(v>=V_SMART&&sig!=s->sig&&!all)all=2;
  s->t.lang=lang;s->sig=sig;
  top(&s->t,lang,v,all);
  if(all)fill(0,24,320,240,C_BG);
  int x=all!=0;
  if(v==V_HOME)home_draw(&s->u.h,lang,x);else if(v==V_ENERGY)energy_draw(&s->u.e,lang,x);else if(v==V_SMART)smart_draw(&s->u.s,lang,x);else timer_draw(&s->u.c,lang,x);
  pill(&s->t,lang,v==V_ENERGY?192:4,x);
}
static void shot_view(void*p){screen_t s;s.t.lang=9;draw(&s,*(u8*)p,1);}
static int __attribute__((noinline)) show_view(u8*view){    // until something else has to be shown
  screen_t s;int all=1,ev;s.t.lang=9;
  for(;;){
    draw(&s,*view,all);all=0;
    ev=pass(view);if(cap->req&&!ev){u8 now=*view;ev=shot(shot_view,&now,view);}if(ev==EV_VIEW){all=2;continue;}if(ev)return ev;
    u8 k=KEY;int v=*view;if(!k){os_delay(2);continue;}
    KEY=0;
    if(k==1||k==5){*view=v=k==1?v%4+1:v==1?4:v-1;if(!running())PAGE=page_of(v);settings_save(1);report_view(v);all=2;}
    else if(k==2)return EV_SLEEP;
    else if(k==4)return EV_MENU;
    else if(k==6&&ALWAYS!=1){
      COUNTDOWN=0;
      if(v<V_SMART)stop(!RELAY);else if(running()&&PAGE==page_of(v))stop(0);              // as in the factory firmware: from auto to off
      else start(page_of(v));
    }else if(k==3&&v!=V_HOME){ev=edit(v==V_ENERGY?S_TAR:v==V_SMART?S_SMART:S_TIMER,0,view);if(ev)return ev;all=1;}
  }
}
void ui(void){                                              // the main loop of the device, never returns
  shot_off();two_zones();
  sane();energy_back();
  if(PAGE<1||PAGE>8)PAGE=1;
  if(PAGE<3&&!MODE)MODE=1;
  if(TIMED){set_timed(0);if(POWER_ON==2&&MODE==1)MODE=2;settings_save(1);}       // the countdown is lost: the relay stays off
  if(running())RESTART=1;                                   // after a power cut the timer begins again, not from zero
  u8 view=view_of(PAGE);choose(PAGE);
  for(int ev=first_check();;){
    if(ev==EV_ALARM)ev=alarm();
    else if(ev==EV_WARN)ev=warning(&view);
    else if(ev==EV_SLEEP)ev=standby(&view);
    else if(ev==EV_MENU||ev==EV_PROTECT)ev=menu(ev==EV_MENU?-1:S_PROT,&view);
    else ev=show_view(&view);
  }
}
