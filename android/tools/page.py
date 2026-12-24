# one page from assets/index.html: the fonts are put into it
import sys,re,base64,pathlib
a=pathlib.Path(__file__).resolve().parent.parent/'assets'
s=(a/'index.html').read_text('utf8')
s=re.sub(r"url\(([\w-]+\.woff)\)",lambda m:'url(data:font/woff;base64,%s)'%base64.b64encode((a/m[1]).read_bytes()).decode(),s)
s=s.replace('@VER@',re.search('versionName="([^"]*)',(a.parent/'AndroidManifest.xml').read_text('utf8'))[1])
pathlib.Path(sys.argv[1]).write_text(s,'utf8')
