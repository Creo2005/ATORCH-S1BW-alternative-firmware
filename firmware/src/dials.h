// Views 3 "Smart power off" and 4 "Timer"
typedef struct{field lab,big,unit;s16 angle;}count_t;
typedef struct{count_t c;field val[3],un[3];u32 raw[3];u8 state;}smart_t;
static u32 left_s(void){return LEFT_H*3600+LEFT_M*60+(LEFT_S<60?LEFT_S:59);}
static void hms(u8*b,u32 s,int*unit){                      // minutes and seconds, from an hour on hours and minutes
  *unit=s>=3600?T_HOUR:T_MIN;if(s>=3600)s/=60;u8*p=put_int(b,s/60,1,0);*p++=':';put_int(p,s%60,2,0);
}
static void __attribute__((noinline)) count_draw(count_t*h,const ring*r,int lang,int label,u32 s,u32 all_s,u32 fg,u32 un,int all){
  u8 b[10];int unit,a=r->from;
  hms(b,s,&unit);if(all_s){if(s>all_s)s=all_s;a+=(r->to-r->from)*(s>>3)/(all_s>>3?all_s>>3:1);if(a>r->to)a=r->to;if(s&&s<all_s&&all_s<4000)a=r->from+(r->to-r->from)*s/all_s;}
  if(all)ring_part(r,a,r->cx-84,r->cy-84,r->cx+84,r->cy+57);else if(a!=h->angle)ring_move(r,h->angle,a);
  h->angle=a;
  show(&h->lab,F_TXT,r->cx,r->cy-26,CENTER,WORD(label),r->col==C_RED?C_LIGHT:C_GRAY,r->bg,all);
  show(&h->big,F_BIG,r->cx,r->cy+14,CENTER,b,fg,r->bg,all);
  show(&h->unit,F_UNIT,r->cx,r->cy+35,CENTER,WORD(unit),un,r->bg,all);
}
static const ring count_ring={CX,CY,1325,1106,A0,A1,C_TRACK,C_TEAL,C_BG,1};
static void box(int x0,int y0,int x1,int y1,u32 c,u32 bg){
  fill(x0+6,y0,x1-6,y1,c);fill(x0,y0+6,x0+6,y1-6,c);fill(x1-6,y0+6,x1,y1-6,c);
  pic(I_C0,x0,y0,c,bg);pic(I_C1,x1-6,y0,c,bg);pic(I_C2,x0,y1-6,c,bg);pic(I_C3,x1-6,y1-6,c,bg);
}
static int keycap(int x,int base,const u8*k,const u8*w,u32 fg,u32 kc,u32 cfg,u32 bg){     // a key and what it does
  int n=width(F_SMALL,k)+8;fill(x+1,base-12,x+n-1,base+4,kc);fill(x,base-11,x+n,base+3,kc);text(F_SMALL,x+4,base,LEFT,k,cfg,kc);return text(F_SMALL,x+n+4,base,LEFT,w,fg,bg);
}
static const u8 k_minus[]={0x96,0},k_m[]={'M',0},k_pm[]={0x96,' ','+',0};
static void start_hint(int lang,int on){
  const u8*w=WORD(on?T_STOP:T_START);int n=width(F_SMALL,k_minus)+12+width(F_SMALL,w);keycap(CX-(n>>1),201,k_minus,w,C_GRAY,C_TRACK,C_LIGHT,C_BG);
}
static u8*add(u8*p,const u8*w){while(*w)*p++=*w++;*p=0;return p;}
// a value and its unit right after it
static void value(field*v,field*u,int x,int y,const u8*b,const u8*unit,u32 c,u32 uc,u32 bg,int all){
  if(!all&&x+width(F_VAL,b)!=v->end){const font*q=&fonts[F_BOLD];fill(u->x,y-q->top,u->end,y+q->bot,bg);all=2;}     // the unit moves
  show(v,F_VAL,x,y,LEFT,b,c,bg,all==1);show(u,F_BOLD,v->end+5,y,LEFT,unit,uc,bg,all);
}
static void watts(u8*b,float f){u32 v=scaled(f,100);if(v<1000)put_int(b,v,3,2);else if(v<99950)put_int(b,(v+5)/10,1,1);else put_int(b,(v+50)/100,1,0);}
static void __attribute__((noinline)) smart_draw(smart_t*h,int lang,int all){
  u8 b[12];int p=SEL_S,on=running()&&PAGE==p,over=p==4,lim=over?B_WATTS:A_WATTS;
  u32 s=on?left_s():total(p),t=total(p);
  int counting=on&&(over?WATTS>(float)lim:WATTS<(float)lim),st=on?counting?2:1:0;
  if(st==1)s=t;
  u32 now[3]={s<<2|st,W32(0x950),(u32)lim<<8|(over?B_HOURS:A_MIN)};
  if(!all&&now[0]==h->raw[0]&&now[1]==h->raw[1]&&now[2]==h->raw[2])return;
  for(int i=0;i<3;i++)h->raw[i]=now[i];
  if(all){
    static const u32 col[3]={C_ORANGE,C_TEAL,C_GREEN};static const u8 lab[3]={T_POWER,T_LONGER,T_NOW};
    for(int i=0;i<3;i++){int y=34+59*i;bar(192,y,y+44,col[i]);text(F_TXT,203,y+11,LEFT,WORD(lab[i]),C_GRAY,C_BG);if(i)fill(191,y-9,315,y-8,C_LINE);}
    start_hint(lang,on);
    for(int i=0;i<2;i++){int me=(i==0)==over;u32 c=me?C_TEAL_BG:C_ROW;u8 g[2]={i?'<':'>',0};box(192+64*i,212,250+64*i,235,c,C_BG);text(F_UNIT,221+64*i,230,CENTER,g,me?C_TEAL:C_GRAY,c);}
  }
  count_draw(&h->c,&count_ring,lang,st==1?T_WATCH:T_OFFIN,s,on?t:0,on?C_TEXT:C_GRAY,on?C_TEAL:C_GRAY,all||st!=h->state);
  h->state=st;
  b[0]=over?'>':'<';b[1]=' ';put_int(b+2,lim,1,0);value(&h->val[0],&h->un[0],203,76,b,WORD(T_W),C_TEXT,C_ORANGE,C_BG,all);
  put_int(b,over?B_HOURS:A_MIN,1,0);value(&h->val[1],&h->un[1],203,135,b,WORD(over?T_HOUR:T_MIN),C_TEXT,C_TEAL,C_BG,all);
  watts(b,WATTS);value(&h->val[2],&h->un[2],203,194,OR_DASH(b),WORD(T_W),C_TEXT,C_GREEN,C_BG,all);
}
typedef struct{count_t c;field t[2];u32 raw;u8 state,relay;}timer_t;
static const u16 timer_at[4][2][2]={{{0x469D,0x8A9},{0,0}},{{0x469F,0x8AB},{0,0}},{{0x469E,0x8AA},{0x46A1,0x8AC}},{{0x46A2,0x8AD},{0x46A3,0x8AE}}};
static u8*clock_text(u8*b,int i,int k){const u16*q=timer_at[i][k];b=put_int(b,B(q[0]),2,0);*b++=':';return put_int(b,B(q[1]),2,0);}
static void __attribute__((noinline)) timer_draw(timer_t*h,int lang,int all){
  u8 b[10];int p=SEL_T,i=p-5,on=running()&&PAGE==p,ph=on&&p>6&&PHASE,rel=RELAY!=0;
  u32 s=on?left_s():total(p),t=total(p);
  if(ph)t=p==7?hm(0x46A1,0x8AC):hm(0x46A3,0x8AE);
  int back=p==6||(p==7&&ph)||(p==8&&!ph),st=on?1+ph:0;
  u32 now=s<<3|st<<1|rel;for(int k=0;k<2;k++)if(timer_at[i][k][0])now=now*61+(u32)hm(timer_at[i][k][0],timer_at[i][k][1]);
  if(!all&&now==h->raw)return;
  h->raw=now;
  if(all){
    for(int k=0;k<4;k++){
      int me=k==i,y=30+33*k;u32 c=me?C_TEAL_BG:C_ROW;box(192,y,314,y+28,c,C_BG);text(F_BOLD,204,y+19,LEFT,WORD(T_TM5+k),me?C_TEAL:C_GRAY,c);
      if(running()&&PAGE==k+5)pic(I_LED,297,y+9,C_TEAL,c);
    }
    static const u8 lab[4][2]={{T_TIME,0},{T_TIME,0},{T_TON,T_TOFF},{T_TWAIT,T_TWORK}};static const u32 col[4][2]={{C_RED,0},{C_GREEN,0},{C_GREEN,C_RED},{C_RED,C_GREEN}};
    for(int k=0;k<2;k++)if(lab[i][k]){int x=192+65*k;bar(x,169,206,col[i][k]);text(F_TXT,x+8,180,LEFT,WORD(lab[i][k]),C_GRAY,C_BG);}
    start_hint(lang,on);
  }
  count_draw(&h->c,&count_ring,lang,back?T_ONIN:T_OFFIN,s,on?t:0,on?C_TEXT:C_GRAY,on?C_TEAL:C_GRAY,all||st!=h->state);
  h->state=st;
  for(int k=0;k<2;k++)if(timer_at[i][k][0]){clock_text(b,i,k);show(&h->t[k],F_UNIT,200+65*k,203,LEFT,b,C_TEXT,C_BG,all);}
  if(all||rel!=h->relay){h->relay=rel;u32 c=rel?C_GREEN:C_RED;fill(192,214,315,236,C_BG);pic(I_LED,194,219,c,C_BG);text(F_PILL,208,228,LEFT,WORD(rel?T_ON:T_OFF),c,C_BG);}
}
