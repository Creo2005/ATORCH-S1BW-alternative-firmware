#!/usr/bin/env python3
# Exo 2 (SIL OFL) -> 4-bit glyphs for the new screens. Writes font.h
import freetype as ft,os,math
try:import cairocffi as C
except ImportError:C=None                         # no cairo: the icons are taken from the font.h that is there already
H=os.path.dirname(os.path.abspath(__file__))
W_="PAIR|Додати телефон|Add phone\nFORGET|Забути телефон|Forget phone\nNOPHONE|немає|none\nPCODE|Код для застосунку|Code for the app\nPWAIT|Чекаю на телефон|Waiting for the phone\nPWORK|Перевіряю код|Checking the code\nPBAD|Помилка, ось новий код|Failed, here is new code\nPDONE|Телефон додано|Phone added\nPEND|Телефон не додано|Phone not added\nPTIME|Час вийшов|Time is over\nPOWER|Потужність|Power\nVOLT|Напруга|Voltage\nCURR|Струм|Current\nENERGY|Енергія|Energy\nLIMIT|від межі|of limit\nW|Вт|W\nV|В|V\nA|А|A\nKWH|кВт·г|kWh\nON|УВІМК|ON\nOFF|ВИМК|OFF\nAUTO|АВТО|AUTO\nMON|Пн|Mon\nTUE|Вт|Tue\nWED|Ср|Wed\nTHU|Чт|Thu\nFRI|Пт|Fri\nSAT|Сб|Sat\nSUN|Нд|Sun\nNOPROT|Захист вимкнено|Protection off\nCOST|Вартість|Cost\nTARIFF|Тариф|Tariff\nPRICE|Ціна|Price\nRUN|Час роботи|Run time\nUAH|грн|UAH\nHOUR|год|h\nTAR0|Єдина ціна|Single price\nTAR1|Ступенева|Tiered\nTAR2|День / ніч|Day / night\nDAY|День з|Day from\nDAYP|Ціна вдень|Day price\nNIGHT|Ніч з|Night from\nNIGHTP|Ціна вночі|Night price\nLIM1|Межа 1|Limit 1\nPR1|Ціна до межі 1|Price to limit 1\nLIM2|Межа 2|Limit 2\nPR2|Ціна до межі 2|Price to limit 2\nPR3|Ціна понад межу 2|Price over limit 2\nCHANGE|змінити|change\nNEXT|далі|next\nHOLD|M довго|Hold M\nSAVE|зберегти|save\nSMART|Розумне вимкнення|Smart power off\nTIMER|Таймер|Timer\nOFFIN|Вимкнути через|Off in\nONIN|Увімкнути через|On in\nWATCH|Спостерігаю|Watching\nMIN|хв|min\nSEC|с|s\nLONGER|Довше ніж|Longer than\nNOW|Зараз|Now\nSTART|довго: старт|hold: start\nSTOP|довго: вимкнути|hold: turn off\nTM5|Вимкнути|Turn off\nTM6|Увімкнути|Turn on\nTM7|Цикл|Cycle\nTM8|Відлік|On for a time\nTON|Увімк.|On\nTOFF|Вимк.|Off\nTWAIT|Чекати|Wait\nTWORK|Робота|Run\nTIME|Час|Time\nSETUP|Налаштування|Settings\nMDISP|Екран і звук|Display and sound\nMPROT|Захист|Protection\nMREL|Реле|Relay\nMTAR|Тариф і енергія|Tariff and energy\nMLINK|Зв'язок|Connection\nMDEV|Прилад|Device\nCHOOSE|вибір|select\nOPEN|відкрити|open\nEXIT|вийти|exit\nLANG|Мова|Language\nLANGV|Українська|English\nBRIGHT|Яскравість|Brightness\nSND|Звук|Sound\nFLIP|Поворот екрана|Screen rotation\nSLEEP|Очікування|Standby\nSL0|Притемнити|Dim\nSL1|Великі цифри|Large digits\nSL2|Вимкнути екран|Screen off\nSL3|Годинник|Clock\nSLT|Очікування через|Standby after\nSLB|Яскр. очікування|Standby brightness\nNEVER|ніколи|never\nYES|Увімкнено|On\nNO|Вимкнено|Off\nMAXV|Макс. напруга|Max voltage\nMINV|Мін. напруга|Min voltage\nMAXA|Макс. струм|Max current\nMAXW|Макс. потужність|Max power\nDELAY|Затримка|Delay\nRECOV|Відновлення через|Recovery after\nMANUAL|вручну|manual\nRMODE|Режим|Mode\nRM0|Керований|Controlled\nRM1|Завжди увімк.|Always on\nPWRON|Після появи мережі|After power-up\nASWAS|Як було|As before\nZERO|Обнулити енергію|Reset energy\nPRESS|натисніть +|press +\nSURE|точно? ще раз +|sure? + again\nDONE|готово|done\nWIFI|Wi-Fi|Wi-Fi\nWF0|немає зв'язку|offline\nWF1|лише роутер|router only\nWF2|підключено|connected\nBT|Bluetooth|Bluetooth\nWRST|Скинути Wi-Fi|Reset Wi-Fi\nCALV|Калібр. напруги|Voltage trim\nCALA|Калібр. струму|Current trim\nCALW|Калібр. потужності|Power trim\nTEMP|Температура|Temperature\nDEF|Заводські значення|Factory defaults\nVER|Прошивка|Firmware\nCOND|Вимкнути, коли|Turn off when\nSA|менше <|below <\nSB|більше >|above >\nTON2|Увімкнено на|On for\nTOFF2|Вимкнено на|Off for\nWORK2|Працювати|Run for\nALV|Висока напруга|Over voltage\nALA|Завеликий струм|Over current\nALW|Перевантаження|Overload\nALL|Низька напруга|Low voltage\nALN|Немає вимірювання|No measurement\nNODATA|Немає даних|No data\nACC|Облік|Metering\nPAUS|призупинено|paused\nGOES|триває|works\nALT|Час вийшов|Time is up\nBACKIN|Увімк. через|Back on in\nLIM|Межа|Limit\nROFF|Реле вимкнено|Relay is off\nRON|Реле увімкнено|Relay is on\nAON|увімкнути|turn on\nCLOSE|закрити|close\nKEEP|довго: лишити вимк.|hold: keep it off\nNAME|ВАТМЕТР|WATTMETER\nD1|Понеділок|Monday\nD2|Вівторок|Tuesday\nD3|Середа|Wednesday\nD4|Четвер|Thursday\nD5|П'ятниця|Friday\nD6|Субота|Saturday\nD7|Неділя|Sunday\nM1|січня|January\nM2|лютого|February\nM3|березня|March\nM4|квітня|April\nM5|травня|May\nM6|червня|June\nM7|липня|July\nM8|серпня|August\nM9|вересня|September\nM10|жовтня|October\nM11|листопада|November\nM12|грудня|December".split('\n')
K,UA,EN=zip(*[l.split('|') for l in W_])
A=''.join(UA+EN)
# name, size, weight, characters, all digits of one width. Which words are written in which font; every font gets just the letters it needs
def of(*k):
    k=' '.join(k).split();return ''.join(UA[K.index(x)]+EN[K.index(x)] for x in k)
