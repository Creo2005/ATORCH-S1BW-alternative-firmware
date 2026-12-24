#!/usr/bin/env python3
# ATORCH S1BW v220 (AC6321A8): DS1302 support. PA5=CE PA4=I/O PA3=SCLK
import struct,re
BASE=0x1E00120
ORG,END=0x1E4572C,0x1E45AEE      # bitmaps used only by the disabled "Calibrate Time Date" screen
class A:
    def __init__(s,org):s.o=org;s.it=[];s.lab={};s.pc=org
    def L(s,n):assert n not in s.lab;s.lab[n]=s.pc
    def e(s,n,f):s.it.append((s.pc,n,f));s.pc+=2*n
    def w(s,*h):s.e(len(h),lambda pc,h=h:h)
    def t(s,x):return s.lab[x] if isinstance(x,str) else x
    def rel(s,pc,ln,x,bits):
        d=(s.t(x)-(pc+ln))//2;assert -(1<<bits-1)<=d<1<<bits-1,(x,d);return d&((1<<bits)-1)
    def call(s,x):
        def f(pc):r=s.rel(pc,4,x,22);return(0xF380|r>>16,r&0xffff)
        s.e(2,f)
    def jmp(s,x):
        def f(pc):r=s.rel(pc,4,x,22);return(0xF3C0|r>>16,r&0xffff)
        s.e(2,f)
    def br(s,x):s.e(1,lambda pc:(0x1800|s.rel(pc,2,x,11),))
    def jz(s,r,x):s.e(1,lambda pc:(0x2000|r<<9|s.rel(pc,2,x,9),))
    def ji(s,cc,r,i,x):s.e(2,lambda pc:(0xE000|(i&255)<<4|r,cc<<12|s.rel(pc,4,x,12)))
    def jr(s,cc,a,b,x):s.e(2,lambda pc:(0xF200|b<<4|a,cc<<12|s.rel(pc,4,x,12)))
    def jbc(s,r,b,x):s.e(2,lambda pc:(0xF300|b,r<<12|s.rel(pc,4,x,12)))
    def djnz(s,r,x):s.e(2,lambda pc:(0xF350|r,s.rel(pc,4,x,16)))
    def li(s,r,v):
        if 0<=v<256:s.w(0x7000|v<<4|r)
        else:s.w(0xFFC0|r,v&0xffff,v>>16)
    def mov(s,d,a):s.w(0x0800|a<<4|d)
    def addi(s,r,i):s.w(0x8000|(i&255)<<4|r)
    def add(s,d,a):s.w(0x0900|a<<4|d)
    def sub(s,d,a,b):s.w(0xB020|a<<9|b<<6|d)
    def mul(s,d,a,b):s.w(0x0E00|b<<6|a<<3|d)
    def lsr(s,d,a,n):s.w(0xD000|n<<6|a<<3|d)
    def lb(s,d,b,o=0):s.w(0x6000|b<<9|o<<4|d) if b<8 and d<8 and o<32 else s.w(0xF900|d,b<<12|o)
    def sb(s,d,b,o=0):s.w(0x6008|b<<9|o<<4|d) if b<8 and d<8 and o<32 else s.w(0xF910|d,b<<12|o)
    def lw(s,d,b,o=0):s.w(0x4000|b<<9|(o//4)<<4|d)
    def lh(s,d,b,o):s.w(0xF700|d,b<<12|o)
    def sh(s,d,b,o):s.w(0xF710|d,b<<12|o)
    def mset(s,v,b,o=0):s.w(0xF400|o//4,b<<12|0x900|v)
    def mclr(s,v,b,o=0,t=3):                          # [rb+o] &= ~v, the way the compiler does it: read, clear the bits one by one, write. rt is spoiled.
        # 0xF480 is "[rb+o] &= v": it clears everything BUT v. That was the mistake of test3...test24.
        assert t!=b and v and not v&~0xff
        s.lw(t,b,o)
        for n in range(8):
            if v>>n&1:s.w(0xB070|n<<7|t)
        s.w(0x4008|b<<9|(o//4)<<4|t)
    def asp(s,r):s.w(0xA000|r)
    def sp(s,i):s.w(0x0A00|(i>>2&255)<<1)
    def push(s,k):s.w(0x0170|k)      # {rets, rk-r4}
    def popc(s,k):s.w(0x0150|k)      # {pc, rk-r4}
    def popr(s,k):s.w(0x0110|k)      # {rets, rk-r4}
    def data(s,b):
        assert len(b)%2==0;s.w(*struct.unpack('<%dH'%(len(b)//2),b))
    def out(s):
        o=b''
        for pc,n,f in s.it:
            h=f(pc);assert len(h)==n;o+=struct.pack('<%dH'%n,*h)
        return o
CE,IO,CK=0x20,0x10,0x08
PA=0x1E5000;G=0x4680;CAL=0x08F1;EFF=0x1B5;LAST=0x1B6;ASK=0x1A6;RT=0x15C;CONT=0x1E07526
EQ,NE,CS,CC,HI,LS=0,1,2,3,8,9
def driver():
    a=A(ORG)
    fix=[]
    def la(r,name):
        fix.append((len(a.it),r,name));a.li(r,0x1E00000)
    a.L('dly');a.li(3,255);a.L('d1');a.djnz(3,'d1');a.w(0x0020)
    a.L('wr');a.w(0x0034);a.li(1,8)                       # r0 = byte, LSB first
    a.L('w1');a.mclr(CK,4);a.jbc(0,0,'w2');a.mset(IO,4);a.br('w3')
    a.L('w2');a.mclr(IO,4)
    a.L('w3');a.call('dly');a.mset(CK,4);a.call('dly');a.lsr(0,0,1);a.djnz(1,'w1');a.w(0x0030)
    a.L('begin');a.w(0x0034);a.mclr(CE|CK,4);a.mclr(CE|CK|IO,4,8);a.call('dly');a.mset(CE,4);a.call('dly');a.call('wr');a.w(0x0030)
    a.L('rd');a.w(0x0034);a.li(1,8);a.li(0,0)
    a.L('rd1');a.mclr(CK,4);a.call('dly');a.lsr(0,0,1);a.lw(2,4,4);a.jbc(2,4,'rd2');a.w(0xB010|7<<7|0)
    a.L('rd2');a.mset(CK,4);a.call('dly');a.djnz(1,'rd1');a.w(0x0030)
    a.L('end');a.w(0x0034);a.mclr(CK,4);a.mclr(CE,4);a.call('dly');a.mclr(IO,4);a.mclr(IO,4,8);a.w(0x0030)
    a.L('cmd');a.push(5);a.mov(5,1);a.call('begin');a.mov(0,5);a.call('wr');a.call('end');a.popc(5)   # r0 = command, r1 = value
    # chg(): trickle charger on (1 diode, 2 kOhm) if it is not on yet
    a.L('chg');a.push(5);a.li(4,PA);a.li(0,0x91);a.call('begin');a.mset(IO,4,8);a.call('rd');a.mov(5,0);a.call('end')
    a.w(0xB030|7<<7|5);a.ji(EQ,5,0x25,'ch9')                # 0xA5: the number in ji is signed, so bit 7 is turned first
    for c_,v in((0x8E,0),(0x90,0xA5)):a.li(0,c_);a.li(1,v);a.call('cmd')
    a.L('ch9');a.popc(5);a.w(0,0,0,0) # padding to preserve get and set addresses
    # valid(r0 = 7 bytes: year month day hour min sec weekday) -> r0 = 1/0
    a.L('valid');a.push(6);a.mov(6,0);a.mov(3,0);la(5,'lim');a.li(4,7)
    a.L('v1');a.lb(1,3);a.lb(2,5,0);a.jr(HI,1,2,'vbad');a.lb(2,5,1);a.jr(CC,1,2,'vbad');a.addi(3,1);a.addi(5,2);a.djnz(4,'v1')
    a.lb(1,6,2);a.lb(2,6,1);a.ji(EQ,2,2,'feb')
    a.lsr(3,2,3);a.add(3,2);a.jbc(3,0,'v30');a.br('vok')
    a.L('v30');a.ji(EQ,1,31,'vbad');a.br('vok')
    a.L('feb');a.li(3,28);a.lb(2,6,0);a.w(0xFD22,0x2903);a.jz(2,'leap');a.br('fcmp')
    a.L('leap');a.addi(3,1)
    a.L('fcmp');a.jr(HI,1,3,'vbad')
    a.L('vok');a.li(0,1);a.popc(6)
    a.L('vbad');a.li(0,0);a.popc(6)
    # get(r0 = 7-byte buffer) -> r0 = 1 if the chip holds a valid time
    a.L('get');a.push(8);a.mov(6,0);a.li(4,PA);a.li(0,0xBF);a.call('begin');a.mset(IO,4,8);la(5,'place');a.li(7,7);a.li(8,1)
    a.L('g1');a.call('rd');a.w(0xFD21,0x090F);a.ji(LS,1,9,'g2');a.li(8,0)
    a.L('g2');a.lsr(2,0,4);a.li(3,6);a.mul(2,2,3);a.sub(0,0,2);a.lb(1,5);a.add(1,6);a.sb(0,1);a.addi(5,1);a.djnz(7,'g1')
    a.L('diag_end');a.call('end');a.mov(0,8);a.jz(0,'g9');a.mov(0,6);a.call('valid')
    a.L('g9');a.popc(8)
    # set(r0 = 7 valid bytes)
    a.L('set');a.push(7);a.mov(6,0);a.li(4,PA);a.li(0,0x8E);a.li(1,0);a.call('cmd');a.li(0,0xBE);a.call('begin');la(5,'place');a.li(7,7)
    a.L('s1');a.lb(1,5);a.add(1,6);a.lb(0,1);a.li(2,10);a.w(0xFEC0,0x2020);a.li(3,6);a.mul(2,2,3);a.add(0,2);a.call('wr');a.addi(5,1);a.djnz(7,'s1')
    a.li(0,0);a.call('wr');a.call('end');a.popc(7) # clone must keep WP clear
    # load(): chip -> calendar in RAM, r0 = valid
    a.L('load');a.push(6);a.sp(-8);a.asp(0);a.call('get');a.mov(6,0);a.jz(0,'l9');a.li(5,CAL);a.asp(1);a.li(2,7)
    a.L('l1');a.lb(3,1);a.sb(3,5);a.addi(1,1);a.addi(5,1);a.djnz(2,'l1');a.call('chg')
    a.L('l9');a.mov(0,6);a.sp(8);a.popc(6)
    # poll(): from the main loop, works once a second by the firmware's own seconds counter.
    # Asks the module every 5 s until it answers, then once an hour; at once when the connection is back.
    # Between the answers the time comes from the DS1302; without the chip the calendar in RAM is counted here.
    a.L('poll');a.push(6);a.li(5,G);a.lb(0,5,0xEC);a.jz(0,'p9');a.li(0,0);a.sb(0,5,0xEC)
    a.lh(1,5,RT);a.lh(2,5,LAST);a.sh(1,5,LAST);a.sub(6,1,2);a.w(0x05A6);a.jz(6,'p9')
    a.lb(4,5,0x2A);a.li(0,0);a.ji(EQ,4,3,'ask');a.ji(NE,4,4,'st')
    a.L('ask');a.lh(0,5,ASK);a.jr(HI,0,6,'dec');a.li(0,0x1C);a.li(1,3);a.li(2,0);a.call(0x1E0608A);a.li(0,5);a.br('st')
    a.L('dec');a.sub(0,0,6)
    a.L('st');a.sh(0,5,ASK);a.call('load');a.jz(0,'soft');a.li(0,3);a.sb(0,5,EFF);a.popc(6)
    a.L('soft');a.lb(0,5,EFF);a.jz(0,'p9');a.li(5,CAL)
    def inc(o):a.lb(0,5,o);a.addi(0,1);a.sb(0,5,o)
    a.L('t1')
    for o,l in((5,59),(4,59),(3,23)):inc(o);a.ji(LS,0,l,'t9');a.li(1,0);a.sb(1,5,o)
    inc(6);a.ji(LS,0,7,'t2');a.li(0,1);a.sb(0,5,6)
    a.L('t2');inc(2);a.mov(0,5);a.call('valid');a.ji(NE,0,0,'t9');a.li(0,1);a.sb(0,5,2)
    inc(1);a.ji(LS,0,12,'t9');a.li(0,1);a.sb(0,5,1);inc(0)
    a.L('t9');a.djnz(6,'t1')
    a.L('p9');a.popc(6)
    # answer to 0x1C: byte 0 tells whether the module knows the time, then 7 bytes
    a.L('resp');a.lb(0,6,6);a.ji(NE,0,1,'fail');a.mov(0,6);a.addi(0,7);a.call('valid');a.jz(0,'fail')
    a.li(1,G);a.li(0,3);a.sb(0,1,EFF);a.li(0,3600);a.sh(0,1,ASK);a.jmp(0x1E068FC)
    a.L('fail');a.call('load');a.jmp(CONT)
    # stamp(r0 = 7 valid bytes) -> r0 = seconds since a fixed day, r1 = (day number - weekday) mod 7
    a.L('stamp');a.lb(1,0,0);a.lb(2,0,1);a.addi(1,4);a.ji(HI,2,2,'st1');a.addi(2,12);a.addi(1,-1)      # year starts in March
    a.L('st1');a.addi(2,-3);a.li(3,153);a.mul(2,2,3);a.addi(2,2);a.li(3,5);a.w(0xFEC0,0x2230)          # days before the month
    a.li(3,365);a.mul(3,1,3);a.add(2,3);a.lsr(1,1,2);a.add(2,1);a.lb(1,0,2);a.add(2,1)                 # r2 = day number
    a.lb(1,0,6);a.sub(1,2,1);a.addi(1,7);a.li(3,7);a.w(0xFED0,0x1130)
    for mulv,k in((24,3),(60,4),(60,5)):a.li(3,mulv);a.mul(2,2,3);a.lb(3,0,k);a.add(2,3)
    a.mov(0,2);a.w(0x0020)
    # the module's time is in RAM already: put it in the chip if it differs by more than 2 s
    a.L('after');a.push(7);a.sp(-8);a.asp(0);a.call('get');a.jz(0,'dowr')
    a.asp(0);a.call('stamp');a.mov(6,0);a.mov(7,1);a.li(0,CAL);a.call('stamp')
    a.jr(NE,1,7,'dowr');a.sub(0,6,0);a.addi(0,2);a.ji(LS,0,4,'same')
    a.L('dowr');a.li(0,CAL);a.call('set')
    a.L('same');a.call('chg');a.sp(8);a.popr(7);a.jmp(CONT)
    a.L('lim');a.data(bytes([99,0, 12,1, 31,1, 23,0, 59,0, 59,0, 7,1]))
    a.L('place');a.data(bytes([5,4,3,2,1,6,0,0]))          # chip order -> Tuya order
    for i,r,nm in fix:
        pc,n,_=a.it[i];a.it[i]=(pc,3,lambda pc,r=r,nm=nm:(0xFFC0|r,a.lab[nm]&0xffff,a.lab[nm]>>16))
    return a
def patch(app):
    a=driver();code=a.out();assert ORG+len(code)<=END,len(code)
    d=bytearray(app);log=[]
    def put(ad,old,new,why):
        o=ad-BASE
        if old is not None:assert bytes(d[o:o+len(old)])==old,(hex(ad),bytes(d[o:o+len(old)]).hex())
        d[o:o+len(new)]=new;log.append((ad,len(new),why))
    H=lambda *h:struct.pack('<%dH'%len(h),*h)
    def one(ad,f,*x):
        b=A(ad);b.lab=a.lab;getattr(b,f)(*x);return b.out()
    put(ORG,None,code,'DS1302 driver')
    put(0x1E0B51A,H(0xF900,0xD0EC,0x2010),one(0x1E0B51A,'call','poll')+one(0x1E0B51E,'br',0x1E0B540),'ask the module once an hour, read the chip or count the time')
    put(0x1E068F6,H(0x6C60,0xE010,0x1615),one(0x1E068F6,'jmp','resp')+H(0),'module has no time: use the chip')
    put(0x1E06920,H(0xF3C0,0x0601),one(0x1E06920,'jmp','after'),'store the module time in the chip')
    for ad in(0x1E0CE02,0x1E0CE16,0x1E0CE4A):put(ad,H(0xF901,0xB02A),H(0xF901,0xB000|EFF),'clock shown when time is known')
    put(0x1E0CE5A,H(0xF902,0xB02A),H(0xF902,0xB000|EFF),'clock shown when time is known')
    for ad in(0x1E23B72,0x1E23B7A):put(ad,H(0xF900,0x502A),H(0xF900,0x5000|EFF),'hourly statistics when time is known')
    put(0x1E21572,H(0x20D0),H(0),'disabled screen: text message only (its picture is replaced)')
    put(0x1E20AC0,H(0xE000,0x0546),H(0,0),'disabled screen: text title only (its picture is replaced)')
    b=A(0x1E21736);b.ji(NE,0,0x36,0x1E21756);put(0x1E21736,H(0xE360,0x1010),b.out(),'disabled screen: never enter the old editor')
    # take the factory path "Prompt-Info OFF" whatever the stored setting is
    put(0x1E09DC2,bytes.fromhex('11e03012'),one(0x1E09DC2,'jmp',0x1E0A226),'startup notices off')
    put(0x1E0A232,bytes.fromhex('11e09f17'),one(0x1E0A232,'jmp',0x1E0B174),'startup notices off')
    for ad,old in((0x1E08B2C,'bff3a8e9'),(0x1E0A960,'bff38eda'),(0x1E20468,'bff30a2d')):put(ad,bytes.fromhex(old),H(0,0),'QR code not drawn')
    for ad,o,n in((0x1E0CED6,0x6802,0x6812),(0x1E0CEE2,0x6812,0x6802)):put(ad,H(o),H(n),'date on the screen: day, then month')
    return bytes(d),a,log
if __name__=='__main__':
    app=open('../factory.bin','rb').read();n,a,log=patch(app)
    open('app_rtc.bin','wb').write(n);print('code',len(a.out()),'of',END-ORG)
    for x in log:print(hex(x[0]),x[1],x[2])
