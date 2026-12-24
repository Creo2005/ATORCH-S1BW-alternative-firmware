#!/usr/bin/env python3
# ATORCH S1BW v220 v1.0.0 = test6 + all screens new (pages.c). Usage: build.py app.bin out.bin
import sys,os,subprocess,struct
import t6build as T
from t5build import A,BASE
D=os.path.dirname(os.path.abspath(__file__))
ORG,END=0x1E15790,0x1E1F8C8     # code: in place of the main loop with the factory pages, menu included
FONT,FEND=0x1E45AF0,0x1E51968   # letters and icons: in place of the pictures of those pages
WORD,WEND=0x1E52070,0x1E5CA6A   # words and the table of letters: the same
H=lambda *h:struct.pack('<%dH'%len(h),*h)
def patch(app):
    d,x,log=T.patch(app);d=bytearray(d)
    def put(ad,old,new,why):
        o=ad-BASE;assert old is None or bytes(d[o:o+len(old)])==old,(hex(ad),bytes(d[o:o+len(old)]).hex());d[o:o+len(new)]=new;log.append((ad,len(new),why))
    def asm(ad,*l):
        b=A(ad)
        for f,*p in l:getattr(b,f)(*p)
        return b.out()
    subprocess.run(['bash',D+'/build.sh',hex(ORG),hex(WORD),hex(FONT)],check=True,stdout=subprocess.DEVNULL)
    part=[]
    for n,a,e in(('text',ORG,END),('words',WORD,WEND),('font',FONT,FEND)):
        b=open(D+'/%s.bin'%n,'rb').read();b+=b'\0'*(len(b)%2);assert a+len(b)<=e,(n,len(b));put(a,None,b,'new screens: '+n);part.append(len(b))
    sym={l.split()[2]:int(l.split()[0],16) for l in subprocess.run([os.environ['Q']+'/bin/nm',D+'/pages.elf'],capture_output=True,text=True).stdout.splitlines() if len(l.split())==3}
    q=A(ORG+part[0]);q.ji(1,1,0x60,'old');q.mov(0,6);q.call(sym['module_frame']);q.jmp(0x1E07526);q.L('old');q.w(0xFC10,0xFFE4);q.jmp(0x1E068DC);stub=q.out()
    s1=ORG+part[0]+len(stub);q=A(s1);q.w(0x9068,0x700A);q.mov(0,6);q.call(sym['module_set']);q.jmp(0x1E06D0A);b1=q.out()
    s2=s1+len(b1);q=A(s2);q.w(0xFFC1,0x08A0,0x0000,0x6388);q.call(sym['module_query']);q.jmp(0x1E07526);b2=q.out()
    put(0x1E06A8E,H(0x9068,0x700A,0x193B),asm(0x1E06A8E,('jmp',s1))+H(0),'datapoints of our own');put(0x1E06AAC,H(0xFFC1,0x08A0,0x0000,0x6388),asm(0x1E06AAC,('jmp',s2))+H(0,0),'the same in the answer about the state')
    put(0x1E09A82,H(0xE031,0x3003,0x7020),H(0xE041,0x3003,0x7030),'standby 3 = the clock')
    s3=s2+len(b2);q=A(s3);q.w(0xF900,0xC011);q.ji(1,0,1,'off');q.w(0xF600,0xB0DC);q.jmp(0x1E0D222);q.L('off');q.jmp(0x1E0D2B6);b3=q.out()
    put(0x1E0D21E,H(0xF600,0xB0DC),asm(0x1E0D21E,('jmp',s3)),'protection off: no alarm page, the timers go on, ui() warns')
    stub+=b1+b2+b3
    import t5build;L=t5build.driver().lab
    KEEP=END-0x80
    q=A(ORG+part[0]+len(stub));q.li(1,0x1e5000);q.mclr(0x28,1);q.li(0,3);q.li(1,1);q.jmp(0x1e156ea)
    put(0x1e156e6,H(0x7030,0x7011),asm(0x1e156e6,('jmp',q.o)),'preload low before output')
    stub+=q.out()
    assert ORG+part[0]+len(stub)<=KEEP;put(ORG+part[0],None,stub,'frame 0x60 of the module');put(0x1E068D8,H(0xFC10,0xFFE4),asm(0x1E068D8,('jmp',ORG+part[0])),'the same')
    put(0x1E0679C,H(0x7070,0x7031),asm(0x1E0679C,('call',sym['group_send']))+H(0),'datapoints of the factory firmware: to the module or to the phone')
    put(0x1E03BAE,None,asm(0x1E03BAE,('jmp',sym['bt_scan'])),'classic Bluetooth is never opened')
    put(0x1E04D66,H(0x0176,0x0804),asm(0x1E04D66,('jmp',sym['ble_in'])),'what the phone writes: our messages in place of the factory commands')
    put(0x1E05278,H(0x1D76),H(0x0020),'the same commands from the classic Bluetooth: nothing')
    put(0x1E0C31C,H(0x2817),asm(0x1E0C31C,('br',0x1E0C34C)),'the open frame FF 55 is not sent to the phone')
    for a,b in((0x1E04EAE,'c0ff577ce301'),(0x1E04EE6,'c0ff8b7ce301'),(0x1E04F28,None)):put(a,b and bytes.fromhex(b),asm(a,('br',0x1E04F58)),'the unused characteristics of the example of JieLi: nothing')
    assert bytes(d[0x1E362E4-BASE:][:4])==struct.pack('<I',0x1E02EAC) and bytes(d[0x1E052A0-BASE:][:4])==H(0x7000,0x0020)
    put(0x1E362E4,None,struct.pack('<I',0x1E052A0),'no update of the firmware from the test box of JieLi')
    put(0x1E0451A,None,H(0,0),'the same for BLE: ui() switches it on')
    put(0x1E0B8AA,H(0xFCD3,0x0110),asm(0x1E0B8AA,('jmp',0x1E0C0C2)),'no calculation for the graphs, which are never shown: the memory is for the screenshot')
    put(0x1E1F8CC,bytes.fromhex('61ffff195faf'),H(0,0,0),'the first screen always comes first')
    put(0x1E1F8D6,None,asm(0x1E1F8D6,('call',sym['ui'])),'ui() instead of the factory pages')
    put(0x1E09A9C,None,asm(0x1E09A9C,('call',sym['splash']),('jmp',0x1E0B178)),'new first screen')
    put(0x1E0B8A6,None,asm(0x1E0B8A6,('call',sym['cost_tail'])),'the cost is made here, at the price of its moment')
    for a in(L['st']+4,L['fail']):put(a,asm(a,('call',L['load'])),asm(a,('call',sym['clock_load'])),'the clock of the DS1302 is looked at first')
    assert (L['get'],L['chg'])==(0x1E45876,0x1E457E4)
    put(0x1E04D42,bytes.fromhex('c1ffa008'),asm(0x1E04D42,('jmp',sym['energy_zero'])),'reset of the energy: the time too')
    put(0x1E23B5E,bytes.fromhex('80f3f32e'),asm(0x1E23B5E,('call',sym['energy_add'])),'nothing is lost when the meter shows much')
    for a in(0x1E0CE3C,0x1E0CE8C):put(a,H(0xF911,0xB011),H(0,0),'the tariff does not change when the time is lost')
    put(0x1E0CA10,None,asm(0x1E0CA10,('jmp',0x1E0CB24)),'keys are handled by ui()')
    put(0x1E074F2,H(0x3009),asm(0x1E074F2,('br',0x1E07506)),'DP118 "page 1 or 2" does not end the timer')
    put(0x1E0D654,H(0xF903,0xC00A),H(0x0813,0),'timer: the minutes of its own, not of the cycle')
    put(0x1E0DA6E,H(0xF902,0xC00A),H(0xF902,0xC00E),'countdown: the same')
    for a in(0x1E23BD0,0x1E23BE6):put(a,H(0x6A98) if 0 else None,H(0),'standby: the page does not change, ui() looks at the countdown')
    # the old pages drew with these; what is left of them in the common code must not paint over the new screens
    for a in(0x1E05E80,0x1E05FF6,0x1E05F44,0x1E07D04,0x1E07D64,0x1E07E3C,0x1E0B32A,0x1E0C55C,0x1E07B2A,0x1E07578,0x1E0C914):put(a,None,H(0x0020),'old drawing off')
    put(0x1E0341E,H(0x7010),H(0x7000),'the system may never sleep')
    put(0x1E3A3F2,H(640),H(832),'stack of app_core: 2560 -> 3328 bytes')
    return bytes(d),part,log
if __name__=='__main__':
    app=open(sys.argv[1],'rb').read();n,p,log=patch(app);open(sys.argv[2],'wb').write(n)
    print('code',p[0],'of',END-ORG,' words',p[1],'of',WEND-WORD,' letters',p[2],'of',FEND-FONT)
    for l in log[-25:]:print(hex(l[0]),l[1],l[2])
