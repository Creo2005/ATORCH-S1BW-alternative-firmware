// Page 2 "Energy": energy, cost, tariff, price, run time
typedef struct{field big[2],price,run;u32 raw[5];}energy_t;
// The firmware knows four periods of the day. Two are used: period 0 is the day, period 3 the night, 1 and 2 are empty.
#define DAY_PRICE FL(PERIOD_AT(0))
#define NIGHT_PRICE FL(PERIOD_AT(3))
static float price_now(void){
  int n=TARIFF;
  if(n==1){float k=KWH;return k>(float)TIER2?FL(0x9A0):k>(float)TIER1?FL(0x99C):PRICE;}
  if(n!=2)return PRICE;
  if(TIME_OK!=3&&TIME_OK!=4)return DAY_PRICE;
  int d=CAL[3]-HOURS(0),len=HOURS(3)-HOURS(0);if(d<0)d+=24;if(len<0)len+=24;
  return d<len?DAY_PRICE:NIGHT_PRICE;
}
// The firmware makes the cost anew every second out of all energy and the prices of now. Here money is added at the price of its moment:
// paid up to the energy "from", after that the price "at" until it changes (another hour, tier, tariff or price).
static void __attribute__((noinline)) money(void){
  float k=KWH,p=price_now();
  if(k<cap->from)cap->paid=cap->from=0;                           // reset to zero
  if(*(u32*)&p!=*(volatile u32*)&cap->at){cap->paid+=(k-cap->from)*cap->at;cap->from=k;cap->at=p;}
  COST=cap->paid+(k-cap->from)*p;
}
// Called by the firmware once a second to add what was used in that second, k kWh are on the meter. A float has 7 digits: at 600 kWh the
// 0.00003 of 100 W were lost completely. Now what did not fit is kept in "rest" and goes into the next second.
float energy_add(float k,float more){
  if(!W32(0x954))cap->rest=0;
  more+=cap->rest;float n=k+more;cap->rest=more-(n-k);return n;
}
// called by the firmware once a second after it has made its cost
void cost_tail(int a,int b,int c){money();tuya_send(a,b,c);}
// four periods from before test9 (also the factory ones) are replaced once by the two of Kyiv, winter 2026
static void two_zones(void){
  if(HOURS(1)==HOURS(2)&&HOURS(2)==HOURS(3)&&HOURS(0)!=HOURS(3))return;
  HOURS(0)=7;HOURS(1)=HOURS(2)=HOURS(3)=23;PRICE=DAY_PRICE=4.32f;W32(PERIOD_AT(1))=0;FL(PERIOD_AT(2))=NIGHT_PRICE=2.16f;FL(0x99C)=FL(0x9A0)=4.32f;
  TARIFF=TARIFF_SET=2;settings_save(1);
}
// RTC RAM writes remain disabled. Only track the reporting interval.
#define KEEP_EVERY 10            // seconds
static u32 crc16(const u8*p,int n){u32 c=0xFFFF;while(n--){c^=*p++<<8;for(int i=0;i<8;i++)c=c&0x8000?c<<1^0x1021:c<<1;}return c&0xFFFF;}
static void put32(u8*p,u32 v){for(int i=0;i<4;i++)p[i]=v>>8*i;}
static u32 get32(const u8*p){return p[0]|p[1]<<8|p[2]<<16|(u32)p[3]<<24;}
static int at_night(int h){int d=h-HOURS(0),len=HOURS(3)-HOURS(0);if(d<0)d+=24;if(len<0)len+=24;return d>=len;}
static u32 run_time(void){return RUN_HOURS<<8|RUN_MIN;}
// in place of the firmware function that sets the energy to zero, for the menu and the module: a new measurement, its time begins anew too
void energy_zero(void){KWH=0;for(int i=0;i<24;i++)HOURLY[i]=0;RUN_HOURS=RUN_MIN=0;settings_save(2);}
static void __attribute__((noinline)) energy_keep(int tick){      // in every pass, tick once a second
  float k=KWH;int zero=k<cap->kept;u32 r=run_time();
  if(!zero){if(!tick||(r==cap->ran&&(W32(0x954)==*(volatile u32*)&cap->kept||++cap->wait<KEEP_EVERY)))return;}        // reset to zero: at once
  money();if(zero){dp_value(123,scaled(k,1000));dp_value(102,scaled(COST,1000));}
  /* RAM energy writes disabled */cap->kept=k;cap->ran=r;cap->wait=0;
}
static void __attribute__((noinline)) energy_back(void){          // after power-up
  float night=0,k=KWH,paid;
  for(int i=0;i<24;i++)if(at_night(i))night+=HOURLY[i];
  paid=TARIFF==2?(k>night?k-night:0)*DAY_PRICE+night*NIGHT_PRICE:k*price_now();
  cap->kept=cap->from=k;cap->paid=paid;cap->rest=0;cap->ran=run_time();money();
}
// In place of the reading of the DS1302 into the calendar, once a second: 1 = the calendar is right. Otherwise the driver counts the second itself.
// A chip that shows the same second again stands (bad crystal); an empty one may begin with the year 2000.
int clock_load(void){

  u8 t[8];if(!clock_get(t)||t[0]<26||t[0]>60)return 0;
  clock_charge();
  u32 s=t[5]+1;if(s==cap->chip)return 0;cap->chip=s;
  for(int i=0;i<7;i++)CAL[i]=t[i];
  return 1;
}
static void number(u8*b,float f){                        // at most four digits and a point, as on the first page
  u32 v=scaled(f,1000);if(v<10000)put_int(b,v,1,3);else if(v<99995)put_int(b,(v+5)/10,1,2);else if(v<999950)put_int(b,(v+50)/100,1,1);else put_int(b,(v+500)/1000,1,0);
}
static void cost(u8*b,float f){if(f<1)put_int(b,scaled(f,1000),1,3);else{u32 v=scaled(f,100);if(v<100000)put_int(b,v,1,2);else if(v<999995)put_int(b,(v+5)/10,1,1);else{v=(v+50)/100;put_int(b,v>999999?999999:v,1,0);}}}
static void price(u8*b,float f){u32 v=scaled(f,100);if(v<10000)put_int(b,v,1,2);else put_int(b,(v+5)/10,1,1);}       // room for the unit
static void __attribute__((noinline)) energy_draw(energy_t*h,int lang,int all){
  u8 b[16];int x;u32 now[5]={W32(0x954),W32(0x4770),TARIFF,RUN_HOURS*60+RUN_MIN,0};
  *(float*)&now[4]=price_now();
  if(all){
    static const u32 col[5]={C_ORANGE,C_YELLOW,C_TEAL,C_YELLOW,C_GREEN};static const u8 lab[5]={T_ENERGY,T_COST,T_TARIFF,T_PRICE,T_RUN};
    for(int i=0;i<5;i++){
      int y=i<2?32+100*i:34+59*(i-2);x=i<2?8:192;
      bar(x,y,y+(i<2?78:44),col[i]);text(F_TXT,x+11,y+(i<2?16:11),LEFT,WORD(lab[i]),C_GRAY,C_BG);
      if(i<2)text(F_BOLD,174,y+16,RIGHT,WORD(i?T_UAH:T_KWH),col[i],C_BG);
      if(i==1)fill(7,121,177,122,C_LINE);
      if(i>2)fill(191,y-9,315,y-8,C_LINE);
    }
  }
  if(all&&cap->off){u8 b2[40],*p=b2;for(int i=0;i<2;i++){for(const u8*w=WORD(T_ACC+i);*w;)*p++=*w++;*p++=i?0:' ';}text(F_TXT,8,230,LEFT,b2,C_YELLOW,C_BG);}
  if(all||now[0]!=h->raw[0]){number(b,KWH);show(&h->big[0],F_BIG,19,91,LEFT,b,C_TEXT,C_BG,all);}
  if(all||now[1]!=h->raw[1]){cost(b,COST);show(&h->big[1],F_BIG,COST<99999.5f?19:17,191,LEFT,b,C_TEXT,C_BG,all);}
  if(all||now[2]!=h->raw[2]){int t=TARIFF;fill(203,56,320,80,C_BG);text(F_BOLD,203,72,LEFT,WORD(T_TAR0+(t<3?t:0)),C_TEXT,C_BG);}
  // a value and its unit right after it
  if(all||now[4]!=h->raw[4]){price(b,price_now());int e=h->price.end;show(&h->price,F_VAL,203,135,LEFT,b,C_TEXT,C_BG,all);
    x=h->price.end;if(all||x!=e){fill(x,114,320,135,C_BG);fill(203,135,320,139,C_BG);text(F_BOLD,x+5,135,LEFT,WORD(T_UAH),C_YELLOW,C_BG);}}
  if(all||now[3]!=h->raw[3]){u32 hr=RUN_HOURS;u8*p=put_int(b,hr,1,0);if(hr<100){*p++=':';put_int(p,RUN_MIN,2,0);}
    int e=h->run.end;show(&h->run,F_VAL,203,194,LEFT,b,C_TEXT,C_BG,all);
    x=h->run.end;if(all||x!=e){fill(x,173,320,194,C_BG);fill(203,194,320,198,C_BG);text(F_BOLD,x+5,194,LEFT,WORD(T_HOUR),C_GREEN,C_BG);}}
  for(int i=0;i<5;i++)h->raw[i]=now[i];
}
