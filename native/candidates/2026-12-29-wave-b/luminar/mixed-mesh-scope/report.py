from PIL import Image,ImageDraw,ImageFont
import io,subprocess,os,hashlib,json,sys
exe,scene,bank=sys.argv[1:4];env=os.environ|{'TEEF_TEXMAT':'1','TEEF_TEXMAT_BANK':bank}
hashes={};imgs=[]
for k in [1,7]:
 r=subprocess.run([exe,scene,str(k),'proof'],env=env,check=True,capture_output=True)
 print(r.stderr.decode().strip(),file=sys.stderr)
 i=r.stdout.find(b'P6\n');assert i>=0
 im=Image.open(io.BytesIO(r.stdout[i:]));assert im.size==(1280,1440)
 for j in range(2):
  a=im.crop((0,j*720,1280,(j+1)*720));hashes[f'{k}-{j}']=hashlib.sha256(a.tobytes()).hexdigest();imgs.append(a)
print(json.dumps(hashes,sort_keys=True))
if len(sys.argv)>4:
 s=Image.new('RGB',(1280,820),'#111922');d=ImageDraw.Draw(s)
 font='/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf';head=ImageFont.truetype(font,23);body=ImageFont.truetype(font,17)
 d.text((12,8),'Luminar mesh optics | actual Piccadilly geometry, 720p native',font=head,fill='#f5d170')
 for j,label in enumerate(['Camera-only negative control','Optical world (camera-independent)','Camera-only negative control','Optical world (camera-independent)']):
  p=imgs[j];p.thumbnail((626,352));x=10+(j%2)*635;y=60+(j//2)*380;s.paste(p,(x,y));d.text((x,y-23),label,fill='#e9e9ec',font=body)
 d.text((12,800),'Diagnostic single-bounce material response; not final DLT city transport or production lighting.',fill='#aab7bd',font=body)
 s.save(sys.argv[4],quality=84,optimize=True)
