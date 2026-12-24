// What all new pages share: the top line, the relay mark and the way from page to page
#include "ui.h"
#define WORD(t) (word_text+word_at[lang][t])
typedef struct{field clock,date;u32 tim;u8 lang,wifi,blue,sound,pill,page;}top_t;       // what is on the panel
static u32 scaled(float v,float k){return v>0?(u32)(v*k+.5f):0;}
static void bar(int x,int y0,int y1,u32 c){fill(x,y0+1,x+3,y1-1,c);c=mix(C_BG,c,16);fill(x,y0,x+3,y0+1,c);fill(x,y1-1,x+3,y1,c);}
static void clock(top_t*h,int lang,int page,int all){
  u8 b[16],*p=b;int ok=TIME_OK==3||TIME_OK==4;
  if(ok){p=put_int(p,CAL[3],2,0);*p++=':';put_int(p,CAL[4],2,0);}else{b[0]=b[1]=b[3]=b[4]='-';b[2]=':';b[5]=0;}
  show(&h->clock,F_BOLD,10,16,LEFT,b,C_TEXT,C_BG,all&1);
  if(page>1){static const u8 w[3]={T_ENERGY,T_SMART,T_TIMER};if(all)h->date.end=text(F_BOLD,57,16,LEFT,WORD(w[page-2]),C_TEAL,C_BG);return;}
  p=b;
  if(ok){u32 d=CAL[6]-1;if(d<7)for(const u8*w=WORD(T_MON+d);*w;)*p++=*w++;*p++=' ';p=put_int(p,CAL[2],2,0);*p++='.';p=put_int(p,CAL[1],2,0);}
  *p=0;show(&h->date,F_TXT,57,16,LEFT,b,C_GRAY,C_BG,all);
}
static void pill(top_t*h,int lang,int x,int all){
  static const u16 fg[4]={C_YELLOW,C_GREEN,C_RED,C_TEAL},bg[4]={C_YELLOW_BG,C_GREEN_BG,C_RED_BG,C_TEAL_BG};
  int m=ALWAYS==1?3:MODE;if(m>3)m=0;
  if(!all&&m==h->pill)return;h->pill=m;
  static const u8 t[4]={T_AUTO,T_ON,T_OFF,T_ON};
  pic(I_CAPL,x,212,bg[m],C_BG);pic(I_CAPR,x+68,212,bg[m],C_BG);fill(x+12,212,x+68,235,bg[m]);
  pic(I_LED,x+8,219,fg[m],bg[m]);text(F_PILL,x+46,228,CENTER,WORD(t[m]),fg[m],bg[m]);
}
static void source(void){HAVE_TIME=HAVE_TIME2=TIME_OK==3||TIME_OK==4;}
// all: 1 everything, 2 the panel shows another new page, so the clock and the marks on the right are there already
static void top(top_t*h,int lang,int page,int all){
  int i;u32 t=CAL[4]|CAL[3]<<8|CAL[2]<<16|(CAL[1]^TIME_OK<<4)<<24;
  if(all){
    if(all==1)fill(0,0,320,24,C_BG);else{fill(56,0,262,24,C_BG);}
    for(int x=212,k=1;k<5;k++){if(k==page){pic(I_DASH,x,8,C_TEAL,C_BG);x+=17;}else{pic(I_DOT,x,9,C_DIM,C_BG);x+=11;}}
  }
  if(all||t!=h->tim){h->tim=t;clock(h,lang,page,all);}
  i=WIFI==3||WIFI==4;if(all==1||i!=h->wifi){h->wifi=i;pic(I_WIFI,279,4,i?C_TEAL:C_DIM,C_BG);}
  i=BT_SET==1;if(all==1||i!=h->blue){h->blue=i;pic(I_BLUE,264,4,i?C_TEAL:C_DIM,C_BG);}                   // the colours of Wi-Fi
  i=SOUND==1;if(all==1||i!=h->sound){h->sound=i;pic(i?I_SOUND:I_MUTE,300,5,i?C_GRAY:C_DIM,C_BG);}
}
