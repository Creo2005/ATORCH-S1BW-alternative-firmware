// Between the firmware and the screens.
// PAGE belongs to the firmware: 3 and 4 smart power off, 5..8 the timers, 1 and 2 nothing of that. As long as one of them works (mode "auto")
// PAGE stays with it, whatever is on the screen, so turning the pages does not touch the relay. What is on the screen is the view.
enum{V_HOME=1,V_ENERGY,V_SMART,V_TIMER};
enum{EV_NONE,EV_VIEW,EV_ALARM,EV_SLEEP,EV_REDRAW,EV_MENU,EV_PROTECT,EV_WARN};
static int running(void){return MODE==0&&ALWAYS!=1&&PAGE>=3&&PAGE<=8;}
static int page_of(int v){return v<V_SMART?v:v==V_SMART?SEL_S:SEL_T;}
static int view_of(int p){return p<3?p:p<5?V_SMART:V_TIMER;}
static void report_view(int v){dp_enum(118,page_of(v)-1);}
static void choose(int p){if(p==3||p==4)SEL_S=p;else if(p>4&&p<9)SEL_T=p;}
static void orient(void){lcd_cmd(0x36);lcd_data(FLIP?0x60:0xA0);}
static u32 hm(int a,int b){return B(a)*3600+B(b)*60;}
static u32 total(int p){                 // seconds set for the page
  switch(p){case 3:return A_MIN*60;case 4:return B_HOURS*3600;case 5:return hm(0x469D,0x8A9);case 6:return hm(0x469F,0x8AB);case 7:return hm(0x469E,0x8AA);default:return hm(0x46A2,0x8AD);}
}
static void one_minute(int a,int b){if(!B(a)&&!B(b))B(b)=1;}
static void sane(void){                  // the module can send zeros, the firmware does not expect them
  if(SEL_S<3||SEL_S>4)SEL_S=3;if(SEL_T<5||SEL_T>8)SEL_T=5;
  if(!A_MIN)A_MIN=1;if(!B_HOURS)B_HOURS=1;
  if(!(DELAY<=25))DELAY=25;                              // the module may send anything
  one_minute(0x469D,0x8A9);one_minute(0x469F,0x8AB);one_minute(0x469E,0x8AA);one_minute(0x46A1,0x8AC);one_minute(0x46A2,0x8AD);one_minute(0x46A3,0x8AE);
}
static void start(int p){PAGE=p;COUNTDOWN=0;dp_value(9,0);RESTART=1;MODE=0;settings_save(1);report_mode();dp_value(124,total(p));}
static void stop(int on){MODE=on?1:2;report_mode();}
// With the protection off the relay stays as it is and the timers go on, there is only a warning. The firmware would leave the page for it and the timers
// would stop, so it does not look at the limits then (build19.py, 0x1E0D21E); what it would have found is found here. Codes are those of datapoint 132.
static u32 warn_now(void){
  if(cap->off)return 11;if(METER_SILENT)return 0;
  return VOLTS>=MAXV?1:AMPS>=MAXA?2:WATTS>=MAXW?3:VOLTS<=MINV?10:0;
}
static void __attribute__((noinline)) warn_watch(void){    // once a second
  u32 c=PROTECT==1?0:warn_now();
  if(c){
    cap->calm=0;
    if(c!=cap->warn&&(c==11||cap->next==c)){cap->warn=c;cap->seen=0;dp_enum(132,c);dp_bool(1,RELAY);}
    cap->next=c;
  }else{
    cap->next=0;
    if(cap->warn&&(PROTECT==1||++cap->calm>=(cap->warn==11?1:5))){cap->warn=cap->calm=0;dp_enum(132,REASON);}
  }
}
// one pass of the firmware: keys are ours, everything else (measuring, protection, timers, module) is done there
static int __attribute__((noinline)) pass(u8*view){
  int go=SAFE->go;SAFE->go=0;                            // the phone starts a timer or the smart power off
  if(go&&PAGE<9&&ALWAYS!=1&&!held()){*view=view_of(go);choose(go);start(go);beep(3);return EV_VIEW;}
  int p=PAGE,run=running();
  if(!SLEEP_S)SLEEP_LEFT=255;                            // never: at 0 the firmware would eat the keys
  else if(!SLEEP_LEFT&&SLEEP_STYLE)return EV_SLEEP;      // the firmware only counts down, build10.py
  if((cap->off||cap->lost)&&(p==3||p==4))RESTART=1;      // no smart power off by values that are not there; after that it begins anew
  sane();bluetooth();source();app_status(STATUS_ARG);if(meter_watch())warn_watch();int q=PAGE;
  if(q!=p){
    if((q&0xF8)==0x50){ALARM_PAGE=p;return EV_ALARM;}
    if(q==0xEE){PAGE=p;return EV_REDRAW;}                 // language, rotation or tariff from the module
    if(q<1||q>8){PAGE=p;return 0;}
    if(run)PAGE=p;                                        // DP118: another page is only looked at, the timer goes on
    *view=view_of(q);choose(q);settings_save(1);return EV_VIEW;
  }
  if(!running()&&p!=page_of(*view))PAGE=page_of(*view);
  if(cap->warn&&!cap->seen)return EV_WARN;
  return 0;
}
