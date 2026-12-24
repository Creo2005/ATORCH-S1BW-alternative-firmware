#!/usr/bin/env python3
# ATORCH S1BW v220 test6 = test5 + faster protection, data every second, nothing kept but the settings, standby on a long "+"
import struct
import t5build as T
from t5build import A,G,BASE,EQ,NE,CS,CC,HI,LS
ORG2,END2=0x1E51968,0x1E5206E      # picture of the QR code, which is not drawn any more
H=lambda *h:struct.pack('<%dH'%len(h),*h)
def extra(poll):
    a=A(ORG2);a.lab['poll']=poll
    # fast(): from the main loop; a reading of the BL0942 on every 0.2 s mark, the factory code takes one a second
    a.L('fast');a.push(4);a.li(4,G);a.lb(0,4,0xEC);a.jz(0,'f9');a.lb(0,4,0xC0);a.ji(NE,0,0,'f9');a.call(0x1E07650)
    a.L('f9');a.popr(4);a.jmp('poll')
    # trip(): voltage, current or power is out of limits: relay off at once, the alarm page is drawn after that
    a.L('trip1');a.sb(1,12,5);a.br('trip')
    a.L('trip2');a.sb(0,12,5)
    a.L('trip');a.lb(0,12,0x11);a.ji(NE,0,1,'t9');a.li(0,0);a.sb(0,11,0x29);a.li(1,0x1E5100);a.mclr(1,1,0,0);a.li(0,0)
    a.L('t9');a.jmp(0x1E0D6E0)
    # page 1, short "-": page 8
    a.L('prev');a.li(1,8);a.jmp(0x1E1F89A)
    # long "+" on a page: standby (large digits if that style is chosen, otherwise the screen goes off)
    a.L('plus');a.ji(HI,0,8,'old');a.jz(0,'old');a.sb(0,11,0x1A);a.li(2,1);a.w(0xF912,0xB14C);a.li(2,0);a.sb(2,11,0x0B)
    a.li(0,0x62);a.lb(2,12,0x14);a.ji(NE,2,1,'p1');a.li(0,0x60)
    a.L('p1');a.sb(0,11,9);a.jmp(0x1E0CAE2)
    a.L('old');a.w(0xFC02,0xFFFD);a.jmp(0x1E0CA3A)
    return a
def patch(app):
    d,a,log=T.patch(app);d=bytearray(d);x=extra(a.lab['poll']);code=x.out();assert ORG2+len(code)<=END2
    def put(ad,old,new,why):
        o=ad-BASE;assert old is None or bytes(d[o:o+len(old)])==old,(hex(ad),bytes(d[o:o+len(old)]).hex());d[o:o+len(new)]=new;log.append((ad,len(new),why))
    def one(ad,f,*p):
        b=A(ad);b.lab=x.lab;getattr(b,f)(*p);return b.out()
    put(ORG2,None,code,'test6 code in place of the QR picture')
    put(0x1E0B51A,None,one(0x1E0B51A,'call','fast'),'measure five times a second')
    put(0x1E0D3A2,H(0xF911,0xC005),one(0x1E0D3A2,'jmp','trip1'),'relay off at once')
    put(0x1E0D53A,H(0xF910,0xC005),one(0x1E0D53A,'jmp','trip2'),'relay off at once')
    put(0x1E0C192,H(0x2006),one(0x1E0C192,'br',0x1E0C1A0),'data to the module every second')
    put(0x1E0C380,H(0xF3BF,0xC24C),H(0,0),'energy is not written to the flash')
    put(0x1E099E8,H(0xF381,0x5E81),H(0,0),'energy starts from zero at power on')
    put(0x1E0CA36,H(0xFC02,0xFFFD),one(0x1E0CA36,'jmp','plus'),'long "+" = standby')
    put(0x1E1EA1C,H(0x7010,0xF910,0x814C),H(0x7011)+one(0x1E1EA1E,'jmp',0x1E1F89A),'page 8 -> page 1')
    put(0x1E1CA4A,H(0xFF00,0,0x0FE6),H(0x3002)+one(0x1E1CA4C,'jmp','prev'),'page 1 -> page 8')
    return bytes(d),x,log
if __name__=='__main__':
    app=open('../factory.bin','rb').read();n,x,log=patch(app);open('app_rtc.bin','wb').write(n)
    print('code2',len(x.out()),'of',END2-ORG2)
    for l in log[-11:]:print(hex(l[0]),l[1],l[2])
