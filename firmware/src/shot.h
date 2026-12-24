// Screenshot: the module asks for it with the frame 0x60 {1}, the picture goes to it as raw datapoint 200, see ESPHome/components/atorch_screen.
// There is no copy of the screen in the memory, so the screen is drawn once more into a strip of three rows, eighty times,
// and packed into PNG on the way. The measuring, the protection and the timers go on between the strips.
#define PREV ((volatile u8*)0x3990)         // numbers of the colours in the row above
#define PAL ((volatile u16*)0x3AD0)         // 256 colours
#define COPY1 0x51D0                        // settings 0x8A0..0x9A3
#define COPY2 0x52D4                        // state 0x4680..0x47C3
#define CHUNK 192
#define HEAD 821                            // PNG up to the packed data: signature, IHDR, PLTE, length and name of IDAT
typedef void(*paint_f)(void*);
typedef struct{u32 bits,crc,a,b;int nb,n,off,fail,ev;u8*view;u8 out[CHUNK];}pack;
static void __attribute__((noinline)) say(int kind,int off,const u8*d,int n){
  u8 f[CHUNK+16];u32 s=0;int l=n+7;f[0]=0x55;f[1]=0xAA;f[2]=3;f[3]=7;f[4]=0;f[5]=l;f[6]=200;f[7]=0;f[8]=0;f[9]=n+3;f[10]=kind;f[11]=off>>8;f[12]=off;
  for(int i=0;i<n;i++)f[13+i]=((volatile const u8*)d)[i];
  for(int i=0;i<n+13;i++)s+=f[i];
  f[n+13]=s;u32 dev=*(volatile u32*)(0x4680+356);if(dev)FN(*(volatile u32*)(dev+20),int(*)(const u8*,int))(f,n+14);
}
static void send(pack*e,int kind,int off,const u8*d,int n){        // waits for the answer, up to five attempts
  if(e->fail)return;
  for(int t=0;t<5;t++){
    cap->ack=-1;say(kind,off,d,n);
    for(int i=0;i<25;i++){
      if(e->view){int v=pass(e->view);if(v){e->ev=v;e->fail=1;return;}}else{measure();if(KEY)e->fail=1;}
      if(KEY)e->fail=1;                      // a key is more important
      if(e->fail)return;
      if(*(volatile int*)&cap->ack==(kind<<16|off))return;
      os_delay(1);
    }
  }
  e->fail=1;
}
static void flush(pack*e){if(e->n){send(e,1,e->off,e->out,e->n);e->off+=e->n;e->n=0;}}
static void byte(pack*e,u32 v){
  static const u32 t[16]={0,0x1DB71064,0x3B6E20C8,0x26D930AC,0x76DC4190,0x6B6B51F4,0x4DB26158,0x5005713C,0xEDB88320,0xF00F9344,0xD6D6A3E8,0xCB61B38C,0x9B64C2B0,0x86D3D2D4,0xA00AE278,0xBDBDF21C};
  u32 c=e->crc^(v&255);c=c>>4^t[c&15];c=c>>4^t[c&15];e->crc=c;e->out[e->n]=v;if(++e->n==CHUNK)flush(e);
}
static void four(pack*e,u32 v){for(int i=24;i>=0;i-=8)byte(e,v>>i);}
static void name(pack*e,u32 v){e->crc=~0u;four(e,v);}
static void bits_(pack*e,u32 v,int n){e->bits|=v<<e->nb;e->nb+=n;while(e->nb>=8){byte(e,e->bits&255);e->bits>>=8;e->nb-=8;}}
static void huff(pack*e,u32 v,int n){u32 r=0;for(int i=0;i<n;i++)r|=(v>>i&1)<<(n-1-i);bits_(e,r,n);}
static void symbol(pack*e,int s){if(s<144)huff(e,0x30+s,8);else if(s<256)huff(e,0x190+s-144,9);else if(s<280)huff(e,s-256,7);else huff(e,0xC0+s-280,8);}
static void match(pack*e,int len,int above){                        // the same as one point or as one row before
  int l=len-3,x=0;
  if(len==258)symbol(e,285);else if(l<8)symbol(e,257+l);else{while(l>>x>7)x++;symbol(e,257+4*x+(l>>x));bits_(e,l&((1<<x)-1),x);}
  if(above){huff(e,16,5);bits_(e,321-257,7);}else huff(e,0,5);
}
static int colour(u32 c){
  if(c==0xFFFF)return 255;
  u32 h=(c*40503>>8)&255;
  for(int i=0;i<256;i++,h=(h+1)&255)if(h!=255){if(PAL[h]==c)return h;if(PAL[h]==0xFFFF){PAL[h]=c;return h;}}
  int best=0,m=1<<30;for(int i=0;i<256;i++){u32 p=PAL[i];int r=(int)(p>>11)-(int)(c>>11),g=(int)(p>>5&63)-(int)(c>>5&63),b=(int)(p&31)-(int)(c&31),d=4*r*r+g*g+4*b*b;if(d<m)m=d,best=i;}
  return best;                               // more than 255 colours: the closest one
}
static void __attribute__((noinline)) row_out(pack*e,volatile u8*c,volatile const u8*up){     // one row: a zero (no filter) and 320 numbers
  u32 a=e->a,b=e->b+a;int p=0;
  for(int i=0;i<320;i++){a+=c[i];b+=a;}
  e->a=a%65521;e->b=b%65521;
  #define Q(r,i) ((i)?(r)[(i)-1]:0)
  while(p<321&&!e->fail){
    int n=0,m=0;
    if(up)while(p+n<321&&n<258&&Q(c,p+n)==Q(up,p+n))n++;
    if(p&&n<258)while(p+m<321&&m<258&&Q(c,p+m)==Q(c,p-1))m++;
    if(n>=3&&n+1>=m){match(e,n,1);p+=n;}else if(m>=3){match(e,m,0);p+=m;}else{symbol(e,Q(c,p));p++;}
  }
}
// draw paints the whole screen; view 0: the alarm, where only the measuring goes on. Returns what has to be shown next, as pass() does
static int __attribute__((noinline)) shot(paint_f draw,void*arg,u8*view){
  
  pack e;volatile u8*up=0;e.bits=0;e.nb=0;e.n=0;e.fail=e.ev=0;e.view=view;e.a=1;e.b=0;e.off=HEAD;
  for(int i=0;i<0x104;i++)*(volatile u8*)(COPY1+i)=*(volatile u8*)(0x8A0+i);
  for(int i=0;i<0x144;i++)*(volatile u8*)(COPY2+i)=*(volatile u8*)(0x4680+i);
  for(int i=0;i<256;i++)PAL[i]=0xFFFF;
  send(&e,0,0,0,0);
  name(&e,0x49444154);e.n=0;                 // the name IDAT counts in the sum, it is sent with the head
  byte(&e,0x78);byte(&e,0x01);bits_(&e,3,3);
  for(int top=0;top<240&&!e.fail;top+=ROWS){
    capture*c=cap;c->top=top;c->s1=COPY1-0x8A0;c->s2=COPY2-0x4680;c->on=1;
    draw(arg);
    c->on=0;c->s1=c->s2=0;
    for(int y=0;y<ROWS;y++){
      volatile u16*s=STRIP+y*320;volatile u8*d=(volatile u8*)s;u32 was=0x10000;int k=0;
      for(int x=0;x<320;x++){u32 v=s[x];if(v!=was){was=v;k=colour(v);}d[x]=k;}
      row_out(&e,d,up);up=d;
    }
    for(int x=0;x<320;x++)PREV[x]=up[x];
    up=PREV;
  }
  symbol(&e,256);if(e.nb)bits_(&e,0,8-e.nb);
  four(&e,e.b<<16|e.a);
  int len=e.off+e.n-HEAD;
  four(&e,~e.crc);four(&e,0);name(&e,0x49454E44);four(&e,~e.crc);flush(&e);
  int all=e.off;e.off=0;
  four(&e,0x89504E47);four(&e,0x0D0A1A0A);four(&e,13);name(&e,0x49484452);four(&e,320);four(&e,240);byte(&e,8);byte(&e,3);byte(&e,0);byte(&e,0);byte(&e,0);four(&e,~e.crc);
  four(&e,768);name(&e,0x504C5445);
  for(int i=0;i<256;i++){u32 v=PAL[i],r=v>>11,g=v>>5&63,b=v&31;byte(&e,r<<3|r>>2);byte(&e,g<<2|g>>4);byte(&e,b<<3|b>>2);}
  four(&e,~e.crc);four(&e,len);name(&e,0x49444154);flush(&e);
  send(&e,2,all,0,0);
  if(e.fail)say(3,0,0,0);
  cap->req=0;return e.ev;
}
// called by the firmware for the frame 0x60 of the module: p = the frame
void module_frame(const u8*p){int n=p[4]<<8|p[5];if(n>=1&&p[6]==1)cap->req=1;else if(n>=4&&p[6]==2)cap->ack=p[7]<<16|p[8]<<8|p[9];}      // shorter frames are not ours
static void shot_off(void){wipe(SAFE,sizeof(safe));cap->tap_on=cap->turn=cap->on=cap->s1=cap->s2=cap->req=cap->bt=cap->lost=cap->off=cap->good=cap->warn=cap->next=cap->calm=cap->seen=cap->wait=0;cap->kept=cap->paid=cap->from=cap->at=cap->rest=0;cap->ran=cap->chip=0;}
