"""Build in temporary storage. Never modify the source dump or release binaries."""
from pathlib import Path as P
import hashlib,struct,binascii,shutil,subprocess,sys,tempfile
if not __debug__: raise SystemExit("Assertions required")
root=P(__file__).resolve().parent
sha=lambda x:hashlib.sha256(x).hexdigest()
base=(root/'private/zavodska_v220.bin').read_bytes()
assert sha(base)=='882cb81c603da20a1a28101e3c7f7aa412c3258afe8b6cabff0e3710c1df6d64'
y=bytearray(base[:0x81000])
def flip():
 for i in range(0x4000,0x80812,32):
  k=0x8d07^((i-0x4000)//4)
  for j in range(i,min(i+32,0x80812)):
   y[j]^=k&255;k=((k<<1)^(0x1021 if k&32768 else 0))&65535
flip()
app=y[0x4120:0x7f524]
assert sha(app)=='7172be5b2fbb23d77d56891b94d2727599d2b3bfcd85633e59a43c3f1f8153d5'
out=root/'out'
out.mkdir(exist_ok=True)
with tempfile.TemporaryDirectory(dir=out) as t:
 work=P(t)
 shutil.copytree(root/'src',work/'src')
 import os
 os.environ['Q']=str(next((root/'private/tc').glob('*/q32s')))
 (work/'factory.bin').write_bytes(app)
 subprocess.run([sys.executable,'-B','build.py','../factory.bin','../app.bin'],cwd=work/'src',check=True)
 new=(work/'app.bin').read_bytes()
assert len(new)==len(app) and new.count(b'S1BW v1.1.0')==1
y[0x4120:0x7f524]=new
for i in (0x4020,0x4000):
 h,v,o,n=struct.unpack_from('<HHII',y,i)
 j=i+32 if i==0x4000 else 0x4000+o
 struct.pack_into('<H',y,i+2,binascii.crc_hqx(y[j:i+n if i==0x4000 else j+n],0))
 struct.pack_into('<H',y,i,binascii.crc_hqx(y[i+2:i+32],0))
 print(hex(i),y[i:i+4].hex())
flip()
for name,data in [('app_s1bw_v1.1.0.bin',new),('atorch_s1bw_v1.1.0_ota.bin',y)]:
 (out/name).write_bytes(data)
 print(name,len(data),sha(data))
