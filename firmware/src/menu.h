// Settings: the list of six groups and the lists themselves; prices, smart power off and timers are the same kind of list.
// In a list: "-" "+" change the value, held down they change it fast, M goes to the next row, long M saves and leaves.
#define ROW_Y(i) (25+(i)*32)
enum{S_DISP,S_PROT,S_REL,S_TAR,S_LINK,S_DEV,S_SMART,S_TIMER};
enum{I_LANG,I_BRIGHT,I_SND,I_FLIP,I_SLEEP,I_SLT,I_SLB, I_PROT,I_MAXV,I_MINV,I_MAXA,I_MAXW,I_DELAY,I_RECOV, I_RMODE,I_PWRON,
  I_TARIFF,I_PRICE,I_LIM1,I_PR1,I_LIM2,I_PR2,I_PR3,I_DAY,I_DAYP,I_NIGHT,I_NIGHTP,I_ZERO, I_WF,I_BT,I_PAIR,I_FORGET,I_WRST, I_TEMP,I_CALV,I_CALA,I_CALW,I_DEF,I_VER,
  I_COND,I_WATTS,I_FOR, I_TYPE,I_T1,I_T2};
static const u8 row_word[]={T_LANG,T_BRIGHT,T_SND,T_FLIP,T_SLEEP,T_SLT,T_SLB, T_MPROT,T_MAXV,T_MINV,T_MAXA,T_MAXW,T_DELAY,T_RECOV, T_RMODE,T_PWRON,
  T_TARIFF,T_PRICE,T_LIM1,T_PR1,T_LIM2,T_PR2,T_PR3,T_DAY,T_DAYP,T_NIGHT,T_NIGHTP,T_ZERO, T_WIFI,T_BT,T_PAIR,T_FORGET,T_WRST, T_TEMP,T_CALV,T_CALA,T_CALW,T_DEF,T_VER,
  T_COND,T_POWER,T_LONGER, T_RMODE,T_TIME,T_TIME};
