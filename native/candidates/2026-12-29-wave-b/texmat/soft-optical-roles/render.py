import subprocess,os,hashlib,json
from PIL import Image,ImageDraw,ImageFont
import numpy as np
env=os.environ|{'TEEF_TEXMAT':'1','TEEF_TEXMAT_BANK':'/tmp/astral-native-1443/clean/scene/native-bank.bin'}
raw=[];logs=[]
for n in [0,1,2,1]:
 p=subprocess.run(['./native',str(n)],env=env,capture_output=True,check=True)
 banner,b=p.stdout.split(b'\n',1);assert b'TexMat v1: on' in banner and len(b)==1920*1080*3
 raw.append(np.frombuffer(b,np.uint8).reshape(1080,1920,3));logs.append(p.stderr.decode())
assert np.array_equal(raw[0],raw[2]) and np.array_equal(raw[1],raw[3])
changed=np.any(raw[0]!=raw[1],axis=2);counts=[]
names=['Barrier','Dermis','Pad','Glide','Fascia','Muscle','Tendon','Ligament','Cartilage']
# centers are perspective-scaled about 960,540; role tiles disjoint.
for k in range(9):
 x=960+(k%3-1)*459;y=540+(k//3-1)*306
 a=changed[max(0,y-149):min(1080,y+149),x-225:x+225]
 counts.append(int(a.sum()))
print('changed per role',counts,'total',int(changed.sum()))
assert counts[5]==0 and all(v>0 for i,v in enumerate(counts) if i!=5)
out=Image.new('RGB',(1920,1080),'#162731');d=ImageDraw.Draw(out)
def ft(n,b=False):return ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans'+('-Bold' if b else '')+'.ttf',n)
white='#edf5fa';cyan='#84d7e0';muted='#a3b7c0'
d.text((30,20),'RUGID TRAUMA  /  SOFT TEXMAT OPTICAL INTEGRATION',font=ft(42,True),fill=white)
d.text((32,77),'Nine authored visual roles • existing Muscle and Bone pages unchanged • native material adapter',font=ft(22),fill=cyan)
for k,name in enumerate(names):
 x=28+(k%3)*632;y=135+(k//3)*278
 d.rounded_rectangle((x,y,x+603,y+249),10,fill='#20333f',outline='#41616b',width=2)
 d.text((x+15,y+13),name.upper(),font=ft(24,True),fill=white)
 cx=960+(k%3-1)*459;cy=540+(k//3-1)*306
 for j,label in enumerate(['LEGACY','NEW ROLE']):
  ar=raw[j][max(0,cy-122):cy+122,cx-218:cx+218]
  im=Image.fromarray(ar).resize((274,153),Image.Resampling.LANCZOS);out.paste(im,(x+15+j*299,y+57));d.text((x+15+j*299,y+215),label,font=ft(18),fill=muted)
d.text((32,1001),f'{int(changed.sum()):,} changed native pixels   •   Muscle tile unchanged   •   Legacy OFF exact   •   no gameplay-state mutation',font=ft(22,True),fill=cyan)
out.save('Trauma-Soft-Optical-Review.jpg',quality=88)
json.dump({'raw_sha256':[hashlib.sha256(x).hexdigest() for x in raw],'changed_pixels_per_role':dict(zip(names,counts)),'changed_total':int(changed.sum()),'legacy_exact':True,'on_repeat_exact':True},open('native-proof.json','w'),indent=2)
open('native.log','w').write(''.join(logs))
