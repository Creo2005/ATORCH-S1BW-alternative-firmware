// What a paired phone may change: the datapoints of PROTOCOL.md, 8. The limits are checked here, because the firmware does not expect zeros and too much.
// What the firmware knows itself goes to it as a frame of the module, so that Home Assistant and the phone do exactly the same.
typedef struct{u8 id,type;u16 lo;u32 hi;}dp_rule;                    // type: 1 yes/no, 2 a number, 4 a choice; 60: whole minutes
static const dp_rule dp_table[]={
  {131,4,0,1},{132,4,0,0},{9,2,0,360000},{112,4,0,1},{138,4,0,2},{139,1,0,1},{104,2,50,2750},{141,2,0,2700},{105,2,10,2000},{106,2,10,4500},{103,2,1,250},{137,2,0,60},
  {119,2,1,999},{120,2,1,99},{121,2,1,4500},{122,2,1,99},{125,2,60,359940},{126,2,60,359940},{127,2,60,359940},{128,2,60,359940},{129,2,60,359940},{130,2,60,359940},
  {118,4,0,7},{136,4,0,2},{101,2,0,99999},{144,2,0,99999},{145,2,0,99999},{146,2,0,23},{147,2,0,23},{107,4,0,1},{108,2,1,9},{109,2,1,9},{110,2,0,95},{117,4,0,3},{111,1,0,1},
  {116,1,1,1},{113,1,1,1},{114,1,1,1},{115,1,1,1},{150,2,1,9998},{151,2,0,99999},{152,2,2,9999},{153,2,0,99999},{154,2,101,9999},{155,2,101,9999},{156,2,101,9999},{160,1,0,1},{162,4,3,8}};
// The frame is put where the firmware collects the bytes of the module; ble_step() has made sure that nothing is there
static void from_module(int cmd,const u8*d,int n){
  volatile u8*b=RX_BUF;u32 s=0;b[0]=0x55;b[1]=0xAA;b[2]=0;b[3]=cmd;b[4]=0;b[5]=n;copy(b+6,d,n);
  for(int i=0;i<n+6;i++)s+=b[i];
  b[n+6]=s;RX_LEFT=n+7;parse_module();
}
static int date_ok(const u8*d){                                      // year month day hour minute second weekday
  int m=d[1],last=m==2?28+!(d[0]&3):30+((m+(m>7))&1);
  return d[0]>=26&&d[0]<=60&&m>=1&&m<=12&&d[2]>=1&&d[2]<=last&&d[3]<24&&d[4]<60&&d[5]<60&&d[6]>=1&&d[6]<=7;
}
// one datapoint p with l bytes; 0 done, 1 the protection forbids, 2 beyond the limits, 3 unknown or read only, 4 not now
static int __attribute__((noinline)) dp_set(u8*p,int l){
  int id=p[0],i=0;u32 v=0;const dp_rule*r=dp_table;
  if(id==157){
    if(p[1]||l!=7||!date_ok(p+4))return 2;
    p[3]=1;from_module(0x1C,p+3,8);return 0;
  }
  while(r->id!=id){if(++i>=(int)(sizeof dp_table/sizeof*r))return 3;r++;}
  if(p[1]!=r->type||l!=(r->type==2?4:1))return 2;
  for(i=0;i<l;i++)v=v<<8|p[4+i];
  if(v<r->lo||v>r->hi)return 2;
  if(id>=125&&id<=130&&v%60)return 2;
  if((id==104&&v<scaled(MINV,10)+50)||(id==141&&v+50>scaled(MAXV,10)))return 2;
  if((id==146&&v==HOURS(3))||(id==147&&v==HOURS(0))||(id==150&&v>=TIER2)||(id==152&&v<=TIER1))return 2;
  if(held()&&switches_on(id,v))return 1;
  if((ALWAYS==1&&(id==131||id==162||(id==9&&v)))||(id==9&&v&&MODE==0)||(id==162&&PAGE>8))return 4;
  float f=(float)v;
  switch(id){
    case 150:TIER1=v;break;
    case 151:FL(0x99C)=f/100;break;
    case 152:TIER2=v;break;
    case 153:FL(0x9A0)=f/100;break;
    case 154:TRIM_V=f/1000;break;
    case 155:TRIM_A=f/1000;break;
    case 156:TRIM_W=f/1000;break;
    case 160:set_wifi(v);break;
    case 162:SAFE->go=v;return 0;                                    // pass() starts it
    default:
      from_module(6,p,4+l);
      if(id==115){two_zones();BT_SET=1;sane();backlight(BRIGHT);settings_save(1);report_own();}      // Bluetooth stays on: the phone is talking to us
      return 0;
  }
  beep(3);settings_save(1);if(id==160)dp_bool(160,v);return 0;
}
