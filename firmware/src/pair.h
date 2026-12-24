// Adding a phone, its login and its messages. ble_step() is called in every pass, also on the screen of the protection.
// The order and the sums are those of PROTOCOL.md, 3...7. A code is good for one attempt: whatever goes wrong after the first round makes a new one.
#define ble_state FN(0x1E01A1A,void(*)(int,int))
#define ble_command FN(0x1E2A784,int(*)(int,int,int,int))
#define PAIR_TIME 120
static void answer(u8*b,int n){rx_clear();ble_out(b,n);}             // the next message may come at once
static void pair_new(void){
  safe*s=SAFE;u32 v;do noise((u8*)&v,4);while(v>=4294000000u);
  s->code=v%1000000;noise(s->secret,32);curve_begin(&s->u.x,0);s->keys=1;s->round=0;s->left=PAIR_TIME;
}
static void pair_bad(void){safe*s=SAFE;if(s->win!=W_OPEN)return;if(++s->errs>=3){s->win=W_FAIL;return;}s->again=1;pair_new();}
// the end of an attempt, whatever the reason: after the first round the phone may know a part of the code
static void gone(void){safe*s=SAFE;int l=s->link;s->link=L_NEW;s->burst=0;rx_clear();if((l>L_COMMIT&&l<=L_CONFIRM)||(l==L_COMMIT&&s->round))pair_bad();}
static void __attribute__((noinline)) ble_drop(void){safe*s=SAFE;if(s->con){ble_state(s->con,4);ble_command(31,2,s->con,19);}s->drop=5;gone();}      // the firmware waits for the next phone itself
static void pair_open(void){safe*s=SAFE;ble_drop();wipe(&s->u,sizeof s->u);s->win=W_OPEN;s->errs=s->again=0;pair_new();}
static void pair_close(void){safe*s=SAFE;int open=s->win==W_OPEN;s->win=W_NONE;if(open)ble_drop();if(s->link<L_LOGIN){wipe(&s->u,sizeof s->u);}wipe(s->secret,144+4);s->keys=0;}
static int phone_forget(void){u8 k[32];wipe(k,32);store_write(KEY_ID,k,32);SAFE->known=0;ble_drop();return !phone_known();}
static void refuse(int code){                                       // the reason and the end; the link stays for a moment so that the reason gets there
  safe*s=SAFE;u8 b[3];b[1]=0xFF;b[2]=code;if(ble_fits(s->con,2))ble_out(b,2);
  s->drop=2;gone();
}
static void commit(u8*out,const u8*nonce,const u8*a,const u8*b){
  safe*s=SAFE;u8 r=0x80|(s->code>>s->round&1);part p[4]={{"S1BW-c",6},{a,32},{b,32},{&r,1}};mac(out,nonce,16,p,4);
}
static const u8*side(int phone){return (const u8*)(phone?"phone":"device");}
// 0 done, -1 not yet, otherwise the reason of the refusal
static int __attribute__((noinline)) pair_message(u8*p,int n){
  safe*s=SAFE;u8 b[36];int t=p[0];
  if(t==0x10){
    if(s->link!=L_READY||n!=33)return 6;if(s->win!=W_OPEN)return 3;if(s->keys<2)return -1;
    copy(s->pkp,p+1,32);curve_begin(&s->u.x,s->pkp);s->keys=3;s->round=0;s->link=L_COMMIT;
    b[1]=0x90;copy(b+2,s->pkd,32);answer(b,33);return 0;
  }
  if(s->win!=W_OPEN)return 3;
  if(t==0x11){
    if(s->link!=L_COMMIT||n!=34||p[1]!=s->round)return 6;
    copy(s->cp,p+2,32);noise(s->nd,16);s->link=L_NONCE;b[1]=0x91;b[2]=s->round;commit(b+3,s->nd,s->pkd,s->pkp);answer(b,34);return 0;
  }
  if(t==0x12){
    if(s->link!=L_NONCE||n!=18||p[1]!=s->round)return 6;
    commit(b,p+2,s->pkp,s->pkd);if(differ(b,s->cp,32))return 4;
    b[1]=0x92;b[2]=s->round;copy(b+3,s->nd,16);
    s->link=L_COMMIT;if(++s->round==20){copy(s->cp,p+2,16);copy(s->cp+16,s->nd,16);s->link=L_CONFIRM;}answer(b,18);return 0;
  }
  if(s->link!=L_CONFIRM||n!=17)return 6;if(s->keys<4)return -1;
  // cp: the two last nonces, now the place of the salt
  u8 k[64];u32 c=s->code;const u8*dh=(const u8*)s->u.x.x2;
  wipe(b,32);if(!differ(b,dh,32))return 5;
  {part q[3]={{"S1BW-BT pair v1",15},{s->pkp,32},{s->pkd,32}};hkdf(k,s->cp,32,dh,q,3);}
  b[0]=c>>24;b[1]=c>>16;b[2]=c>>8;b[3]=c;copy(s->nd,b,4);
  part q[4]={{side(1),5},{s->pkp,32},{s->pkd,32},{s->nd,4}};mac(b,k+32,32,q,4);
  int bad=5;
  if(!differ(b,p+1,16)){
    store_write(KEY_ID,k,32);s->known=0;u8*back=b;
    if(key_get(back)&&!differ(back,k,32)){
      q[0].p=side(0);q[0].n=6;mac(b+2,k+32,32,q,4);b[1]=0x93;
      s->win=W_DONE;s->link=L_READY;s->age=0;s->round=0;s->keys=0;wipe(s->secret,144);answer(b,17);bad=0;
    }else s->win=W_FAIL;
  }
  wipe(k,64);return bad;
}
static int __attribute__((noinline)) login_message(u8*p,int n){
  safe*s=SAFE;
  if(p[0]==0x20){
    u8 k[32],b[34],z[32];if(s->link!=L_READY||n!=17)return 6;if(s->win==W_OPEN)return 7;if(!key_get(k))return 2;
    copy(z,p+1,16);noise(z+16,16);copy(b+2,z+16,16);b[1]=0xA0;
    {part q[2]={{side(0),6},{z,32}};u8 d[32];mac(d,k,32,q,2);copy(b+18,d,16);
     q[0].p=side(1);q[0].n=5;q[1].p=z+16;q[1].n=16;part w[3]={q[0],q[1],{z,16}};mac(d,k,32,w,3);copy(s->u.s.want,d,16);}
    {part q[1]={{"S1BW-BT session v1",18}};hkdf(s->u.s.in,z,32,k,q,1);}       // first the key of the phone, then ours
    s->u.s.ntx=s->u.s.nin=0;wipe(k,32);s->link=L_LOGIN;answer(b,33);return 0;
  }
  if(s->link!=L_LOGIN||n!=17)return 6;if(differ(p+1,s->u.s.want,16))return 5;
  s->link=L_IN;s->age=0;s->burst=7;rx_clear();return 0;
}
// 30: a command. The answers are written over the datapoints that have been done, so that there is no second buffer on the stack
static void __attribute__((noinline)) reply(int req,const u8*p,int n){blemsg m;ble_begin(&m,0x81,req);while(n--)ble_byte(&m,*p++);rx_clear();ble_seal(&m);}
static int __attribute__((noinline)) command(u8*p,int n){
  safe*s=SAFE;if(s->link!=L_IN||n<23)return 6;
  u32 c=(u32)p[1]<<24|p[2]<<16|p[3]<<8|p[4];if(c!=s->u.s.nin||seal(p,n-21,s->u.s.in,c,1))return 5;
  s->u.s.nin=c+1;s->age=0;n-=21;p+=5;
  int cmd=p[0],req=p[1],k=0;p+=2;n-=2;u8*o=p,*q=p;
  if(cmd==1){
    for(int left=n;left;){int l=left<4?left:4+(q[2]<<8|q[3]);if(left<5||l>left)return 6;q+=l;left-=l;}      // all of it is right or nothing is done
    for(q=p;q<p+n;){int l=q[2]<<8|q[3],id=q[0],e=dp_set(q,l);q+=4+l;o[k++]=id;o[k++]=e;}
    s->burst=7;
  }else if(cmd==2)s->burst=7;else if(cmd!=3)return 6;
  reply(req,o,k);return 0;
}
static void __attribute__((noinline)) ble_step(void){
  safe*s=SAFE;int con=BT_SET==1?ble_con():0,tick=s->sec!=SECONDS;s->sec=SECONDS;
  if(tick&&s->win==W_OPEN&&!--s->left){s->win=W_TIME;if(s->con)refuse(3);}
  if(con!=s->con){                                                  // somebody has come or gone
    s->con=con;s->age=s->drop=0;cap->turn=0;gone();if(s->win!=W_OPEN)wipe(&s->u,sizeof s->u);
    return;
  }
  if(s->win==W_OPEN&&s->u.x.busy&&!cap->req){
    curve_run(&s->u.x,s->secret,4);
    if(!s->u.x.busy){if(s->keys==1)copy(s->pkd,s->u.x.x2,32);s->keys++;}
  }
  if(!con)return;
  if(s->drop){rx_clear();if(tick&&!--s->drop)ble_drop();return;}
  if(tick&&++s->age>(s->link==L_IN?30:s->win==W_OPEN&&s->link>=L_COMMIT?PAIR_TIME:10)){ble_drop();return;}
  if(s->bad){refuse(6);return;}
  if(s->link==L_IN&&s->burst){int g=s->burst-1;if(g==0||ble_fits(con,200)){if(ble_values(g))s->burst--;}return;}
  if(!s->full||!ble_fits(con,200))return;
  u8*p=s->rx;int n=s->rn,t=p[0],e=6;
  if(t==0x30){                                                      // a frame of the module that has come only in part is waited for, but not for ever
    if(RX_LEFT&&++s->hold<30)return;
    s->hold=0;RX_LEFT=0;e=command(p,n);
  }
  else if(cap->req)return;                                          // the long sums wait until the screenshot is over
  else if(t==1){if(s->link==L_NEW&&n==2){if(p[1]!=1)e=1;else{u8 b[4];b[1]=0x81;b[2]=1;b[3]=phone_known()|(s->win==W_OPEN)<<1;s->link=L_READY;answer(b,3);e=0;}}}
  else if(t>=0x10&&t<=0x13)e=pair_message(p,n);
  else if(t==0x20||t==0x21)e=login_message(p,n);
  if(e>0)refuse(e);
}
// "Add a phone": the code, what is going on and the time that is left. M closes it, and the code is good no more.
typedef struct{field left;u8 win,step,sec,blue;u32 code;}pair_t;
static void __attribute__((noinline)) paint_pair(pair_t*h,int all){
  safe*s=SAFE;int lang=LANG==1,step=s->win==W_OPEN?s->link>=L_COMMIT?2:s->again:0;
  if(s->win!=h->win||s->code!=h->code)all|=1;
  if(all){
    if(all&2){fill(0,0,320,240,C_BG);text(F_BOLD,8,17,LEFT,WORD(T_PAIR),C_TEAL,C_BG);keycap(8,231,k_m,WORD(T_CLOSE),C_GRAY,C_TRACK,C_LIGHT,C_BG);}
    fill(0,40,320,205,C_BG);h->win=s->win;h->code=s->code;
    if(s->win==W_OPEN){
      u8 b[8];text(F_TXT,160,66,CENTER,WORD(T_PCODE),C_LIGHT,C_BG);
      put_int(b,s->code/1000,3,0);text(F_BIG,150,126,RIGHT,b,C_TEXT,C_BG);put_int(b,s->code%1000,3,0);text(F_BIG,170,126,LEFT,b,C_TEXT,C_BG);
    }else text(F_BOLD,160,120,CENTER,WORD(s->win==W_DONE?T_PDONE:s->win==W_TIME?T_PTIME:T_PEND),s->win==W_DONE?C_GREEN:C_YELLOW,C_BG);
  }
  if(s->win!=W_OPEN)return;
  if(all||step!=h->step){h->step=step;fill(0,146,320,170,C_BG);text(F_TXT,160,162,CENTER,WORD(step==2?T_PWORK:step?T_PBAD:T_PWAIT),step==1?C_YELLOW:C_TEAL,C_BG);}
  if(all||s->left!=h->sec){u8 b[8],*p=put_int(b,s->left/60,1,0);h->sec=s->left;*p++=':';put_int(p,s->left%60,2,0);show(&h->left,F_BOLD,160,194,CENTER,b,C_GRAY,C_BG,all);}
}
static void shot_pair(void*p){pair_t h;(void)p;h.win=255;paint_pair(&h,2);}
static int __attribute__((noinline)) pair_screen(u8*view){
  pair_t h;h.win=255;int all=2,ev=0,idle=0;
  if(BT_SET!=1){BT_SET=1;settings_save(1);report_own();}
  pair_open();
  for(;;){
    paint_pair(&h,all);all=0;
    u8 k=KEY;KEY=0;if(k==3||k==4)break;
    if(SLEEP_S)SLEEP_LEFT=SLEEP_S;                                   // the code stays on the screen
    ev=pass(view);if(cap->req&&!ev)ev=shot(shot_pair,0,view);
    if(ev==EV_REDRAW){all=2;ev=0;}if(ev)break;
    os_delay(1);if(SAFE->win!=W_OPEN&&++idle>400)break;
  }
  pair_close();return ev;
}
