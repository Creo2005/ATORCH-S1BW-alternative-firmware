// What Home Assistant has to know and may change besides the datapoints of the factory firmware:
// 160 Wi-Fi may work, 149 the version, 148 the measuring works, 143 Bluetooth, 144 and 145 the day and the night price in hundredths, 146 and 147 the hours when the day and the night begin
#define dp_number FN(0x1E063FA,int(*)(int,u32,int))      // put into the frame being made: id, value, where; returns the next place
#define dp_flag FN(0x1E06442,int(*)(int,int,int))
static const u8 version[]="S1BW v1.1.0";                  // the only place with the number
#define VER_LEN 6
static void __attribute__((noinline)) report_own(void){
  int n=dp_flag(143,BT_SET==1,0);n=dp_flag(160,!WIFI_OFF,n);
  n=dp_number(144,scaled(DAY_PRICE,100),n);n=dp_number(145,scaled(NIGHT_PRICE,100),n);
  n=dp_number(146,HOURS(0),n);n=dp_number(147,HOURS(3),n);
  n=dp_flag(148,!cap->off,n);
  for(int i=0;i<4+VER_LEN;i++)TUYA_DATA[n++]=i>3?version[5+i-4]:i==0?149:i&1?3*(i==1)+VER_LEN*(i==3):0;      // 149: the number of this firmware, a text
  group_send(7,3,n);
}
// called by the firmware after it has answered "what is your state": the number of the page goes there without the correction
void module_query(void){if(KWH==0)dp_value(123,0);if(COST==0)dp_value(102,0);u32 p=PAGE-1;if(p<8)dp_enum(118,p);if(cap->warn)dp_enum(132,cap->warn);report_own();}
static void report_mode(void){int m=MODE;dp_enum(131,m==0?2:m==1?0:1);}
// Three seconds without a good answer: the old values are thrown away. With 0 V the protection of the firmware switches the relay off.
// The measuring counts again after five good answers one after another.
#define METER_BACK 5
// The countdown of the module is in the memory only. Taken from the socket meanwhile, the device would switch the relay on for ever,
// so a mark is kept with the settings: ui() leaves the relay off then.
static void timed(void){int t=COUNTDOWN&&RELAY&&MODE==1;if(TIMED!=t){set_timed(t);settings_save(1);}}
static void ble_report(void);static void ble_step(void);
static int __attribute__((noinline)) meter_watch(void){    // 1 once a second
  u32 s=SECONDS;energy_keep(s!=cap->sec);ble_step();if(s==cap->sec)return 0;cap->sec=s;timed();        // the firmware asks once a second
  // The answer has been used. Left there, it would pass for a new one when the chip is silent. Only once: an answer that comes late waits for the next second.
  if(B(0x4688)==1)for(int i=0;i<23;i++)B(0x49CC+i)=0;
  if(METER_SILENT){cap->good=0;if(cap->lost<9)cap->lost++;}else{cap->lost=0;if(cap->good<9)cap->good++;}
  if(cap->lost==3&&!cap->off){cap->off=1;dp_bool(148,0);W32(0x4A6C)=W32(0x4A70)=W32(0x4A74)=0;}
  if(cap->off&&cap->good>=METER_BACK){cap->off=0;dp_bool(148,1);report_group(1);}
  else if(cap->off)W32(0x948)=W32(0x94C)=W32(0x950)=0;
  ble_report();
  return 1;
}
static void measure(void){measure_fw();meter_watch();}
static int bad_voltage(void){return cap->off||!(VOLTS<MAXV&&VOLTS>MINV);}
// While the protection holds the relay off nothing may switch it on
static int held(void){int q=PAGE-0x50;return PROTECT==1&&((u32)q<3||q==7||(!RELAY&&bad_voltage()));}
static int switches_on(int id,u32 v){return id==1||id==9||id==118||id==162||(id==112&&v)||(id==131&&v!=1);}
// called by the firmware before it looks at the datapoints in the frame p itself; it passes by those it does not know
// While the protection holds the relay off (its screen, or any other while the voltage is bad) everything that could switch the relay on,
// now or later, is thrown away: the id becomes 0, which nobody knows, and the module is told how things are.
void module_set(u8*p){
  int n=p[4]<<8|p[5],mine=0,refused=0,no=held();p+=6;
  while(n>=5){
    int id=p[0],type=p[1],l=p[2]<<8|p[3];u32 v=0;if(l>n-4)break;
    for(int i=0;i<l&&i<4;i++)v=v<<8|p[4+i];
    if(no&&switches_on(id,v)){p[0]=0;refused=1;id=0;}
    if(id==139&&type==1&&l==1&&v<=1&&v!=PROTECT)cap->prot_changed=1; // retain even a quick off/on
    if(id==117&&type==4&&l==1&&v==3)SLEEP_STYLE=3;         // the firmware takes 0..2 and answers for all
    if(id==143&&type==1&&l==1){BT_SET=v!=0;mine=1;}
    if(type==2&&l==4){
      if(id==144||id==145){mine=1;if(v<100000){float f=(float)v/100;if(id==144)DAY_PRICE=f;else FL(PERIOD_AT(2))=NIGHT_PRICE=f;}}
      if(id==146||id==147){mine=1;if(v<24&&v!=HOURS(id==146?3:0)){if(id==146)HOURS(0)=v;else HOURS(1)=HOURS(2)=HOURS(3)=v;}}
    }
    p+=4+l;n-=4+l;
  }
  if(refused){beep(3);dp_bool(1,RELAY);report_mode();dp_enum(112,ALWAYS==1);dp_value(9,COUNTDOWN);}
  if(mine){beep(3);settings_save(1);report_own();}
}
