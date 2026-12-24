// Bluetooth LE, test2: one phone, paired with the code on the screen; everything else is refused. PROTOCOL.md says how the messages look.
// The phone writes to FFE2 (or FFE1), the answers are the notifications of FFE1. A part of a message begins with 0x80 first, 0x40 last, number.
#include "crypto.h"
#define BLE_VALUE 82                                                // FFE1
#define BLE_CCC 83
#define BLE_MAX 182                                                 // place for the head of the part, 30, number, data, tag
#define ble_con FN(0x1E029A6,int(*)(void))                         // 0 = nobody
#define ble_wanted FN(0x1E04604,int(*)(int,int))                   // the phone has switched the notifications on
#define ble_room FN(0x1E0476A,int(*)(int,int))                     // 1 = so many bytes can be queued
#define ble_send FN(0x1E0478E,void(*)(int,int,const u8*,int,int))  // copies the bytes, does not wait
#define ATT_STATE W32(0x25D8)                                      // of the stack: at +96 eight pairs {handle<<6, bytes in one notification}
#define TUYA_DATA ((volatile u8*)0x4BBE)                           // the frame being made by dp_number and the like
#define TAP_ON 0x5441504F
typedef struct{int n;u8 b[BLE_MAX];}blemsg;                        // b[0] is kept free for the first byte of the part, b[1..5] for the head of the encrypted message
static void ble_byte(blemsg*m,u32 v){if(m->n<BLE_MAX-16)m->b[m->n]=v;m->n++;}
static void ble_dp(blemsg*m,int id,int type,u32 v){
  int l=type==2?4:1;ble_byte(m,id);ble_byte(m,type);ble_byte(m,0);ble_byte(m,l);
  while(l--)ble_byte(m,v>>8*l);
}
// report_group (build.py) and report_own end here: usually the frame goes to the module, while cap->tap_on is set only to the phone
void group_send(int a,int b,int n){                                 // a and b are not used, build.py puts the call where n is ready
  if(cap->tap_on!=TAP_ON){tuya_send(7,3,n);return;}
  blemsg*m=cap->tap;volatile u8*p=TUYA_DATA;
  while(n>=5){
    int id=p[0],l=4+p[3],v=p[4];if(l>n)break;
    if(id==132)v=cap->warn?cap->warn:v;                             // the same corrections as in module_query
    if(id==118)v=PAGE-1;
    if(id!=118||(u32)v<8)for(int i=0;i<l;i++)ble_byte(m,i==4&&l==5?v:p[i]);
    p+=l;n-=l;
  }
}
static void report_own(void);
// What has to be remembered. The strip of the screenshot has become a row shorter for it (ui.h).
enum{W_NONE,W_OPEN,W_DONE,W_FAIL,W_TIME};                           // the window "add a phone"
enum{L_NEW,L_READY,L_COMMIT,L_NONCE,L_CONFIRM,L_LOGIN,L_IN};        // how far the phone has come
typedef struct{
  u8 rx[240];volatile u8 rn,rk,full,bad;                            // the message being received; written by the task of the stack
  union{curve x;struct{u8 in[32],tx[32],want[16];u32 ntx,nin;}s;}u; // pairing: the curve; after the login: the keys of the two directions
  u8 secret[32],pkp[32],pkd[32],nd[16],cp[32];                      // only while a phone is being added
  u32 code;
  u16 con;u8 link,win,left,errs,again,keys,round,age,drop,sec,burst,known,go,hold;
}safe;
#define SAFE ((safe*)0x3710)
typedef char safe_fits[sizeof(safe)<=0x3990-0x3710?1:-1];
#define POOL ((u32*)0x3D50)                                         // for the random numbers, 32 bytes
#define KEY_ID 50                                                   // the place of the key in the settings of the chip
#define store_read FN(0x1E356EE,int(*)(int,void*,int))
#define store_write FN(0x1E357C6,int(*)(int,const void*,int))
#define JL_RAND(i) (*(volatile u32*)(0x1E3B00+4*(i)))
// random bytes: the generator of the chip is not trusted alone, the noise of the measuring and the old values are mixed in
static void __attribute__((noinline)) noise(u8*out,int n){
  u32 b[16],h[8];
  for(int i=0;i<16;i++)b[i]=JL_RAND(i&1)+i;
  b[1]^=W32(0x948);b[3]^=W32(0x94C);b[5]^=W32(0x950);b[7]^=SECONDS;b[9]^=B(0x49CD)|B(0x49D0)<<8|B(0x49D3)<<16;b[11]^=W32(0x954);
  copy(h,POOL,32);sha_block(POOL,(u8*)b);
  if(out){b[0]=~b[0];sha_block(h,(u8*)b);copy(out,h,n);}
  wipe(b,64);wipe(h,32);
}
static int __attribute__((noinline)) key_get(u8*k){u32 v=0;if(store_read(KEY_ID,k,32)!=32)return 0;for(int i=0;i<32;i++)v|=k[i];return v!=0;}
static int phone_known(void){safe*s=SAFE;if(!s->known){u8 k[32];s->known=key_get(k)?1:2;wipe(k,32);}return s->known==1;}
// Called in place of the factory commands FF 55 with everything the phone writes. This is the task of the Bluetooth: it only puts the parts together.
void ble_in(const u8*p,int n){
  safe*s=SAFE;if(s->bad||n<1)return;
  int h=p[0],at=s->rn;if(h&0x80)at=s->rk=0;
  if(s->full||n<2||(h&63)!=s->rk||(!at&&!(h&0x80))||at+n-1>240){s->bad=1;return;}
  copy(s->rx+at,p+1,n-1);s->rn=at+n-1;s->rk++;if(h&0x40)s->full=1;
}
static void rx_clear(void){safe*s=SAFE;s->rn=s->rk=0;s->bad=0;s->full=0;}
static int ble_part(int con){                                       // bytes in one notification
  u32 p=ATT_STATE;if(p)for(int i=0;i<8;i++)if(H(p+96+4*i)>>6==con)return H(p+98+4*i);
  return 20;
}
static int __attribute__((noinline)) ble_fits(int con,int n){int part=ble_part(con)-1;return part>=19&&ble_wanted(con,BLE_CCC)&&ble_room(con,n+(n+part-1)/part);}
static void __attribute__((noinline)) ble_out(u8*p,int n){          // p[0] is free, n bytes after it
  int con=SAFE->con,part=ble_part(con)-1,k=0;
  for(;n>0;p+=part,n-=part,k++){int l=n<part?n:part;p[0]=k|(k?0:0x80)|(l==n?0x40:0);ble_send(con,BLE_VALUE,p,l+1,1);}
}
static void ble_begin(blemsg*m,int cmd,int req){m->n=6;ble_byte(m,cmd);ble_byte(m,req);}
static int __attribute__((noinline)) ble_seal(blemsg*m){            // encrypt and send; 0 = no room, nothing has happened
  safe*s=SAFE;int n=m->n-6;u32 c=s->u.s.ntx;
  if(m->n>BLE_MAX-16||!ble_fits(s->con,n+21))return 0;
  m->b[1]=0x30;for(int i=0;i<4;i++)m->b[2+i]=c>>(24-8*i);
  seal(m->b+1,n,s->u.s.tx,c,0);s->u.s.ntx=c+1;ble_out(m->b,n+21);return 1;
}
static void ble_group(blemsg*m,int g){cap->tap=m;cap->tap_on=TAP_ON;if(g<6)report_group(g);else report_own();cap->tap_on=0;}
// g: 1 the readings, 2..6 the settings, 0 what the phone wants to know once
static int __attribute__((noinline)) ble_values(int g){
  blemsg m;ble_begin(&m,0x82,0);
  if(g)ble_group(&m,g);else{ble_dp(&m,158,1,TIME_OK==3||TIME_OK==4);ble_dp(&m,159,4,WIFI==4?2:WIFI==3);
    ble_dp(&m,150,2,TIER1);ble_dp(&m,151,2,scaled(FL(0x99C),100));ble_dp(&m,152,2,TIER2);ble_dp(&m,153,2,scaled(FL(0x9A0),100));
    ble_dp(&m,154,2,scaled(TRIM_V,1000));ble_dp(&m,155,2,scaled(TRIM_A,1000));ble_dp(&m,156,2,scaled(TRIM_W,1000));}
  if(g==1){
    if(!(KWH>0))ble_dp(&m,123,2,0);if(!(COST>0))ble_dp(&m,102,2,0); // the firmware leaves the zeros out
    ble_dp(&m,1,1,RELAY!=0);ble_dp(&m,148,1,!cap->off);ble_dp(&m,131,4,MODE==0?2:MODE==1?0:1);ble_dp(&m,132,4,cap->warn?cap->warn:REASON);ble_dp(&m,142,2,(PAGE&0xF8)==0x50?RECOVER_S:0);
    int on=MODE==0&&ALWAYS!=1&&PAGE>=3&&PAGE<=8;ble_dp(&m,162,4,on?PAGE:0);ble_dp(&m,163,2,on?LEFT_H*3600+LEFT_M*60+LEFT_S%60:0);ble_dp(&m,165,1,on&&PAGE>5&&PHASE);ble_dp(&m,164,2,RUN_HOURS*60+RUN_MIN);
  }
  return m.n<=8||ble_seal(&m);
}
// The readings every second; before them one of the six groups of settings, so all of them in six seconds
static void __attribute__((noinline)) ble_report(void){
  safe*s=SAFE;noise(0,0);if(s->link!=L_IN||s->burst)return;
  u32 g=cap->turn;if(g>5)g=0;cap->turn=g+1;ble_values(g<5?g+2:0);ble_values(1);
}
