// SHA-256, HMAC, HKDF, ChaCha20-Poly1305 (RFC 8439) and X25519 (RFC 7748), written for little stack and little code.
// X25519 is made in portions, so that the measuring, the protection and the keys go on meanwhile. Checked with the vectors of the RFCs: model/t_crypto.c
static void copy(volatile void*d,const volatile void*s,int n){volatile u8*a=d;const volatile u8*b=s;while(n-->0)*a++=*b++;}
static void wipe(volatile void*d,int n){volatile u8*a=d;while(n-->0)*a++=0;}
static int differ(const volatile u8*a,const volatile u8*b,int n){u32 v=0;while(n-->0)v|=*a++^*b++;return v!=0;}      // the time does not depend on the place
#define ROR(x,n) ((x)>>(n)|(x)<<(32-(n)))
typedef struct{u32 h[8];u8 b[64];u32 n;}sha_t;
static void __attribute__((noinline)) sha_block(u32*h,const u8*b){
  static const u32 k[64]={
    0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
    0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
    0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
    0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
  u32 w[16],s[8];
  for(int i=0;i<16;i++)w[i]=(u32)b[4*i]<<24|b[4*i+1]<<16|b[4*i+2]<<8|b[4*i+3];
  for(int i=0;i<8;i++)s[i]=h[i];
  for(int i=0;i<64;i++){
    u32 v=w[i&15];
    if(i>15){u32 a=w[(i+1)&15],c=w[(i+14)&15];v+=(ROR(a,7)^ROR(a,18)^a>>3)+w[(i+9)&15]+(ROR(c,17)^ROR(c,19)^c>>10);w[i&15]=v;}
    u32 a=s[0],e=s[4],t=s[7]+(ROR(e,6)^ROR(e,11)^ROR(e,25))+((e&s[5])^(~e&s[6]))+k[i]+v,q=(ROR(a,2)^ROR(a,13)^ROR(a,22))+((a&s[1])^(a&s[2])^(s[1]&s[2]));
    for(int j=7;j;j--)s[j]=s[j-1];
    s[4]+=t;s[0]=t+q;
  }
  for(int i=0;i<8;i++)h[i]+=s[i];
}
static void sha_begin(sha_t*c){
  static const u32 h[8]={0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
  for(int i=0;i<8;i++)c->h[i]=h[i];c->n=0;
}
static void __attribute__((noinline)) sha_add(sha_t*c,const u8*p,int n){while(n-->0){c->b[c->n++&63]=*p++;if(!(c->n&63))sha_block(c->h,c->b);}}
static void __attribute__((noinline)) sha_end(sha_t*c,u8*out){
  u32 l=c->n*8;u8 z=0x80;sha_add(c,&z,1);z=0;while((c->n&63)!=56)sha_add(c,&z,1);
  for(int i=0;i<8;i++){z=i<4?0:l>>(56-8*i);sha_add(c,&z,1);}
  for(int i=0;i<32;i++)out[i]=c->h[i>>2]>>(24-8*(i&3));
}
typedef struct{const void*p;int n;}part;
static void mac_key(sha_t*c,const u8*key,int kn,u32 x){sha_begin(c);for(int i=0;i<64;i++){u8 v=(i<kn?key[i]:0)^x;sha_add(c,&v,1);}}
// HMAC-SHA256 of the parts one after another; the key is not longer than 64 bytes; out may be one of the parts
static void __attribute__((noinline)) mac(u8*out,const u8*key,int kn,const part*p,int n){
  sha_t c;u8 d[32];
  mac_key(&c,key,kn,0x36);for(;n--;p++)sha_add(&c,p->p,p->n);sha_end(&c,d);
  mac_key(&c,key,kn,0x5c);sha_add(&c,d,32);sha_end(&c,out);
}
// HKDF-SHA256, 64 bytes; info in up to three parts
static void __attribute__((noinline)) hkdf(u8*out,const u8*salt,int sn,const u8*ikm,const part*info,int n){
  u8 prk[32],one=1,two=2;part p[5];p[0].p=ikm;p[0].n=32;mac(prk,salt,sn,p,1);
  for(int i=0;i<n;i++)p[i]=info[i];p[n].p=&one;p[n].n=1;mac(out,prk,32,p,n+1);
  p[0].p=out;p[0].n=32;for(int i=0;i<n;i++)p[i+1]=info[i];p[n+1].p=&two;p[n+1].n=1;mac(out+32,prk,32,p,n+2);
  wipe(prk,32);
}
// ChaCha20: one block. The nonce is 8 zeros and the number of the message, high byte first
static void __attribute__((noinline)) chacha(u8*out,const u8*key,u32 block,u32 num){
  static const u8 q[8][4]={{0,4,8,12},{1,5,9,13},{2,6,10,14},{3,7,11,15},{0,5,10,15},{1,6,11,12},{2,7,8,13},{3,4,9,14}};
  static const u8 r[4]={16,20,24,25};
  u32 s[16],x[16];
  s[0]=0x61707865;s[1]=0x3320646e;s[2]=0x79622d32;s[3]=0x6b206574;
  for(int i=0;i<8;i++)s[4+i]=key[4*i]|key[4*i+1]<<8|key[4*i+2]<<16|(u32)key[4*i+3]<<24;
  s[12]=block;s[13]=s[14]=0;s[15]=num>>24|(num>>8&0xFF00)|(num<<8&0xFF0000)|num<<24;
  for(int i=0;i<16;i++)x[i]=s[i];
  for(int i=0;i<80;i++){
    const u8*p=q[i&7];
    for(int j=0;j<4;j++){int a=p[j&1?2:0],b=p[j&1?3:1],d=p[j&1?1:3];x[a]+=x[b];u32 v=x[d]^x[a];x[d]=ROR(v,r[j]);}
  }
  for(int i=0;i<64;i++)out[i]=(x[i>>2]+s[i>>2])>>(8*(i&3));
  wipe(s,64);wipe(x,64);
}
// Poly1305 with ten digits of 13 bits: no product is longer than 32 bits
typedef struct{u16 r[10],h[10];u8 pad[16];}poly_t;
static void digits(u16*d,const u8*p,int n){                         // n bytes -> digits
  for(int i=0;i<10;i++){int a=i*13,k=a>>3;u32 v=0;for(int j=0;j<3;j++)if(k+j<n)v|=(u32)p[k+j]<<(8*j);d[i]=v>>(a&7)&0x1FFF;}
}
static void __attribute__((noinline)) poly_block(poly_t*c,const u8*p,int n){     // n<16: zeros after it, as the text of RFC 8439 wants
  u8 b[17];u16 m[10];u32 k=0;
  for(int i=0;i<16;i++)b[i]=i<n?p[i]:0;b[16]=1;
  digits(m,b,17);for(int i=0;i<10;i++)c->h[i]+=m[i];
  for(int i=0;i<10;i++){
    u32 d=k;k=0;
    for(int j=0;j<10;j++){d+=(u32)c->h[j]*(j<=i?c->r[i-j]:5*c->r[i+10-j]);if(j==4||j==9){k+=d>>13;d&=0x1FFF;}}
    m[i]=d;
  }
  k=k*5+m[0];m[0]=k&0x1FFF;m[1]+=k>>13;
  for(int i=0;i<10;i++)c->h[i]=m[i];
}
static void poly_add(poly_t*c,const u8*p,int n){for(;n>0;p+=16,n-=16)poly_block(c,p,n<16?n:16);}
static void __attribute__((noinline)) poly_end(poly_t*c,u8*tag){
  u32 k=0;u16 g[10];
  for(int t=0;t<2;t++){for(int i=0;i<10;i++){k+=c->h[i];c->h[i]=k&0x1FFF;k>>=13;}k*=5;}
  c->h[0]+=k;
  k=5;for(int i=0;i<10;i++){k+=c->h[i];g[i]=k&0x1FFF;k>>=13;}        // h+5 has reached 2^130: h was not less than p
  u32 use=0-k;for(int i=0;i<10;i++)c->h[i]=(c->h[i]&~use)|(g[i]&use);
  u32 acc=0,car=0;int nb=0,at=0;
  for(int i=0;i<16;i++){while(nb<8&&at<10){acc|=(u32)c->h[at++]<<nb;nb+=13;}car+=(acc&255)+c->pad[i];tag[i]=car;car>>=8;acc>>=8;nb-=8;}
}
// The whole message: p[0..5) is not encrypted, then n bytes that are, then the tag is written (open=0) or returned as wrong=1 (open=1)
static int __attribute__((noinline)) seal(u8*p,int n,const u8*key,u32 num,int open){
  u8 b[64];poly_t c;u8*d=p+5;
  chacha(b,key,0,num);b[3]&=15;b[7]&=15;b[11]&=15;b[15]&=15;b[4]&=252;b[8]&=252;b[12]&=252;
  digits(c.r,b,16);copy(c.pad,b+16,16);wipe(c.h,20);
  for(int t=0;t<2;t++){
    if(t==open){for(int i=0;i<n;i++){if(!(i&63))chacha(b,key,1+(i>>6),num);d[i]^=b[i&63];}}
    else{
      u8 l[16];poly_add(&c,p,5);poly_add(&c,d,n);wipe(l,16);l[0]=5;l[8]=n;l[9]=n>>8;poly_add(&c,l,16);
      if(open){poly_end(&c,l);if(differ(l,d+n,16))return 1;}else poly_end(&c,d+n);
    }
  }
  wipe(b,64);return 0;
}
// X25519, sixteen digits of 16 bits, everything modulo 2^256-38 until the end
typedef u16 fe[16];
typedef struct{fe x1,x2,z2,x3,z3;s16 at;u8 swap,busy;}curve;
static void fold(u16*o,u32 k){while(k){u32 c=k*38;k=0;for(int i=0;i<16;i++){c+=o[i];o[i]=c;c>>=16;}k=c;}}
static void __attribute__((noinline)) fmul(u16*o,const u16*a,const u16*b){
  u16 t[32];for(int i=0;i<16;i++)t[i]=0;
  for(int i=0;i<16;i++){u32 k=0,x=a[i];u16*r=t+i;for(int j=0;j<16;j++){k+=x*b[j]+r[j];r[j]=k;k>>=16;}r[16]=k;}
  u32 k=0;for(int i=0;i<16;i++){k+=t[i]+38u*t[i+16];o[i]=k;k>>=16;}
  fold(o,k);
}
static void __attribute__((noinline)) fadd(u16*o,const u16*a,const u16*b){u32 k=0;for(int i=0;i<16;i++){k+=a[i]+b[i];o[i]=k;k>>=16;}fold(o,k);}
static void __attribute__((noinline)) fsub(u16*o,const u16*a,const u16*b){
  s32 k=0;for(int i=0;i<16;i++){k+=a[i]-b[i];o[i]=k;k>>=16;}
  while(k){k*=38;for(int i=0;i<16;i++){k+=o[i];o[i]=k;k>>=16;}}
}
static void fswap(u16*a,u16*b,u32 on){u32 m=0-on;for(int i=0;i<16;i++){u32 v=(a[i]^b[i])&m;a[i]^=v;b[i]^=v;}}
static void curve_begin(curve*c,const u8*point){                    // 0: the base point
  wipe(c,sizeof*c);if(point){copy(c->x1,point,32);c->x1[15]&=0x7FFF;}else c->x1[0]=9;
  copy(c->x3,c->x1,32);c->x2[0]=c->z3[0]=1;c->at=254;c->busy=1;
}
static void __attribute__((noinline)) curve_step(curve*c,const u8*secret){
  fe a;int i=c->at--;u32 b=i==254?1:i<3?0:secret[i>>3]>>(i&7)&1;      // the bits RFC 7748 fixes
  fswap(c->x2,c->x3,b^c->swap);fswap(c->z2,c->z3,b^c->swap);c->swap=b;
  fadd(a,c->x2,c->z2);fsub(c->z2,c->x2,c->z2);fadd(c->x2,c->x3,c->z3);fsub(c->z3,c->x3,c->z3);
  fmul(c->z3,c->z3,a);fmul(c->x2,c->x2,c->z2);fadd(c->x3,c->z3,c->x2);fsub(c->z3,c->z3,c->x2);
  fmul(c->x3,c->x3,c->x3);fmul(c->z3,c->z3,c->z3);fmul(c->z3,c->z3,c->x1);
  fmul(a,a,a);fmul(c->z2,c->z2,c->z2);fmul(c->x2,a,c->z2);fsub(c->z2,a,c->z2);
  {static const fe k={0xDB41,1};fe t;fmul(t,c->z2,k);fadd(a,a,t);}
  fmul(c->z2,c->z2,a);
}
// a portion of the work; when busy is 0 the answer is in x2, low byte first
static void __attribute__((noinline)) curve_run(curve*c,const u8*secret,int n){
  while(n--&&c->busy){
    if(c->at>=0){curve_step(c,secret);continue;}
    if(c->at==-1){fswap(c->x2,c->x3,c->swap);fswap(c->z2,c->z3,c->swap);copy(c->x3,c->z2,32);c->at=-2;}   // 1/z = z^(2^255-21)
    for(int j=0;j<4&&c->at>-256;j++){int i=255+c->at--;fmul(c->x3,c->x3,c->x3);if(i!=2&&i!=4)fmul(c->x3,c->x3,c->z2);}
    if(c->at<=-256){
      fmul(c->x2,c->x2,c->x3);u16*o=c->x2;
      for(int t=0;t<2;t++){u32 k=(o[15]>>15)*19u;o[15]&=0x7FFF;for(int i=0;i<16;i++){k+=o[i];o[i]=k;k>>=16;}}
      u16*g=c->x3;u32 k=19;for(int i=0;i<16;i++){k+=o[i];g[i]=k;k>>=16;}                    // o+19 has reached 2^255: o was not less than p
      k=g[15]>>15;g[15]&=0x7FFF;fswap(o,g,k);
      wipe(c->z2,96);wipe(c->x1,32);c->busy=0;
    }
  }
}
