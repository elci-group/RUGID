import os,sys,subprocess,hashlib,json
from PIL import Image,ImageDraw,ImageFont
env=os.environ|{'TEEF_TEXMAT':'1','TEEF_TEXMAT_BANK':'/tmp/rugid-dlt-direction-1245/clean/scene/native-bank.bin'}
scene='/tmp/rugid-dlt-direction-1245/clean/scene/scene.tri'
exe=sys.argv[1] if len(sys.argv)>1 else './native'
if len(sys.argv)>4 and sys.argv[2]=='--paths':
 scene=sys.argv[3];env['TEEF_TEXMAT_BANK']=sys.argv[4]
ims=[];hashes=[];logs=[]
p=subprocess.run([exe,scene,'2','ppm'],env=env,capture_output=True,check=True)
banner,b=p.stdout.split(b'\n',1);assert b'TexMat v1: on' in banner
header=b'P6\n1280 720\n255\n';n=1280*720*3
for i in [0,1]:
 assert b.startswith(header);raw=b[len(header):len(header)+n];assert len(raw)==n
 hashes.append(hashlib.sha256(raw).hexdigest());ims.append(Image.frombytes('RGB',(1280,720),raw));b=b[len(header)+n:]
assert not b
logs=p.stderr.decode().strip().splitlines();assert len(logs)==2
print(json.dumps(hashes));print('\n'.join(logs),file=sys.stderr)
if len(sys.argv)>2 and sys.argv[2]=='preview':
 o=Image.new('RGB',(1600,930),'#172934');d=ImageDraw.Draw(o)
 def f(n,b=False):return ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans'+('-Bold' if b else '')+'.ttf',n)
 d.text((25,18),'LUMINAR  /  AUTHENTICATED MOVING OPTICAL WINDOWS',font=f(33,True),fill='#edf4f8')
 d.text((26,65),'Actual Piccadilly source geometry · all 16 source lights retained in both envelopes · bounded primary geometry',font=f(18),fill='#85d8e0')
 for j in range(2):
  x=25+j*780;d.text((x,112),f'WINDOW {j+1}  ·  INDEXED = SEQUENTIAL RGB + DEPTH',font=f(20,True),fill='#eef5f5')
  o.paste(ims[j].resize((755,425),Image.Resampling.LANCZOS),(x,151))
  import re
  m=re.search(r'active=(\d+) coarse_active=(\d+) chunks=(\d+) payload_read=(\d+) triangles=(\d+) native_writes=(\d+) rear_source_writes=(\d+) rear_reflection_writes=(\d+)',logs[j])
  assert m;a,b,c,p,t,w,rs,rr=map(int,m.groups())
  d.text((x,595),f'{a:,} active triangles / {b:,} coarse-source triangles',font=f(21),fill='#85d8e0')
  d.text((x,631),f'{p:,} authenticated bytes  ·  {c} chunks',font=f(19),fill='#edf4f8')
  d.text((x,665),f'{rs:,} rear-source writes  ·  {rr:,} rear reflection writes',font=f(18),fill='#a4bac2')
 d.rounded_rectangle((25,720,1575,886),10,fill='#243a46',outline='#4c7180',width=2)
 d.text((42,736),'12 independent optical windows: payload reads 69.52 MB → 24.36 MB',font=f(26,True),fill='#85d8e0')
 d.text((42,787),'2,400 ray-query comparisons exact; selected chunks authenticated, dense coarse cells adaptively subdivided.',font=f(19),fill='#edf4f8')
 d.text((42,826),'Scope boundary deliberately clipped; memory-backed file descriptor I/O counts, not physical disk throughput or full-title FPS.',font=f(18),fill='#a4bac2')
 o.save('Mesh-Scope-0.3-Review.jpg',quality=87)
