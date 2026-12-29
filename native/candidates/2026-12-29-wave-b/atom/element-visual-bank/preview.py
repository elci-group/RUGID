import os,subprocess,hashlib,json
import numpy as np
from PIL import Image,ImageDraw,ImageFont
env=os.environ|{'TEEF_TEXMAT':'1','TEEF_TEXMAT_BANK':'/tmp/astral-native-1443/clean/scene/native-bank.bin'}
raw=[];logs=[]
for i in [0,1,1]:
 p=subprocess.run(['./native',str(i)],env=env,capture_output=True,check=True)
 banner,b=p.stdout.split(b'\n',1);assert b'TexMat v1: on' in banner and len(b)==1920*1080*3
 raw.append(np.frombuffer(b,np.uint8).reshape(1080,1920,3));logs.append(p.stderr.decode())
assert np.array_equal(raw[1],raw[2])
changed=np.any(raw[0]!=raw[1],axis=2)
data=json.load(open('elements.json'));counts={}
for e in data:
 x=round(960+(e['display_col']-8.5)*.51*192);y=round(506-(4-e['display_row'])*.49*192)
 counts[e['symbol']]=int(changed[y-43:y+43,x-43:x+43].sum())
assert len(counts)==118 and min(counts.values())>0
print("sum",sum(counts.values()),"total",int(changed.sum()));assert sum(counts.values())<=int(changed.sum())
out=Image.fromarray(raw[1].copy());d=ImageDraw.Draw(out)
def ft(n,b=False):return ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans'+('-Bold' if b else '')+'.ttf',n)
white='#edf5fa';cyan='#86d8e2';muted='#99b4bf'
d.text((43,15),'RUGID ATOM  /  PERIODIC TEXMAT BANK',font=ft(42,True),fill=white)
d.text((44,70),'118 independent optical icon pages • CIAAW element identities • no isotope or nuclear modelling',font=ft(22),fill=cyan)
for e in data:
 x=round(960+(e['display_col']-8.5)*.51*192);y=round(506-(4-e['display_row'])*.49*192)
 d.text((x-25,y-35),str(e['z']),font=ft(13),fill=white)
 d.text((x,y+1),e['symbol'],font=ft(23,True),fill='#ffffff',anchor='mm',stroke_width=2,stroke_fill='#19242b')
 d.text((x,y+43),e['name'],font=ft(11),fill=white,anchor='mm')
# Legend in empty early period area: no element displaced.
d.rounded_rectangle((355,125,1225,320),14,fill='#203744',outline='#456776',width=1)
d.text((378,139),'ONE SHARED BANK, 118 ADDRESSABLE ELEMENTS',font=ft(25,True),fill=white)
d.text((378,177),'Each sphere is an artistic atomic identity icon, not a physical atom surface.',font=ft(18),fill=muted)
families={}
for e in data:families[e['family_art']]=e['color']
for i,(name,c) in enumerate(families.items()):
 xx=378+(i%5)*164;yy=220+(i//5)*43
 d.ellipse((xx,yy,xx+16,yy+16),fill=tuple(c));d.text((xx+23,yy-2),name,font=ft(16),fill=white)
d.text((43,1003),f'118 / 118 native cells changed  •  {int(changed.sum()):,} pixels  •  identical repeat rendering  •  160,952 B cooked data',font=ft(21,True),fill=cyan)
d.text((43,1040),'Element names and standard weights: CIAAW abridged table. Palette and normal/roughness/AO channels are illustrative.',font=ft(17),fill=muted)
out.save('RUGID-Periodic-TexMat-Review.jpg',quality=87)
json.dump({'raw_sha256':[hashlib.sha256(x).hexdigest() for x in raw],'all118_changed':True,'minimum_element_pixels':min(counts.values()),'changed_total':int(changed.sum()),'per_element_pixels':counts,'repeat_exact':True},open('native-proof.json','w'),indent=2)
open('native.log','w').write(''.join(logs));print(logs,'total',int(changed.sum()),'min',min(counts.values()))
