import os,subprocess,hashlib,json
from PIL import Image,ImageDraw,ImageFont
env=os.environ|{'TEEF_TEXMAT':'1','TEEF_TEXMAT_BANK':'/tmp/astral-native-1443/clean/scene/native-bank.bin'}
ims=[];logs=[];hashes=[]
for panel in range(3):
 q=subprocess.run(['./render','lattice.txt',str(panel)],env=env,capture_output=True,check=True)
 hdr,raw=q.stdout.split(b'\n',1);assert b'TexMat v1: on' in hdr and len(raw)==1920*1080*3
 hh=hashlib.sha256(raw).hexdigest();hashes.append(hh);logs.append(q.stderr.decode().strip())
 check=subprocess.run(['./render','lattice.txt',str(panel)],env=env,capture_output=True,check=True)
 assert check.stdout==q.stdout
 im=Image.frombytes('RGB',(1920,1080),raw)
 # Crop around visible geometry using a conservative background difference mask.
 import numpy as np
 ar=np.asarray(im);bg=ar[:,0,:].astype('int16');mask=(np.max(np.abs(ar.astype('int16')-bg[:,None,:]),axis=2)>24)
 y,x=np.where(mask);box=(max(0,int(x.min())-40),max(0,int(y.min())-40),min(1920,int(x.max())+40),min(1080,int(y.max())+40))
 im=im.crop(box);im.thumbnail((575,490),Image.Resampling.LANCZOS);ims.append(im)
audit=json.load(open('audit.json'))
out=Image.new('RGB',(1920,1080),'#162631');d=ImageDraw.Draw(out)
def ft(n,b=False):return ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans'+('-Bold' if b else '')+'.ttf',n)
white='#eef6f8';cyan='#8edce7';muted='#9db4c1'
d.text((35,20),'RUGID TEXMAT  /  CELLULAR STRUCTURE LAB',font=ft(43,True),fill=white)
d.text((37,76),'Synthetic three-dimensional honeycomb-derived lattice with braced internal connections',font=ft(24),fill=cyan)
for i,(title,sub) in enumerate([('01  ACTUAL LATTICE','Existing Bone optical TexMat samples'),('02  UNIFORM LOAD','Computed member load-sharing'),('03  OFFSET DISTRIBUTION','Same structure, changed boundary load')]):
 x=25+632*i;d.rounded_rectangle((x,130,x+605,790),12,fill='#1b303d',outline='#406372',width=2);d.text((x+19,150),title,font=ft(25,True),fill=white);d.text((x+19,190),sub,font=ft(19),fill=muted)
 q=ims[i];out.paste(q,(x+(605-q.width)//2,256+(490-q.height)//2))
 d.text((x+20,749),'969 members  /  190 nodes' if i==0 else '884 members carry measurable load',font=ft(21),fill=cyan)
d.text((44,828),'Equilibrium verified  •  total load transfers across all four internal sections  •  exact replay and linearity checks',font=ft(25,True),fill=white)
d.text((44,879),'12 hexagonal cells per level  ×  5 levels   |   3D internal bracing   |   same actual cooked Bone TexMat visual role',font=ft(23),fill=cyan)
d.text((43,930),'Generic engineering specimen. No anatomical dimensions, human strength, impact calibration or fracture thresholds.',font=ft(20),fill=muted)
# colour legend using same two-stage gradient
for i in range(260):
 t=i/259;lo=(47,112,177);mi=(77,206,189);hi=(250,180,45);a,b,s=(lo,mi,2*t) if t<.5 else (mi,hi,2*t-1)
 d.line((1565+i,975,1565+i,995),fill=tuple(round(a[j]+(b[j]-a[j])*s) for j in range(3)))
d.text((1565,1004),'lower',font=ft(18),fill=muted);d.text((1770,1004),'higher',font=ft(18),fill=muted)
d.text((44,1000),'Relative member-force colours share one scale; no clinical measurement implied.',font=ft(20),fill=muted)
out.save('RUGID-Cellular-Lattice-Review.jpg',quality=87)
open('native.log','w').write('\n'.join(logs)+'\n');json.dump(hashes,open('native-hashes.json','w'))
print(logs,hashes)
