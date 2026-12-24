// The screen after the protection, the smart power off or a timer has switched the relay off; standby; the first screen
#define R_BG RGB(26,0,8)
#define R_TRACK RGB(66,16,24)
#define R_PILL RGB(82,16,28)
#define R_GRAY RGB(214,168,172)
static const ring red_ring={CX,132,1325,1106,A0,A1,R_TRACK,C_RED,R_BG,1};
static const ring teal_ring={CX,132,1325,1106,A0,A1,C_TRACK,C_TEAL,C_BG,1};
typedef struct{int n,lim,cut,was,sel,back,bad,nom;float at;count_t c;field now[2],un[2];}alarm_t;
static void __attribute__((noinline)) paint_alarm(alarm_t*h,int all){
  static const u8 head[8]={T_ALV,T_ALA,T_ALW,T_SMART,T_ALT,T_ALT,T_SMART,T_ALL};
  int n=h->n,lim=h->lim,cut=h->cut,was=h->was,sel=h->sel,back=h->back,lang=LANG==1;float at=h->at;field*now=h->now,*un=h->un;
  u32 bg=lim?R_BG:C_BG,gray=lim?R_GRAY:C_GRAY,main=lim?C_RED:C_TEAL;const ring*r=lim?&red_ring:&teal_ring;
  if(all){
      fill(0,34,320,240,bg);fill(0,0,320,34,main);
      pic(lim?I_WARN:I_BOLT,lim?10:15,lim?6:9,lim?C_TEXT:C_BG,main);text(F_HEAD,43,24,LEFT,WORD(h->nom?T_ALN:head[n]),lim?C_TEXT:C_BG,main);
      if(!back){ring_part(r,A1,CX-84,48,CX+84,189);pic(I_BOLT2,CX-19,97,lim?R_TRACK:C_TRACK,bg);}
      int volt=n==0||n==7,unit=volt?T_V:n==1?T_A:T_W;u8 b[12];float l=n==0?MAXV:n==7?MINV:n==1?MAXA:MAXW;
      int rows2=lim||n==3||n==6;
      for(int i=0;i<2&&rows2;i++){
        int y=48+59*i;u32 col=i?C_ORANGE:main;bar(192,y,y+44,col);
        if(h->nom&&i){text(F_TXT,203,y+11,LEFT,WORD(T_ACC),gray,bg);text(F_BOLD,203,y+36,LEFT,WORD(cap->off?T_ACC+1:T_GOES),cap->off?C_YELLOW:C_TEXT,bg);continue;}
        int w=lim?i?T_LIM:volt?T_VOLT:n==1?T_CURR:T_POWER:i?T_LONGER:T_POWER;text(F_TXT,203,y+11,LEFT,WORD(w),gray,bg);
        if(lim){float v=i?l:volt?VOLTS:at;if(volt)put_int(b,scaled(v,10),1,1);else if(n==1)put_int(b,scaled(v,100),1,2);else put_int(b,scaled(v,1),1,0);value(&now[i],&un[i],203,y+42,i||!volt?b:OR_DASH(b),WORD(unit),C_TEXT,col,bg,1);}
        else if(!i){b[0]=n==6?'>':'<';b[1]=' ';put_int(b+2,n==6?B_WATTS:A_WATTS,1,0);value(&now[0],&un[0],203,y+42,b,WORD(T_W),C_TEXT,col,bg,1);}
        else{put_int(b,n==6?B_HOURS:A_MIN,1,0);value(&now[1],&un[1],203,y+42,b,WORD(n==6?T_HOUR:T_MIN),C_TEXT,col,bg,1);}
      }
      if(!rows2){int t=sel>4&&sel<9?sel-5:0;clock_text(b,t,t==3);bar(192,48,92,main);text(F_TXT,203,59,LEFT,WORD(T_TM5+t),gray,bg);value(&now[0],&un[0],203,90,b,WORD(T_HOUR),C_TEXT,main,bg,1);}
      const u8*s=WORD(RELAY?T_RON:T_ROFF);u32 pb=RELAY?C_GREEN_BG:lim?R_PILL:C_RED_BG;box(192,168,314,196,pb,bg);text(F_PILL,253,187,CENTER,s,RELAY?C_GREEN:C_TEXT,pb);
      int x=-4;if(!h->bad)x=keycap(8,229,k_m,WORD(lim&&cut&&was!=3?T_AON:T_CLOSE),gray,lim?R_PILL:C_TRACK,C_TEXT,bg);      // M does nothing while the voltage is bad
      if(lim&&cut&&was!=3)keycap(x+12,229,k_minus,WORD(T_KEEP),gray,R_PILL,C_TEXT,bg);
  }
  if(back)count_draw(&h->c,r,lang,T_BACKIN,RECOVER_S,RECOVER*60,C_TEXT,C_RED,all);
  if(lim&&(n==0||n==7)&&!all){u8 b[10];put_int(b,scaled(VOLTS,10),1,1);value(&now[0],&un[0],203,90,OR_DASH(b),WORD(T_V),C_TEXT,C_RED,bg,0);}
}
static void shot_alarm(void*p){alarm_t h,*q=p;h.n=q->n;h.lim=q->lim;h.cut=q->cut;h.was=q->was;h.sel=q->sel;h.back=q->back;h.bad=q->bad;h.nom=q->nom;h.at=q->at;paint_alarm(&h,1);}
// After the protection the relay comes back with M or by itself when the time is over, and only while the voltage is within the limits.
// Long "-" and long M (the settings of the protection) leave it off, "always on" from the module does not count here.
static void set_left(u32 s){LEFT_H=s/3600;LEFT_M=s/60%60;LEFT_S=W32(0x4764)=s%60;}       // 0x4764: the seconds the firmware counts with
static int __attribute__((noinline)) alarm(void){
  int n=PAGE-0x50,lim=n<3||n==7,prot=PROTECT==1,cut=lim?prot:ALWAYS!=1,was=ALARM_MODE,all=1,passes=0,k,sel=ALARM_PAGE,why=REASON;
  // the time of a timer goes on: one that had to switch the relay off and ended meanwhile leaves it off, as if it had been off before
  u32 gone=0,left=was==1&&(sel==5||sel==6||sel==8)?left_s():0,end=was==2?COUNTDOWN:sel==5||(sel==8&&PHASE==1)?left:0;u8 sec1=SECONDS;
  alarm_t h;h.back=h.bad=0;u32 sec=0,raw=0,off=cap->off;h.nom=n==7&&(cap->off||METER_SILENT);if(h.nom)why=REASON=11;h.n=n;h.lim=lim;h.cut=cut;h.was=was;h.sel=sel;h.at=n==1?AMPS:WATTS;
  KEY=0;STATUS_ARG=0;RECOVER_S=RECOVER*60;SAFE->go=0;
  if(cut){if(lim)ALWAYS=0;RELAY=0;relay_pin_off();MODE=2;}
  if(cut&&lim)settings_save(1);                           // at once: if the mains goes now, the relay must not come back on
  dp_enum(112,ALWAYS==1);dp_bool(1,RELAY);report_mode();dp_enum(132,REASON);
  for(;;){
    if(PAGE==0xEE){PAGE=0x50+n;all=1;}
    if(cap->req&&!all)shot(shot_alarm,&h,0);
    if(SECONDS!=sec1){sec1=SECONDS;gone++;}
    if(lim&&cut&&end&&gone>=end&&was!=3){was=h.was=3;all=1;COUNTDOWN=0;dp_value(9,0);}
    int back=lim&&cut&&was!=3&&RECOVER,bad=lim&&cut&&was!=3&&bad_voltage();if(all||back!=h.back||bad!=h.bad||off!=cap->off||RECOVER_S!=sec||W32(0x948)!=raw){if(back!=h.back||bad!=h.bad||off!=cap->off)all=1;off=cap->off;h.back=back;h.bad=bad;sec=RECOVER_S;raw=W32(0x948);paint_alarm(&h,all);}
    all=0;
    if(passes<600&&(passes%120==0||passes%120==30))beep(10);
    u32 before=RECOVER_S;
    os_delay(1);backlight(BRIGHT);measure();
    if(++passes>7500){passes=600;dp_enum(132,REASON);}
    if(lim&&RECOVER_S!=before)dp_value(142,RECOVER_S);
    k=KEY;KEY=0;
    if(lim&&cut){
      if(ALWAYS==1){ALWAYS=0;dp_enum(112,0);}
      if(MODE!=2){MODE=2;report_mode();}                   // the countdown of the module has ended
      if(k!=4&&k!=6&&was!=3&&bad_voltage()){if(k==0xEE){REASON=why;dp_enum(132,why);}continue;}
    }
    if(lim&&RECOVER&&!RECOVER_S)break;                        // the time is over
    if(k==3||k==4||k==0xEE||(k==6&&lim&&cut)||(k&&!lim))break;
  }
  PAGE=sel<1||sel>8?1:sel;
  if(lim&&cut&&was==1&&left){left=left>gone?left-gone:1;set_left(left);}
  if(lim&&cut){if(k==6||k==4){MODE=2;if(COUNTDOWN){COUNTDOWN=0;dp_value(9,0);}}else if(was==4){ALWAYS=1;MODE=1;}else MODE=was?was-1:2;}
  if(h.nom&&(PAGE==3||PAGE==4))RESTART=1;
  dp_enum(112,ALWAYS==1);report_mode();STATUS_ARG=1;H(0x46CE)=0;H(0x4698)=0;dp_enum(132,0);SLEEP_LEFT=SLEEP_S;
  return lim&&k==4?EV_PROTECT:0;
}
typedef struct{field o[4];u32 raw[4];}digits_t;
static void __attribute__((noinline)) paint_digits(digits_t*h,int all){
  static const u32 col[4]={C_TEAL,C_YELLOW,C_GREEN,C_ORANGE};static const u8 unit[4]={T_W,T_V,T_A,T_KWH};static const u16 from[4]={0x950,0x948,0x94C,0x954};int lang=LANG==1;
  if(all)fill(0,0,320,240,0);
  for(int i=0;i<4;i++)if(all||W32(from[i])!=h->raw[i]){
    u8 b[12];h->raw[i]=W32(from[i]);float f=FL(from[i]);
    if(i==0)watts(b,f);else if(i==1)put_int(b,scaled(f,10),1,1);else number(b,f);
    show(&h->o[i],F_HUGE,225,52+60*i,RIGHT,i<3?OR_DASH(b):b,col[i],0,all);
    if(all){text(F_UNIT,238,52+60*i,LEFT,WORD(unit[i]),col[i],0);if(i)fill(6,60*i-1,314,60*i,C_LINE);}
  }
}
// the clock: hours and minutes, the date in words, the power
typedef struct{field t,d,p,u;u32 tim,raw;}clock_t_;
static void __attribute__((noinline)) paint_clock(clock_t_*h,int all){
  int lang=LANG==1,ok=TIME_OK==3||TIME_OK==4;u8 b[28],*p=b;u32 t=ok?CAL[4]|CAL[3]<<8|CAL[2]<<16|CAL[1]<<24:~0u;
  if(all||(t==~0u)!=(h->tim==~0u)){fill(0,0,320,240,0);fill(60,190,260,191,C_LINE);h->tim=~t;all=1;}
  if(t!=h->tim){
    h->tim=t;
    if(ok){
      p=put_int(p,CAL[3],2,0);*p++=':';p=put_int(p,CAL[4],2,0);*p=0;show(&h->t,F_CLOCK,160,100,CENTER,b,C_TEXT,0,all);
      u32 d=CAL[6]-1,m=CAL[1]-1;p=b;if(d<7){p=add(p,WORD(T_D1+d));*p++=',';*p++=' ';}
      p=put_int(p,CAL[2],1,0);*p++=' ';if(m<12)p=add(p,WORD(T_M1+m));*p=0;show(&h->d,F_HEAD,160,158,CENTER,b,C_TEAL,0,all);
    }else for(int i=0;i<4;i++)fill(62+46*i+(i>1?18:0),68,62+36+46*i+(i>1?18:0),76,C_DIM);
  }
  if(all||W32(0x950)!=h->raw){h->raw=W32(0x950);watts(b,WATTS);show(&h->p,F_VAL,168,223,RIGHT,OR_DASH(b),C_GRAY,0,all);if(all)text(F_UNIT,177,223,LEFT,WORD(T_W),C_GRAY,0);}
}
typedef union{digits_t d;clock_t_ c;}still_t;
static void paint_still(still_t*h,int style,int all){if(style==1)paint_digits(&h->d,all);else if(style==3)paint_clock(&h->c,all);else if(all)fill(0,0,320,240,0);}
static void shot_digits(void*p){still_t h;paint_still(&h,*(int*)p,1);}
static int __attribute__((noinline)) standby(u8*view){                                // any key or a command from the module wakes it up
  still_t h;int digits=SLEEP_STYLE,ev,lit=digits==1||digits==3;
  if(!lit)backlight(0);paint_still(&h,digits,1);if(lit)backlight(SLEEP_LIGHT?SLEEP_LIGHT:1);
  SLEEP_LEFT=255;KEY=0;
  u32 off=cap->off;
  for(;;){
    if(lit){paint_still(&h,digits,off!=cap->off);off=cap->off;}
    ev=pass(view);if(cap->req&&!ev)ev=shot(shot_digits,&digits,view);
    if(ev||KEY||SLEEP_LEFT<100)break;                       // a key may come at any moment, also in the pause below, so it is never cleared here
    SLEEP_LEFT=255;
    os_delay(2);
  }
  backlight(BRIGHT);SLEEP_LEFT=SLEEP_S;KEY=0;
  return ev==EV_ALARM||ev==EV_WARN?ev:0;
}
void __attribute__((noinline)) splash(void){                                          // in place of the factory picture; the module is already served
  static const ring r={160,104,1064,920,A0,A1,C_TRACK,C_TEAL,C_BG,1};static const u8 s1[]={'S','1','B','W',0};int lang=LANG==1,a=A0;
  shot_off();orient();fill(0,0,320,240,C_BG);ring_part(&r,a,90,34,230,160);pic(I_BOLT2,141,70,C_YELLOW,C_BG);
  text(F_NAME,160,198,CENTER,WORD(T_NAME),C_TEXT,C_BG);text(F_TXT,160,218,CENTER,s1,C_GRAY,C_BG);
  for(int i=1;i<=100;i++){parse_module();if(!(i&1)){int b=A0+(A1-A0)*i/100;ring_move(&r,a,b);a=b;}os_delay(1);}
  KEY=0;
}
// The same screen while the protection is off: the firmware goes on under it, with the timers. It closes by itself or with any key.
static int __attribute__((noinline)) warning(u8*view){
  static const u8 page[12]={0,0,1,2,0,0,0,0,0,0,7,7};
  alarm_t h;u32 code=0,raw=0;int relay=0,off=0,passes=0,ev;KEY=0;
  for(;;){
    int all=code!=cap->warn||relay!=RELAY||off!=(int)cap->off;
    if(all){code=cap->warn;if(code<1||code>11)return 0;relay=RELAY;off=cap->off;h.n=page[code];h.lim=1;h.cut=h.back=h.bad=0;h.was=3;h.sel=1;h.nom=code==11;h.at=code==2?AMPS:WATTS;}
    if(all||raw!=W32(0x948)){raw=W32(0x948);paint_alarm(&h,all);}
    if(passes<300&&(passes%60==0||passes%60==15))beep(10);
    passes++;SLEEP_LEFT=SLEEP_S;
    cap->seen=1;ev=pass(view);if(cap->req&&!ev)ev=shot(shot_alarm,&h,view);
    if(ev==EV_REDRAW)code=0;else if(ev)return ev;          // anything else is closed for, also another page from the module
    if(!cap->warn)return 0;
    if(KEY){ev=KEY==4?EV_PROTECT:0;KEY=0;return ev;}
    os_delay(2);
  }
}
// After the mains has come back the relay waits until the voltage is measured and is good. If it is not, the alarm begins with the relay still off.
static int __attribute__((noinline)) first_check(void){
  int m=MODE,a=ALWAYS,p=PAGE,good=0;if(PROTECT!=1||(m==2&&a!=1))return 0;
  MODE=2;ALWAYS=0;
  for(int i=0;i<150&&good<10;i++){measure();os_delay(1);good=bad_voltage()?0:good+1;}
  if(good>=10){MODE=m;ALWAYS=a;return 0;}
  int high=VOLTS>=MAXV;ALARM_PAGE=p;ALARM_MODE=a==1?4:m+1;REASON=high?1:10;PAGE=high?0x50:0x57;
  if(m==0&&(p==5||p==6||p==8)){set_left(total(p));RESTART=0;}
  return EV_ALARM;
}
