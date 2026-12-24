# two pages from assets/index.html, Ukrainian and English: the fonts are put into them, and assets/en.json has the English texts
import sys,re,base64,json,pathlib
a=pathlib.Path(__file__).resolve().parent.parent/'assets';out=pathlib.Path(sys.argv[1])
s=(a/'index.html').read_text('utf8')
words=json.loads((a/'en.json').read_text('utf8'));used=set()
def word(m):used.add(m[0]);return words[m[0]]
en=re.sub('|'.join(re.escape(k) for k in sorted(words,key=len,reverse=True)),word,s)
left=[l for l in re.sub(r'//.*|unicode-range[^}]*|Українська','',en).split('\n') if re.search('[А-Яа-яІіЇїЄєҐґ]',l)]
if left or set(words)-used:sys.exit('en.json: no English for:\n%s\nnot used: %s'%('\n'.join(left),set(words)-used))
ver=re.search('versionName="([^"]*)',(a.parent/'AndroidManifest.xml').read_text('utf8'))[1]
for name,t in(('uk.html',s),('en.html',en)):
    t=re.sub(r"url\(([\w-]+\.woff)\)",lambda m:'url(data:font/woff;base64,%s)'%base64.b64encode((a/m[1]).read_bytes()).decode(),t)
    (out/name).write_text(t.replace('@VER@',ver),'utf8')
