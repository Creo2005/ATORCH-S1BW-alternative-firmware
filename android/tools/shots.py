# pictures of the page in Chrome with a made-up device; for looking at the design and for errors in the script. shots.py uk | en
import subprocess,json,sys,pathlib,time
from playwright.sync_api import sync_playwright
T=pathlib.Path(__file__).resolve().parent;L=sys.argv[1];EN=L=='en';O=pathlib.Path('/tmp/shots')/L;O.mkdir(parents=True,exist_ok=True)
subprocess.run([sys.executable,T/'page.py',O],check=True)
def w(uk,en):return en if EN else uk
# text cut off or wider than its place, and Ukrainian left in the English page
CHECK='''()=>{var r=[],e=document.documentElement;if(e.scrollWidth>innerWidth)r.push('page wide '+e.scrollWidth);
document.querySelectorAll('body *').forEach(x=>{if(!x.offsetParent||x.closest('svg'))return;var b=x.getBoundingClientRect();if(b.width&&(b.right>innerWidth+1||b.left<-1))r.push('outside: '+x.textContent.slice(0,40));
if(!x.children.length&&x.scrollWidth>x.clientWidth+1&&getComputedStyle(x).display!='inline')r.push('cut: '+x.textContent.slice(0,40))});
if(e.lang=='en'&&/[\\u0400-\\u04ff]/.test(document.body.innerText.replace(/Українська/g,'')))r.push('uk: '+document.body.innerText.match(/.*[\\u0400-\\u04ff].*/g));return r}'''
MOCK='''window.LOG=[];window.A=new Proxy({},{get:(t,k)=>(...a)=>{LOG.push([k,...a]);if(k=='records')setTimeout(()=>records([{id:"1.csv",n:"'''+w('Холодильник','Fridge')+'''",t0:Date.now()-9e7,t1:Date.now()-1e7,c:80000,wh:812.4,avg:36.6,max:182.3,cost:3.5},{id:"2.csv",n:"",t0:Date.now()-9e8,t1:Date.now()-899e6,c:900,wh:4.231,avg:15.2,max:1890,cost:0}]),0)}});'''
VAL={1:1,9:0,18:4123,19:92831,20:22840,101:432,102:12345,103:5,104:2650,105:1600,106:3500,107:0,108:7,109:2,110:30,111:1,112:0,117:3,118:0,119:5,120:10,121:2000,122:1,123:28573,125:3600,126:28800,127:900,128:2700,129:28800,130:7200,131:0,132:0,133:4998,134:98,136:2,137:1,138:2,139:1,141:1800,142:0,144:432,145:216,146:7,147:23,148:1,149:"v1.1.0",150:100,151:432,152:600,153:500,154:1000,155:1000,156:1000,158:1,159:2,160:1,162:0,163:0,164:2345,165:0}
with sync_playwright() as p:
 b=p.chromium.launch(executable_path=subprocess.getoutput('which google-chrome'),args=['--no-sandbox'])
 g=b.new_page(viewport={'width':392,'height':780},device_scale_factor=1.5);bad=[]
 g.on('pageerror',lambda e:bad.append(str(e)));g.on('console',lambda m:bad.append(m.text) if m.type=='error' else 0);g.add_init_script(MOCK)
 g.goto('file://'+str(O/(L+'.html')));J=g.evaluate
 def shot(n):g.wait_for_timeout(350);bad.extend(n+': '+x for x in J(CHECK));g.screenshot(path=str(O/(n+'.png')))
 def st(s,n='',k=True):J('state(%s)'%json.dumps({'s':s,'n':n,'k':k,'l':0}))
 def val(**k):J('values(%s)'%json.dumps({a[1:]:v for a,v in k.items()}))
 st('pair',k=False);shot('pair1');g.click('.lite[data-do=other]');assert J('LOG.slice(-1)[0]')==['language',w(2,1),''];g.click('text='+w('Бачу код','I see the code'));g.type('#c','123');shot('pair2');g.type('#c','456');st('search');shot('pair3');assert J('LOG.slice(-1)[0]')==['pair',123456]
 st('pair',w('Код не збігся. На екрані вже новий','The code did not match. There is a new one on the screen'),False);shot('pair4');st('perm',k=False);shot('perm')
 st('on');J('hist(Array.from({length:1500},(_,i)=>[Date.now()-1500000+i*1000,228+Math.sin(i/90)*2+Math.random(),4,i%400<250?900+Math.random()*40:60]))');J('values(%s)'%json.dumps(VAL));shot('home')
 val(_132=1,_142=43,_1=0,_19=0,_18=0);shot('alarm');val(_132=0,_142=0,_1=1,_19=123,_162=7,_163=754,_165=1);shot('run')
 g.click('nav button:nth-child(2)');shot('auto');val(_162=0,_9=1234);shot('auto2');val(_9=0)
 g.click('nav button:nth-child(3)');J('running({n:"'+w('Чайник','Kettle')+'",t0:Date.now()-65000,wh:33.2,avg:1840,max:1902.5})');shot('recs');J('running("")')
 g.click('nav button:nth-child(4)');shot('sets');J("document.querySelector('#sets').scrollTop=620");shot('sets2');J("document.querySelector('#sets').scrollTop=9999");shot('sets3');g.click('[data-do=lang]');shot('lang');g.click('.opt >> text=English');assert J('LOG.slice(-1)[0]')==['language',2,'sets']
 J("edit(104)");shot('num');g.fill('#x','100');g.click('#ok');shot('numbad');g.fill('#x',w('255,5','255.5'));g.click('#ok');assert J('LOG.slice(-1)[0][1]')=='[[104,2,2555]]',J('LOG')
 J("edit(117)");shot('choice');g.click('text='+w('Великі цифри','Large digits'));assert J('LOG.slice(-1)[0][1]')=='[[117,4,1]]'
 J("edit(125)");shot('time');g.click('.chips >> text='+w('30 хв','30 min'));g.click('#ok');assert J('LOG.slice(-1)[0][1]')=='[[125,2,1800]]',J('LOG.slice(-1)')
 val(_19=92831,_18=4123);J("cal(20)");g.fill('#x',w('230,0','230.0'));g.click('#ok');shot('cal');g.click('#ok');assert J('LOG.slice(-1)[0][1]')=='[[154,2,1007]]',J('LOG.slice(-1)')
 J("DO.factory()");shot('ask');assert J('back()');st('wait',w('Прилад не поруч або з ним працює інша програма','The device is away or used by another app'));g.click('nav button:nth-child(1)');shot('lost')
 g.set_viewport_size({'width':360,'height':592});st('on');shot('small');g.set_viewport_size({'width':412,'height':860});val(_1=1,_19=3298765,_123=1234567,_102=5333333);shot('tall')
 
 for d in J('Object.keys(D)'):J('edit(%s)'%d);g.wait_for_timeout(20);bad.extend('edit '+d+': '+x for x in J(CHECK));J('back()')
 print(L,'errors',sorted(set(bad)));b.close()
