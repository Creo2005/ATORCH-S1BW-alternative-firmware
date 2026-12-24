// Page 1 "Home" in the "Scale" style, Ukrainian and English
#define CX 92
#define CY 122
#define A0 560                  // the scale goes from 140 to 400 degrees, unit 1/4 of a degree
#define A1 1600
typedef struct{
  field big,pct,val[3];s16 angle;u8 prot;u32 lim[4],raw[5];
}home_t;
static const ring dial={CX,CY,1325,1106,A0,A1,C_TRACK,C_TEAL,C_BG,1};
static const ring zone={CX,CY,1418,1378,1392,A1,C_RED,C_AMBER,C_BG,0};            // 80 % yellow, from 90 % red
static void frame(int lang){                                                      // what does not change
  static const u32 col[3]={C_YELLOW,C_GREEN,C_ORANGE};static const u8 lab[3]={T_VOLT,T_CURR,T_ENERGY},unit[3]={T_V,T_A,T_KWH};
  ring_part(&zone,1496,CX+50,CY-24,CX+90,CY+57);
  text(F_TXT,CX,96,CENTER,WORD(cap->off?T_NODATA:T_POWER),cap->off?C_YELLOW:C_GRAY,C_BG);text(F_UNIT,CX,157,CENTER,WORD(T_W),C_TEAL,C_BG);
  for(int i=0;i<3;i++){
    int y=34+59*i;
    bar(192,y,y+44,col[i]);text(F_TXT,203,y+11,LEFT,WORD(lab[i]),C_GRAY,C_BG);text(F_BOLD,312,y+11,RIGHT,WORD(unit[i]),col[i],C_BG);
    if(i)fill(191,y-9,315,y-8,C_LINE);
  }
}
static void readings(home_t*h,int all){
  u8 b[12];u32 v=scaled(WATTS,100);
  if(v<1000)put_int(b,v,3,2);else if(v<99950)put_int(b,(v+5)/10,1,1);else put_int(b,(v+50)/100,1,0);
  show(&h->big,F_BIG,CX,136,CENTER,OR_DASH(b),C_TEXT,C_BG,all);
  put_int(b,scaled(VOLTS,10),1,1);show(&h->val[0],F_VAL,203,76,LEFT,OR_DASH(b),C_TEXT,C_BG,all);
  v=scaled(AMPS,1000);if(v<10000)put_int(b,v,1,3);else put_int(b,(v+5)/10,1,2);
  show(&h->val[1],F_VAL,203,135,LEFT,OR_DASH(b),C_TEXT,C_BG,all);
  v=scaled(KWH,1000);if(v<10000)put_int(b,v,1,3);else if(v<99995)put_int(b,(v+5)/10,1,2);else if(v<999950)put_int(b,(v+50)/100,1,1);else put_int(b,(v+500)/1000,1,0);
  show(&h->val[2],F_VAL,203,194,LEFT,b,C_TEXT,C_BG,all);
}
static void scale(home_t*h,int all){                        // power as a part of the limit
  u32 max=scaled(MAXW,1),w=scaled(WATTS,10);u8 b[12],*p=b;int a=A0;
  if(max){u32 k=w*(A1-A0)/(max*10);a=A0+(k<A1-A0?k:A1-A0);k=(w*10+max/2)/max;p=put_int(p,k>999?999:k,1,0);*p++=' ';*p++='%';}
  if(cap->off)p=b;
  *p=0;
  if(all)ring_part(&dial,a,0,CY-84,CX+84,CY+57);else if(a!=h->angle)ring_move(&dial,h->angle,a);
  h->angle=a;
  show(&h->pct,F_BOLD,CX,187,CENTER,b,C_TEXT,C_BG,all);
}
static u8*limit(u8*p,int v){int d=2;while(d&&v%10==0){v/=10;d--;}return put_int(p,v,1,d);}        // hundredths without zeros at the end
static void limits(home_t*h,int lang,int all){
  static const u32 at[4]={0x918,0x90C,0x910,0x914};int v[4],on=PROTECT==1;
  if(on!=h->prot)all=1;
  for(int i=0;i<4;i++)if(W32(at[i])!=h->lim[i])all=1;
  if(!all)return;
  h->prot=on;for(int i=0;i<4;i++){h->lim[i]=W32(at[i]);v[i]=scaled(FL(at[i]),100);}
  fill(90,212,320,235,C_BG);pic(I_SHIELD,94,216,on?C_GRAY:C_DIM,C_BG);
  if(!on){text(F_TXT,111,228,LEFT,WORD(T_NOPROT),C_YELLOW,C_BG);return;}
  u8 b[3][14];u8*p=limit(b[0],v[0]);*p++=0x96;limit(p,v[1]);limit(b[1],v[2]);limit(b[2],v[3]);
  int x=111,w=0,gap;for(int i=0;i<3;i++)w+=width(F_LIM,b[i])+width(F_TXT,WORD(T_W+(i==2?0:i+1)))+3;
  gap=(315-x-w)>>1;gap=gap>10?10:gap<2?2:gap;
  for(int i=0;i<3;i++){x=text(F_LIM,x,228,LEFT,b[i],C_LIGHT,C_BG)+3;x=text(F_TXT,x,228,LEFT,WORD(T_W+(i==2?0:i+1)),C_GRAY,C_BG)+gap;}
}
static void __attribute__((noinline)) home_draw(home_t*h,int lang,int all){
  static const u32 from[5]={0x948,0x94C,0x950,0x954,0x914};int num=all;
  if(all){frame(lang);text(F_SMALL,CX,201,CENTER,WORD(T_LIMIT),C_GRAY,C_BG);}
  for(int i=0;i<5;i++)if(W32(from[i])!=h->raw[i]){h->raw[i]=W32(from[i]);num=1;}       // made anew only when the source changed
  if(num){readings(h,all);scale(h,all);}
  limits(h,lang,all);
}