D='0123456789'
DATE='D1 D2 D3 D4 D5 D6 D7 M1 M2 M3 M4 M5 M6 M7 M8 M9 M10 M11 M12'
ROWS=' PAIR FORGET NOPHONE ALN NODATA ACC PAUS GOES TARIFF PRICE DAY DAYP NIGHT NIGHTP LIM1 PR1 LIM2 PR2 PR3 TAR0 TAR1 TAR2 MDISP MPROT MREL MTAR MLINK MDEV LANG LANGV BRIGHT SND FLIP SLEEP SL0 SL1 SL2 SL3 SLT SLB NEVER YES NO MAXV MINV MAXA MAXW DELAY RECOV MANUAL RMODE RM0 RM1 PWRON ASWAS ZERO PRESS SURE DONE WIFI WF0 WF1 WF2 BT WRST CALV CALA CALW TEMP DEF VER COND SA SB TON2 TOFF2 WORK2 POWER LONGER ONIN TIME TM5 TM6 TM7 TM8 W V A KWH UAH HOUR MIN SEC'
F=[('F_CLOCK',80,600,D+':',1),('F_HUGE',60,700,D+'.–',1),('F_BIG',44,700,D+'.:–',1),('F_VAL',29,700,D+'.:<> –',1),('F_NAME',24,700,of('NAME'),0),('F_HEAD',20,600,D+', '+of('ALV ALA ALW ALL ALT ALN SMART '+DATE),0),('F_UNIT',19,600,D+':<>'+of('W V A KWH MIN HOUR'),1),
   ('F_BOLD',15,600,D+':%-.+\u2013\u00b0C '+of('PDONE PEND PTIME ENERGY SMART TIMER SETUP'+ROWS),1),('F_LIM',14,600,D+'.–',1),
   ('F_PILL',14,700,of('ON OFF AUTO ROFF RON'),0),
   ('F_TXT',14,400,D+' .:/%+\u00b0CtestS1BW'+of('PCODE PWAIT PWORK PBAD VOLT CURR ENERGY MON TUE WED THU FRI SAT SUN NOPROT COST RUN LIM NOW OFFIN WATCH BACKIN TON TOFF TWAIT TWORK ROFF'+ROWS),1),
   ('F_SMALL',12,400,'\u2013+M '+of('LIMIT CHANGE NEXT HOLD SAVE START STOP CHOOSE OPEN EXIT AON CLOSE KEEP'),0)]