static int rows(int scr,u8*it){
  static const u8 a[]={I_LANG,I_BRIGHT,I_SND,I_FLIP,I_SLEEP,I_SLT,I_SLB,255, I_PROT,I_MAXV,I_MINV,I_MAXA,I_MAXW,I_DELAY,I_RECOV,255, I_RMODE,I_PWRON,255, I_TARIFF,I_PRICE,I_ZERO,255, I_WF,I_BT,I_PAIR,I_FORGET,I_WRST,255,
    I_TEMP,I_CALV,I_CALA,I_CALW,I_DEF,I_VER,255, I_COND,I_WATTS,I_FOR,255, I_TYPE,I_T1,255, I_TARIFF,I_LIM1,I_PR1,I_LIM2,I_PR2,I_PR3,I_ZERO,255, I_TARIFF,I_DAY,I_DAYP,I_NIGHT,I_NIGHTP,I_ZERO,255, I_TYPE,I_T1,I_T2,255};
  const u8*p=a;int n=0;
  if(scr==S_TAR&&TARIFF)scr=TARIFF==1?8:9;else if(scr==S_TIMER&&SEL_T>6)scr=10;
  while(scr)if(*p++==255)scr--;
  while(p[n]!=255){it[n]=p[n];n++;}
  return n;
}
static volatile float*row_price(int i){                    // 0: the row is not a price
  switch(i){case I_PRICE:case I_PR1:return &PRICE;case I_PR2:return &FL(0x99C);case I_PR3:return &FL(0x9A0);case I_DAYP:return &DAY_PRICE;case I_NIGHTP:return &NIGHT_PRICE;}
  return 0;
}
static int row_label(int i){
  if(i==I_T1&&SEL_T>6)return SEL_T==7?T_TON2:T_ONIN;
  if(i==I_T2)return SEL_T==7?T_TOFF2:T_WORK2;
  return row_word[i];
}
static int is_action(int i){return i==I_ZERO||i==I_WRST||i==I_DEF||i==I_PAIR||i==I_FORGET;}
static int is_info(int i){return i==I_TEMP||i==I_VER;}
static void __attribute__((noinline)) row_value(u8*p,int i,int lang,int on,int armed){
  volatile float*f=row_price(i);int unit=0,w=0,v=0,dec=0;
  #define NUM(x,d,u) (v=(x),dec=(d),unit=(u))
  if(on&&!is_action(i)&&!is_info(i)){*p++=0x96;*p++=' ';*p++=' ';}else on=0;
  if(f)NUM(scaled(*f,100),2,T_UAH);
  else switch(i){
    case I_LANG:w=T_LANGV;break;
    case I_BRIGHT:NUM(BRIGHT,0,0);break;
    case I_SND:w=SOUND==1?T_YES:T_NO;break;
    case I_FLIP:p=put_int(p,FLIP?180:0,1,0);*p++=0xB0;break;
    case I_SLEEP:w=T_SL0+(SLEEP_STYLE<4?SLEEP_STYLE:2);break;
    case I_SLT:if(SLEEP_S)NUM(SLEEP_S,0,T_SEC);else w=T_NEVER;break;
    case I_SLB:NUM(SLEEP_LIGHT,0,0);break;
    case I_PROT:w=armed==1?T_SURE:PROTECT==1?T_YES:T_NO;break;
    case I_MAXV:case I_MINV:v=scaled(i==I_MAXV?MAXV:MINV,10);if(v%10)NUM(v,1,T_V);else NUM(v/10,0,T_V);break;
    case I_MAXA:NUM(scaled(MAXA,10),1,T_A);break;
    case I_MAXW:NUM(scaled(MAXW,1),0,T_W);break;
    case I_DELAY:NUM(scaled(DELAY,10),1,T_SEC);break;
    case I_RECOV:if(RECOVER)NUM(RECOVER,0,T_MIN);else w=T_MANUAL;break;
    case I_RMODE:w=ALWAYS==1?T_RM1:T_RM0;break;
    case I_PWRON:w=POWER_ON==0?T_YES:POWER_ON==1?T_NO:T_ASWAS;break;
    case I_TARIFF:w=T_TAR0+(TARIFF<3?TARIFF:0);break;
    case I_LIM1:NUM(TIER1,0,T_KWH);break;
    case I_LIM2:NUM(TIER2,0,T_KWH);break;
    case I_DAY:case I_NIGHT:p=put_int(p,i==I_DAY?HOURS(0):HOURS(3),2,0);*p++=':';*p++='0';*p++='0';break;
    case I_PAIR:w=T_PRESS;break;
    case I_FORGET:if(armed!=2&&!phone_known()){w=T_NOPHONE;break;}
    case I_ZERO:case I_WRST:case I_DEF:w=armed==2?T_DONE:armed?T_SURE:T_PRESS;break;
    case I_WF:w=WIFI_OFF?T_NO:WIFI==4?T_WF2:WIFI==3?T_WF1:T_WF0;break;
    case I_BT:w=BT_SET!=1?T_NO:SAFE->link==L_IN?T_WF2:T_YES;break;
    case I_TEMP:{unsigned mv=DTEMP_MV;if(mv)p=put_int(p,mv,1,0);else{*p++='-';*p++='-';}*p++=' ';*p++='m';*p++='V';}break;
    case I_CALV:NUM(scaled(VOLTS,10),1,T_V);break;
    case I_CALA:NUM(scaled(AMPS,1000),3,T_A);break;
    case I_CALW:NUM(scaled(WATTS,10),1,T_W);break;
    case I_VER:{p=add(p,version);break;}
    case I_COND:w=SEL_S==4?T_SB:T_SA;break;
    case I_WATTS:NUM(SEL_S==4?B_WATTS:A_WATTS,0,T_W);break;
    case I_FOR:if(SEL_S==4)NUM(B_HOURS,0,T_HOUR);else NUM(A_MIN,0,T_MIN);break;
    case I_TYPE:w=T_TM5+SEL_T-5;break;
    case I_T1:case I_T2:p=clock_text(p,SEL_T-5,i-I_T1);break;
  }
  if(w)p=add(p,WORD(w));else if(v||unit||i==I_BRIGHT||i==I_SLB)p=put_int(p,v,1,dec);
  if(unit){*p++=' ';p=add(p,WORD(unit));}
  if(on){*p++=' ';*p++=' ';*p++='+';}
  *p=0;
}
static int clamp(int v,int a,int b){return v<a?a:v>b?b:v;}
static void limit_to(volatile float*f,int k,int d,int a,int b){int v=scaled(*f,k);if(v%(d<0?-d:d))v=v/(d<0?-d:d)*(d<0?-d:d)+(d>0?0:-d);*f=(float)clamp(v+d,a,b)/k;}
enum{R_ROW,R_LIST,R_SCREEN};
static int __attribute__((noinline)) row_change(int i,int d,int fast){                // what has to be drawn again
  volatile float*f=row_price(i);int k=fast?10:1;
  if(f){*f=(float)clamp(scaled(*f,100)+d*k,0,99999)/100;if(i==I_NIGHTP)FL(PERIOD_AT(2))=*f;return R_ROW;}
  #define STEP(x,by,a,b) x=clamp((x)+d*(by),a,b)
  switch(i){
    case I_LANG:if(!fast)LANG=LANG!=1;return R_SCREEN;
    case I_BRIGHT:STEP(BRIGHT,1,1,9);backlight(BRIGHT);break;
    case I_SND:if(!fast)SOUND=SOUND!=1;break;
    case I_FLIP:if(!fast){FLIP=!FLIP;orient();}return R_SCREEN;
    case I_SLEEP:if(!fast){int v=SLEEP_STYLE+d;SLEEP_STYLE=v<0?3:v>3?0:v;}break;
    case I_SLT:{int v=(SLEEP_S+(d>0?0:4))/5*5+5*d;SLEEP_S=clamp(v,0,95);SLEEP_LEFT=SLEEP_S;break;}
    case I_SLB:STEP(SLEEP_LIGHT,1,1,9);break;
    case I_PROT:if(!fast)PROTECT=PROTECT!=1;break;
    case I_MAXV:limit_to(&MAXV,10,d*(fast?50:10),scaled(MINV,10)+50,2750);break;
    case I_MINV:limit_to(&MINV,10,d*(fast?50:10),0,scaled(MAXV,10)-50);break;
    case I_MAXA:limit_to(&MAXA,10,d*k,1,200);break;
    case I_MAXW:limit_to(&MAXW,1,d*(fast?100:10),10,4500);break;
    case I_DELAY:limit_to(&DELAY,10,d*(fast?5:1),1,250);break;
    case I_RECOV:STEP(RECOVER,fast?5:1,0,60);break;
    case I_RMODE:if(!fast){ALWAYS=ALWAYS!=1;if(ALWAYS==1)MODE=1;}break;
    case I_PWRON:if(!fast){int v=POWER_ON+d;POWER_ON=v<0?2:v>2?0:v;}break;
    case I_TARIFF:if(!fast){int t=TARIFF+d;TARIFF=TARIFF_SET=t<0?2:t>2?0:t;}return R_LIST;
    case I_LIM1:TIER1=clamp(TIER1+d*k,1,TIER2-1);break;
    case I_LIM2:TIER2=clamp(TIER2+d*k,TIER1+1,9999);break;
    case I_DAY:case I_NIGHT:{
      int me=i==I_DAY?HOURS(0):HOURS(3),other=i==I_DAY?HOURS(3):HOURS(0);
      do{me+=d;me=me<0?23:me>23?0:me;}while(me==other);
      if(i==I_DAY)HOURS(0)=me;else HOURS(1)=HOURS(2)=HOURS(3)=me;break;}
    case I_WF:if(!fast)set_wifi(WIFI_OFF);break;
    case I_BT:if(!fast)BT_SET=BT_SET!=1;break;
    case I_CALV:case I_CALA:case I_CALW:{volatile float*c=i==I_CALV?&TRIM_V:i==I_CALA?&TRIM_A:&TRIM_W;float v=*c+(float)d*.001f;if(v>.1f&&v<10)*c=v;break;}
    case I_COND:if(!fast)SEL_S=7-SEL_S;break;
    case I_WATTS:if(SEL_S==4){int v=B_WATTS;B_WATTS=clamp(v+d*(!fast?1:v<1000?10:100),1,4500);}else A_WATTS=clamp(A_WATTS+d*k,1,999);break;
    case I_FOR:if(SEL_S==4)STEP(B_HOURS,k,1,99);else STEP(A_MIN,k,1,99);break;
    case I_TYPE:if(!fast){int v=SEL_T+d;SEL_T=v<5?8:v>8?5:v;}return R_LIST;
    case I_T1:case I_T2:{const u16*q=timer_at[SEL_T-5][i-I_T1];int t=B(q[0])*60+B(q[1]);if(fast)t=(t+(d>0?0:9))/10*10+d*10;else t+=d;t=clamp(t,1,5999);B(q[0])=t/60;B(q[1])=t%60;break;}
  }
  return i==I_COND?R_LIST:R_ROW;
}
static void action(int i){
  if(i==I_ZERO){B(0x47C4)=1;zero_energy();}
  if(i==I_WRST)wifi_reset();
  if(i==I_FORGET)phone_forget();
  if(i==I_DEF){factory_settings();two_zones();sane();backlight(BRIGHT);settings_save(1);for(int g=1;g<6;g++)report_group(g);module_query();}
  beep(3);
}
static void __attribute__((noinline)) report(int scr){                                // what the module has to know about
  if(scr==S_DISP){dp_enum(107,LANG==1);dp_value(108,BRIGHT);dp_value(109,SLEEP_LIGHT);dp_value(110,SLEEP_S);dp_bool(111,SOUND==1);dp_enum(117,SLEEP_STYLE);}
  if(scr==S_PROT){dp_bool(139,PROTECT==1);dp_value(104,scaled(MAXV,10));dp_value(141,scaled(MINV,10));dp_value(105,scaled(MAXA,100));dp_value(106,scaled(MAXW,1));dp_value(103,scaled(DELAY,10));dp_value(137,RECOVER);}
  if(scr==S_REL){dp_enum(112,ALWAYS==1);dp_enum(138,POWER_ON);report_mode();}
  if(scr==S_TAR){dp_enum(136,TARIFF);dp_value(101,scaled(PRICE,100));report_own();}
  if(scr==S_LINK)report_own();
  if(scr==S_SMART){if(SEL_S==4){dp_value(121,B_WATTS);dp_value(122,B_HOURS);}else{dp_value(119,A_WATTS);dp_value(120,A_MIN);}}
  if(scr==S_TIMER){int k=SEL_T-5;dp_value(125+(k<2?k:k*2-2),total(SEL_T));if(k>1)dp_value(k*2+124,hm(timer_at[k][1][0],timer_at[k][1][1]));}
}
static void __attribute__((noinline)) row_draw(field*o,int at,int i,int lang,int on,int armed,int all){
  u8 b[28];int y=ROW_Y(at);u32 bg=on?C_TEAL_BG:C_ROW;
  if(all){box(6,y,314,y+28,bg,C_BG);text(on?F_BOLD:F_TXT,16,y+19,LEFT,WORD(row_label(i)),on?C_TEXT:C_LIGHT,bg);}
  row_value(b,i,lang,on,on?armed:0);show(o,on?F_BOLD:F_TXT,on?306:304,y+19,RIGHT,b,on?armed==1?C_YELLOW:C_TEAL:C_GRAY,bg,all);
}
static void count(int i,int n){u8 b[8],*p=put_int(b,i+1,1,0);*p++=' ';*p++='/';*p++=' ';put_int(p,n,1,0);fill(230,0,320,24,C_BG);text(F_TXT,312,17,RIGHT,b,C_GRAY,C_BG);}
static void hints(const u8*w,int lang){int x=8;for(int i=0;i<3;i++)x=keycap(x,231,i==0?k_pm:i==1?k_m:WORD(T_HOLD),WORD(w[i]),C_GRAY,C_TRACK,C_LIGHT,C_BG)+9;}
static void __attribute__((noinline)) heading(int w,int lang){fill(0,0,320,240,C_BG);text(F_BOLD,8,17,LEFT,WORD(w),C_TEAL,C_BG);}
typedef struct{u8 scr,at,top,armed;}list_t;
static void __attribute__((noinline)) paint_list(const list_t*l,field*o,int all){      // all 2: with the heading
  static const u8 title[]={T_MDISP,T_MPROT,T_MREL,T_MTAR,T_MLINK,T_MDEV,T_SMART,T_TIMER},w[3]={T_CHANGE,T_NEXT,T_SAVE};
  u8 it[8];int lang=LANG==1,n=rows(l->scr,it),top=l->top;
  if(all==2){heading(title[l->scr],lang);hints(w,lang);}else fill(0,ROW_Y(n-top<6?n-top:6),320,ROW_Y(6),C_BG);
  for(int i=0;i<6&&top+i<n;i++)row_draw(&o[i],i,it[top+i],lang,top+i==l->at,l->armed,1);
  count(l->at,n);
}
static void shot_list(void*p){field o[6];paint_list(p,o,2);}
static int __attribute__((noinline)) edit(int scr,int at,u8*view){
  field o[6];u8 it[8];int top=0,all=2,hold=0,idle=0,armed=0,ev=0,tick=0,was=scr>=S_SMART&&running()&&PAGE==page_of(*view);
  for(;;){
    int lang=LANG==1,n=rows(scr,it);
    if(scr==S_PROT&&cap->prot_changed){cap->prot_changed=0;armed=0;all=1;} // also cover changes during screenshot
    if(at<top){top=at;if(!all)all=1;}if(at>top+5){top=at-5;if(!all)all=1;}
    if(all){
      list_t l={scr,at,top,armed};paint_list(&l,o,all);all=0;
    }
    if(++tick>=20){tick=0;for(int i=0;i<6&&top+i<n;i++)row_draw(&o[i],i,it[top+i],lang,top+i==at,armed,0);}
    // the keys are taken before the firmware sees them: a long "+" or "-" here is a fast change, not standby or the relay
    u8 k=KEY;int d=0;
    if(k)KEY=0,idle=0;
    if(k==4)break;
    if(k==3){int a=at;at=at+1<n?at+1:0;armed=0;if(!at){top=0;all=2;continue;}if(at>=top&&at<=top+5){row_draw(&o[a-top],a-top,it[a],lang,0,0,1);row_draw(&o[at-top],at-top,it[at],lang,1,0,1);count(at,n);}}
    if(k==1||k==5)d=k==1?1:-1;
    if(k==2||k==6)hold=k==2?1:-1;
    if(hold){if(hold>0?KEY_PLUS:KEY_MINUS){d=hold;idle=0;}else hold=0;}
    if(d){
      int i=it[at],r=R_ROW;

      if(i==I_PAIR){if(k==1){ev=pair_screen(view);all=2;idle=0;if(ev)break;}}
      else if(i==I_FORGET&&!phone_known()){}
      else if(is_action(i)){if(k==1){if(armed==1){action(i);armed=2;all=i==I_DEF?2:0;}else armed=1;}else if(k==5)armed=0;row_draw(&o[at-top],at-top,i,lang,1,armed,1);}
      else if(i==I_PROT&&PROTECT==1&&!(k==1&&armed==1)){if(k==1||k==5){armed=!armed;row_draw(&o[at-top],at-top,i,lang,1,armed,1);}}       // off only with a second "+", on at once; "-" takes the question back
      else if(!is_info(i)){armed=0;r=row_change(i,d,hold);if(r==R_ROW)row_draw(&o[at-top],at-top,i,lang,1,0,0);else all=r==R_LIST?1:2;}
    }
    if(scr==S_PROT&&!RELAY&&MODE==2)B(0x4698)=0;        // the relay is off: the alarm waits, so that the limits can be changed while the voltage is bad
    ev=pass(view);if(ev==EV_REDRAW){all=2;ev=0;if(at>=rows(scr,it))at=0;}
    if(scr==S_PROT&&cap->prot_changed&&!ev){
      cap->prot_changed=0;armed=0;
      for(int j=top;j<n&&j<top+6;j++)if(it[j]==I_PROT)row_draw(&o[j-top],j-top,I_PROT,lang,j==at,0,1);
    }
    if(cap->req&&!ev){list_t l={scr,at,top,armed};ev=shot(shot_list,&l,view);if(ev==EV_REDRAW){all=2;ev=0;}}
    if(ev)break;
    os_delay(hold?8:2);if(++idle>1200)break;             // left alone: save and go back
  }
  if(was&&ev!=EV_ALARM&&scr>=S_SMART){PAGE=page_of(scr==S_SMART?V_SMART:V_TIMER);RESTART=1;}
  settings_save(1);report(scr);return ev;
}
static void group_row(int i,int lang,int on){
  static const u8 ic[6]={I_TV,I_SHIELD,I_PLUG,I_BOLT,I_WIFI,I_GEAR},x[6]={14,18,15,18,15,15},y0[6]={6,7,6,6,7,5};
  int y=ROW_Y(i),w=0;u32 bg=on?C_TEAL_BG:C_ROW,c=on?C_TEAL:C_GRAY;
  box(6,y,314,y+28,bg,C_BG);pic(ic[i],x[i],y+y0[i],c,bg);text(on?F_BOLD:F_TXT,44,y+19,LEFT,WORD(T_MDISP+i),on?C_TEXT:C_LIGHT,bg);pic(I_ARROW,298,y+8,c,bg);
  if(i==2)w=ALWAYS==1?T_RM1:T_RM0;if(i==3)w=T_TAR0+(TARIFF<3?TARIFF:0);if(w)text(F_TXT,291,y+19,RIGHT,WORD(w),C_GRAY,bg);
}
static void paint_menu(void*p){
  static const u8 w[3]={T_CHOOSE,T_OPEN,T_EXIT};int at=*(int*)p,lang=LANG==1;
  heading(T_SETUP,lang);hints(w,lang);for(int i=0;i<6;i++)group_row(i,lang,i==at);count(at,6);
}
static int __attribute__((noinline)) menu(int open,u8*view){                          // open: the group to begin with or -1
  int at=open<0?0:open,all=1,idle=0,ev;
  for(;;){
    int lang=LANG==1;
    if(open>=0){ev=edit(at,0,view);open=-1;all=1;idle=0;if(ev)return ev;continue;}
    if(all){paint_menu(&at);all=0;}
    u8 k=KEY;if(k)KEY=0,idle=0;
    if(k==4)return 0;
    if(k==3){open=at;continue;}
    if(k){int was=at,d=k<3?1:-1;at=(at+d+6)%6;group_row(was,lang,0);group_row(at,lang,1);count(at,6);}
    ev=pass(view);if(cap->req&&!ev)ev=shot(paint_menu,&at,view);if(ev==EV_REDRAW){all=1;ev=0;}if(ev)return ev;
    os_delay(2);if(++idle>1200)return 0;
  }
}
