// Drawing for the new screens. No global variables: everything that has to be remembered lives on the stack of the page.
#include "fw.h"
#include "font.h"
#define RGB(r,g,b) ((r)>>3<<11|(g)>>2<<5|(b)>>3)
#define C_BG RGB(0,4,8)
#define C_TEXT 0xFFFF
#define C_GRAY RGB(124,142,157)
#define C_LIGHT RGB(214,220,228)
#define C_DIM RGB(56,66,80)
#define C_ROW RGB(16,20,24)
#define C_LINE RGB(20,24,28)
#define C_TRACK RGB(24,32,41)
#define C_TEAL RGB(24,210,197)
#define C_YELLOW RGB(255,213,58)
#define C_GREEN RGB(91,229,125)
#define C_ORANGE RGB(255,159,66)
#define C_AMBER RGB(255,184,32)
#define C_RED RGB(255,82,79)
#define C_GREEN_BG RGB(8,56,41)
#define C_YELLOW_BG RGB(57,48,8)
#define C_RED_BG RGB(74,16,24)
#define C_TEAL_BG RGB(8,60,57)
enum{LEFT,CENTER,RIGHT};
typedef struct{s16 x,end;u8 s[24];}field;       // what is on the panel now
static u32 mix(u32 bg,u32 fg,u32 a){              // a 0..32
  bg=(bg|bg<<16)&0x07E0F81F;fg=(fg|fg<<16)&0x07E0F81F;bg=(bg+((fg-bg)*a>>5))&0x07E0F81F;return (bg|bg>>16)&0xFFFF;
}
// Everything is painted with a window and its points or with a filled rectangle. For the screenshot they go to a strip of three rows in the memory.
#define STRIP ((u16*)0x2F90)
#define ROWS 3
static void __attribute__((noinline)) cap_window(int x0,int y0,int x1,int y1){capture*c=cap;c->x0=c->x=x0;c->x1=x1;c->y1=y1;c->y=y0;}
static void __attribute__((noinline)) cap_pixel(u32 v){
  capture*c=cap;int y=c->y-c->top,x=c->x;if((u32)y<ROWS&&(u32)x<320)STRIP[y*320+x]=v;
  if(x<c->x1)c->x=x+1;else{c->x=c->x0;c->y++;}
}
static void __attribute__((noinline)) cap_fill(int x0,int y0,int x1,int y1,u32 v){
  int t=cap->top;if(y0<t)y0=t;if(y1>t+ROWS)y1=t+ROWS;if(x0<0)x0=0;if(x1>320)x1=320;
  for(;y0<y1;y0++){volatile u16*p=STRIP+(y0-t)*320;for(int x=x0;x<x1;x++)p[x]=v;}
}
#define lcd_window(a,b,c,d) (cap->on?cap_window(a,b,c,d):fw_window(a,b,c,d))
#define lcd_pixel(v) (cap->on?cap_pixel(v):fw_pixel(v))
static void fill(int x0,int y0,int x1,int y1,u32 c){if(x1>x0&&y1>y0){if(cap->on)cap_fill(x0,y0,x1,y1,c);else lcd_fill(x0,y0,x1,y1,c);}}
static const glyph*find(const font*f,u32 c){
  const glyph*g=glyphs+f->first;int a=0,b=f->n-1;
  while(a<b){int m=(a+b)>>1;if(g[m].code<c)a=m+1;else b=m;}
  return g+a;
}
static void ramp(u16*t,u32 fg,u32 bg){for(u32 i=0;i<16;i++)t[i]=mix(bg,fg,i*35>>4);}
static void cell(const glyph*g,int x0,int y0,int x1,int y1,int gx,int gy,const u16*t){   // the whole cell in one go: no flicker
  const u8*p=bits+g->at;int w=g->w,h=g->h;u32 n=0;
  if(x1<=x0)return;
  if(cap->on){int t=cap->top;if(y0<t)y0=t;if(y1>t+ROWS)y1=t+ROWS;if(y1<=y0)return;}
  lcd_window(x0,y0,x1-1,y1-1);
  for(int y=y0-gy;y<y1-gy;y++)for(int x=x0-gx;x<x1-gx;x++){
    u32 v=0;
    if((u32)y<(u32)h&&(u32)x<(u32)w){n=(u32)(y*w+x);v=p[n>>1];v=n&1?v&15:v>>4;}
    lcd_pixel(t[v]);
  }
}
static int width(int f,const u8*s){int w=0;for(;*s;s++)w+=find(&fonts[f],*s)->adv;return (w+7)>>3;}
// text whose characters are repainted only where they changed
static void __attribute__((noinline)) show(field*o,int f,int x,int base,int align,const u8*s,u32 fg,u32 bg,int force){
  const font*q=&fonts[f];u16 t[16];int w=width(f,s),y0=base-q->top,y1=base+q->bot;
  if(align==CENTER)x-=w>>1;if(align==RIGHT)x-=w;
  int a=x<<3,b=o->x<<3,same=!force,ox=o->x,oe=o->end,i=0;ramp(t,fg,bg);
  if(force){ox=oe=x;}
  o->x=x;
  for(;s[i]&&i<23;i++){
    const glyph*g=find(q,s[i]);int xa=a>>3,xb=(a+g->adv)>>3,keep=0;
    if(same&&!o->s[i])same=0;
    if(same){if(a==b&&o->s[i]==s[i])keep=1;b+=find(q,o->s[i])->adv;}
    if(!keep)cell(g,xa,y0,xb,y1,xa+g->x,base-g->y,t);
    a+=g->adv;o->s[i]=s[i];
  }
  o->s[i]=0;o->end=a>>3;
  fill(ox,y0,x<oe?x:oe,y1,bg);fill(o->end>ox?o->end:ox,y0,oe,y1,bg);
}
static int text(int f,int x,int base,int align,const u8*s,u32 fg,u32 bg){field o;show(&o,f,x,base,align,s,fg,bg,1);return o.end;}
static void pic(int i,int x,int y,u32 fg,u32 bg){const glyph*g=glyphs+fonts[F_ICON].first+i-1;u16 t[16];ramp(t,fg,bg);cell(g,x,y,x+g->w,y+g->h,x,y,t);}
static u8*put_int(u8*p,u32 v,int digits,int dec){       // v with a point before the last dec digits; at least that many digits
  u8 b[10];int n=0;
  do{b[n++]='0'+v%10;v/=10;}while(v||n<digits||n<=dec);
  while(n){if(n==dec)*p++='.';*p++=b[--n];}
  *p=0;return p;
}
static const s16 sine[]={0,286,572,857,1143,1428,1713,1997,2280,2563,2845,3126,3406,3686,3964,4240,4516,4790,5063,5334,5604,5872,6138,6402,6664,6924,7182,7438,7692,7943,8192,8438,8682,8923,9162,9397,9630,9860,10087,10311,10531,10749,10963,11174,11381,11585,11786,11982,12176,12365,12551,12733,12911,13085,13255,13421,13583,13741,13894,14044,14189,14330,14466,14598,14726,14849,14968,15082,15191,15296,15396,15491,15582,15668,15749,15826,15897,15964,16026,16083,16135,16182,16225,16262,16294,16322,16344,16362,16374,16382,16384};
static int sin14(int a){                                // a in 1/4 of a degree, result * 16384
  int n=0;while(a>=1440)a-=1440;while(a<0)a+=1440;if(a>=720){a-=720;n=1;}if(a>360)a=720-a;
  int k=a>>2,r=a&3,v=sine[k];if(r)v+=(sine[k+1]-v)*r>>2;return n?-v:v;
}
#define cos14(a) sin14((a)+360)
static u32 root(u32 v){u32 r=0;for(u32 b=1u<<(v<0x40000?16:22);b;b>>=2){if(v>=r+b){v-=r+b;r=(r>>1)+b;}else r>>=1;}return r;}
// ring: centre, radii and width in 1/16 of a pixel, angles in 1/4 of a degree clockwise from 3 o'clock
typedef struct{int cx,cy,ro,ri,from,to;u32 track,col,bg;int caps;}ring;
static int inside(int x,int y,int ax,int ay,int bx,int by,int wide){   // between two directions
  int p=ax*y-ay*x>=0,q=x*by-y*bx>=0;return wide?p||q:p&&q;
}
// paints the part of the ring in the rectangle; the value part ends at angle v
static void __attribute__((noinline)) ring_part(const ring*r,int v,int x0,int y0,int x1,int y1){
  int sx=cos14(r->from)>>4,sy=sin14(r->from)>>4,ex=cos14(r->to)>>4,ey=sin14(r->to)>>4,vx=cos14(v)>>4,vy=sin14(v)>>4;
  int mid=(r->ro+r->ri)>>1,cr=(r->ro-r->ri)>>1,ro=(r->ro>>4)+1,ri=(r->ri>>4)-1;
  int scx=sx*mid>>10,scy=sy*mid>>10,ecx=ex*mid>>10,ecy=ey*mid>>10,vcx=vx*mid>>10,vcy=vy*mid>>10;      // ends, 1/16
  int wide=r->to-r->from>720,vwide=v-r->from>720,has=v>r->from;
  int so=((r->ro>>4)-1),si=((r->ri>>4)+2),full1=so*so,full0=si*si,mm=(mid*mid)>>8;
  if(cap->on){int t=cap->top;if(y0<t)y0=t;if(y1>t+ROWS-1)y1=t+ROWS-1;}
  for(int y=y0;y<=y1;y++){
    int dy=y-r->cy,m=ro*ro-dy*dy;if(m<0)continue;
    int out=(int)root(m),k=ri*ri-dy*dy,in=k>0?(int)root(k):-1;
    for(int side=0;side<2;side++){
      int a,b;
      if(in<0){if(side)break;a=-out;b=out;}else if(side){a=in;b=out;}else{a=-out;b=-in;}
      a+=r->cx;b+=r->cx;if(a<x0)a=x0;if(b>x1)b=x1;if(a>b)continue;
      lcd_window(a,y,b,y);
      for(int x=a;x<=b;x++){
        int dx=x-r->cx,d2=dx*dx+dy*dy,c,t,u=0;
        if(d2>=full0&&d2<=full1)c=16;
        else{                              // near an edge the distance to it is (d*d-R*R)/2R, no square root
          if(d2<mm){c=8+((d2<<8)-r->ri*r->ri)/(2*r->ri);}else c=8-((d2<<8)-r->ro*r->ro)/(2*r->ro);
          c=c<0?0:c>16?16:c;
        }
        #define CAP(px,py) ({int qx=(dx<<4)-(px),qy=(dy<<4)-(py),z=qx*qx+qy*qy,w=0;if(z<(cr+8)*(cr+8)){w=z<(cr-8)*(cr-8)?16:cr+8-(int)root(z);if(w>16)w=16;}w;})
        int iv=c&&has&&inside(dx,dy,sx,sy,vx,vy,vwide);if(iv&&c==16){lcd_pixel(r->col);continue;}            // most of the points
        t=c&&inside(dx,dy,sx,sy,ex,ey,wide)?c:0;
        if(!t&&r->caps){t=CAP(scx,scy);if(t<16){int w=CAP(ecx,ecy);if(w>t)t=w;}}
        if(has&&t){
          u=iv?16:0;
          if(!u&&r->caps){u=CAP(vcx,vcy);if(u<16){int w=CAP(scx,scy);if(w>u)u=w;}}
        }
        u32 col=u==16?r->col:u?mix(r->track,r->col,u*2):r->track;
        lcd_pixel(t==16?col:t?mix(r->bg,col,t*2):r->bg);
      }
    }
  }
}
static void __attribute__((noinline)) ring_move(const ring*r,int old,int v){        // the value went from angle old to v: repaint what is between them
  int mid=(r->ro+r->ri)>>5,cr=((r->ro-r->ri)>>5)+2,a=old<v?old:v,end=old<v?v:old,q;
  for(;;a=q){
    q=a+64<end?a+64:end;int x0=999,y0=999,x1=-999,y1=-999;
    for(int i=0;i<=2;i++){
      int g=i?i==1?q:(a+q)>>1:a,x=r->cx+(cos14(g)*mid>>14),y=r->cy+(sin14(g)*mid>>14);
      if(x-cr<x0)x0=x-cr;if(x+cr>x1)x1=x+cr;if(y-cr<y0)y0=y-cr;if(y+cr>y1)y1=y+cr;
    }
    ring_part(r,v,x0,y0,x1,y1);
    if(q>=end)break;
  }
}