def face(w,ch):
    for s in('latin','cyrillic'):
        f=ft.Face(H+'/exo-2-%s-%d-normal.woff'%(s,w))
        if f.get_char_index(ch):return f
    raise SystemExit('no glyph '+ch)
def nib(v,w,h):                                    # rows one after another, high nibble first
    v=[min(15,(x*15+127)//255) for x in v];v+=[0]*(len(v)&1)
    return bytes(v[i]<<4|v[i+1] for i in range(0,len(v),2))
data=bytearray();glyphs=[];fonts=[]
def put(b):
    i=data.find(b) if b else 0
    if i<0:i=len(data);data.extend(b)
    return i
for name,size,wt,chars,tab in F:
    g=[];faces={}
    for ch in sorted(set(chars),key=lambda c:c.encode('cp1251')):
        f=face(wt,ch);f.set_char_size(int(size*64));f.load_char(ch,ft.FT_LOAD_RENDER|ft.FT_LOAD_TARGET_LIGHT)
        b=f.glyph.bitmap;px=[b.buffer[r*b.pitch+c] for r in range(b.rows) for c in range(b.width)]
        g.append([ch,b.width,b.rows,f.glyph.bitmap_left,f.glyph.bitmap_top,f.glyph.linearHoriAdvance/65536,put(nib(px,b.width,b.rows))])
    if tab:
        m=max(x[5] for x in g if x[0].isdigit());m=math.ceil(m) if size>20 else m
        for x in g:
            if x[0].isdigit():x[3]+=round((m-x[5])/2);x[5]=m
    top=max(x[4] for x in g);bot=max(x[2]-x[4] for x in g)
    for x in g:
        if x[1] and (x[3]<0 or x[3]+x[1]>x[5]+.5):print(name,repr(x[0]),'box',x[3],x[3]+x[1],'advance %.1f'%x[5])
    for x in g:x[5]=max(x[5],x[3]+x[1])
    cap=[x[4] for x in g if x[0] in '0В'][:1]
    print(name,'glyphs',len(g),'top',top,'bottom',bot,'cap',cap,'digit adv',[x[5] for x in g if x[0]=='0'])
    fonts.append((name,len(glyphs),len(g),top,bot));glyphs+=g
# icons: drawn with cairo, kept as glyphs of one more font, codes 1...
def icon(w,h,fn):
    s=C.ImageSurface(C.FORMAT_A8,w,h);c=C.Context(s);c.set_line_cap(C.LINE_CAP_ROUND);fn(c);s.flush();d=bytes(s.get_data());st=s.get_stride()
    return w,h,[d[y*st+x] for y in range(h) for x in range(w)]
def wifi(c):
    x,y=8.5,12.2;c.arc(x,y,1.5,0,7);c.fill();c.set_line_width(1.7)
    for r in(4.4,7.4,10.4):c.arc(x,y,r,-math.pi*.75,-math.pi*.25);c.stroke()
def spk(c):
    c.move_to(.5,4);c.line_to(3.2,4);c.line_to(7.4,.6);c.line_to(7.4,11.4);c.line_to(3.2,8);c.line_to(.5,8);c.close_path();c.fill()
def snd(c):
    spk(c);c.set_line_width(1.5)
    for r in(2.9,6.1):c.arc(7.6,6,r,-.85,.85);c.stroke()
def mute(c):
    spk(c);c.set_line_width(1.5)
    for a in((10,4,14,8),(14,4,10,8)):c.move_to(*a[:2]);c.line_to(*a[2:]);c.stroke()
def shield(c):
    c.move_to(5.5,.2);c.curve_to(7,1.6,9,2.1,10.8,2.1);c.curve_to(11,7,9.6,11,5.5,13.2);c.curve_to(1.4,11,0,7,.2,2.1);c.curve_to(2,2.1,4,1.6,5.5,.2);c.fill()
def disc(x,y,r):
    def f(c):c.arc(x,y,r,0,7);c.fill()
    return f
def dash(c):c.set_line_width(6.5);c.move_to(3.25,3.5);c.line_to(8.75,3.5);c.stroke()
def tv(c):
    c.set_line_width(1.6);c.rectangle(1.8,1.8,14.4,9.4);c.stroke();c.move_to(6,14);c.line_to(12,14);c.stroke()
def plug(c):
    c.set_line_width(2);c.set_line_cap(C.LINE_CAP_BUTT)
    for x in(5.5,10.5):c.move_to(x,.3);c.line_to(x,4.5);c.stroke()
    c.move_to(2.4,4.6);c.line_to(13.6,4.6);c.line_to(13.6,7);c.curve_to(13.6,10.6,10.5,11.8,8,11.8);c.curve_to(5.5,11.8,2.4,10.6,2.4,7);c.close_path();c.fill();c.move_to(8,11);c.line_to(8,16);c.stroke()
def bolt(k,x,y):
    def f(c):
        for i,(a,b) in enumerate(((167,70),(141,110),(157,110),(152,140),(179,98),(163,98))):
            (c.line_to if i else c.move_to)((a-141)*k+x,(b-70)*k+y)
        c.close_path();c.fill()
    return f
def gear(c):
    c.set_line_cap(C.LINE_CAP_BUTT);c.set_line_width(3.4)
    for i in range(8):a=i*math.pi/4;c.move_to(8.5+4*math.cos(a),8.5+4*math.sin(a));c.line_to(8.5+8*math.cos(a),8.5+8*math.sin(a));c.stroke()
    c.set_line_width(3.4);c.arc(8.5,8.5,4.4,0,7);c.stroke()
def arrow(c):c.set_line_width(2);c.set_line_join(C.LINE_JOIN_ROUND);c.move_to(1.6,1.6);c.line_to(6.4,6.5);c.line_to(1.6,11.4);c.stroke()
def warn(c):
    c.set_line_join(C.LINE_JOIN_ROUND);c.set_line_width(2);c.move_to(12,2);c.line_to(22.4,20);c.line_to(1.6,20);c.close_path();c.fill_preserve();c.stroke()
    c.set_operator(C.OPERATOR_DEST_OUT);c.set_line_width(2.4);c.move_to(12,8);c.line_to(12,13.4);c.stroke();c.arc(12,17.2,1.4,0,7);c.fill()
def blue(c):
    c.set_line_width(1.5);c.set_line_join(C.LINE_JOIN_ROUND)
    c.move_to(1.3,4);c.line_to(7.7,10);c.line_to(4.5,13);c.line_to(4.5,1);c.line_to(7.7,4);c.line_to(1.3,10);c.stroke()
IC=[('I_WIFI',17,14,wifi),('I_SOUND',16,12,snd),('I_MUTE',16,12,mute),('I_SHIELD',11,14,shield),('I_DASH',12,7,dash),('I_DOT',5,5,disc(2.5,2.5,2.4)),
    ('I_LED',9,9,disc(4.5,4.5,4.2)),('I_CAPL',12,23,disc(11.5,11.5,11.5)),('I_CAPR',12,23,disc(.5,11.5,11.5)),('I_TV',18,15,tv),('I_PLUG',16,16,plug),('I_BOLT',10,16,bolt(.228,.6,0)),('I_GEAR',17,17,gear),('I_ARROW',8,13,arrow),('I_WARN',24,22,warn),('I_BOLT2',39,70,bolt(1,.5,0)),
    ('I_C0',6,6,disc(6,6,6)),('I_C1',6,6,disc(0,6,6)),('I_C2',6,6,disc(6,0,6)),('I_C3',6,6,disc(0,0,6)),('I_BLUE',9,14,blue)]
fonts.append(('F_ICON',len(glyphs),len(IC),0,0))
if C is None:
    import re;old=open(H+'/font.h').read();G=eval('['+re.search(r'glyphs\[\]=\{(.*?)\};\n',old)[1].replace('{','(').replace('}',')')+']')[-len(IC):];OB=bytes(eval('['+re.search(r'bits\[\]=\{(.*?)\};\n',old)[1]+']'))
    assert [(g[3],g[4]) for g in G]==[(w,h) for _,w,h,_ in IC]
for i,(n,w,h,fn) in enumerate(IC):
    if C:w,h,px=icon(w,h,fn);b=nib(px,w,h)
    else:b=OB[G[i][0]:G[i][0]+(w*h+1)//2]
    glyphs.append([chr(i+1),w,h,0,0,w,put(b)])
o='// made by fonts.py from Exo 2 (SIL Open Font License), do not edit\ntypedef struct{u16 at,adv;u8 code,w,h;s8 x,y;}glyph;       // adv in 1/8 of a pixel\ntypedef struct{u16 first;u8 n,top,bot;}font;\n'
o+='enum{%s};\n'%','.join(f[0] for f in fonts)+'enum{%s};\n'%','.join('%s=%d'%(n[0],i+1) for i,n in enumerate(IC))
o+='static const glyph glyphs[]={%s};\n'%','.join('{%d,%d,%d,%d,%d,%d,%d}'%(x[6],round(x[5]*8),x[0].encode('cp1251')[0],x[1],x[2],x[3],x[4]) for x in glyphs)
o+='static const font fonts[]={%s};\n'%','.join('{%d,%d,%d,%d}'%f[1:] for f in fonts)
o+='static const u8 bits[]={%s};\n'%','.join(map(str,data))
def cs(s):return '"'+''.join(c if ord(c)<127 else '\\%03o'%c.encode('cp1251')[0] for c in s)+'"'
o+='enum{%s};\n'%','.join('T_'+k for k in K)
blob=bytearray();at=[]
for L in(UA,EN):
    r=[]
    for s in L:
        b=s.encode('cp1251')+b'\0';i=blob.find(b)
        if i<0:i=len(blob);blob+=b
        r.append(i)
    at.append(r)
o+='static const u16 word_at[2][%d]={{%s},{%s}};\nstatic const u8 word_text[]={%s};\n'%(len(K),','.join(map(str,at[0])),','.join(map(str,at[1])),','.join(map(str,blob)))
open(H+'/font.h','w').write(o)
print('glyphs',len(glyphs)*8,'bits',len(data),'words',len(blob)+4*len(K))
