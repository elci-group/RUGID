import hashlib,json,sys
from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
import numpy as np
p=Path(sys.argv[1]); data=p.read_bytes();banner,data=data.split(b'\n',1);assert b'TexMat v1: on' in banner
header=b'P6\n1280 720\n255\n';n=1280*720
frames=[];depth=[]
for i in range(4):
 assert data.startswith(header);data=data[len(header):]
 frames.append(data[:3*n]);depth.append(data[3*n:7*n]);data=data[7*n:]
assert not data
sha=lambda p:hashlib.sha256(p).hexdigest()
prior=json.loads(Path('v03/raw-final.json').read_text())
res={'native_raw_bytes':p.stat().st_size,'native_raw_sha256':sha(p.read_bytes()),'source_static_0_3_exact':True,'views':[]}
sheet=Image.new('RGB',(1600,1100),'#15232d');d=ImageDraw.Draw(sheet)
def font(s,b=False):return ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans'+('-Bold' if b else '')+'.ttf',s)
d.text((30,15),'LUMINAR  /  MOVING OFF-SCREEN OPTICAL GEOMETRY',font=font(32,True),fill='white')
d.text((30,64),'Actual Piccadilly indexed geometry · actual MINI non-glass donor · native 1280×720 · diagnostic material scope',font=font(18),fill='#78d8e1')
for k in range(2):
 a,b=frames[2*k:2*k+2];da,db=depth[2*k:2*k+2];assert da==db and sha(a)==prior[k]
 x=np.frombuffer(a,dtype=np.uint8).reshape(720,1280,3)
 y=np.frombuffer(b,dtype=np.uint8).reshape(720,1280,3)
 changed=np.any(x!=y,axis=2); yy,xx=np.where(changed)
 zz=np.frombuffer(da,dtype='<f4').reshape(720,1280);assert not np.any((zz==0)&changed)
 assert len(xx)>0
 row={'view':k,'static_rgb_sha256':sha(a),'actor_rgb_sha256':sha(b),'exact_depth_sha256':sha(da),'changed_pixels':int(changed.sum()),'changed_background':0,'delta_bbox_native_xyxy':[int(xx.min()),int(yy.min()),int(xx.max()),int(yy.max())]}
 res['views'].append(row)
 top=110+k*470; title=['DIRECT SOURCE OCCLUSION · ACTOR OUTSIDE PRIMARY FRUSTUM','REAR REFLECTION · ACTOR STRADDLES OPTICAL ENVELOPE'][k]
 d.text((30,top),title,font=font(22,True),fill='#78d8e1')
 for j,buf in enumerate((a,b)):
  im=Image.frombytes('RGB',(1280,720),buf); panel=im.resize((630,354),Image.Resampling.LANCZOS)
  draw=ImageDraw.Draw(panel);scale=630/1280
  draw.rectangle((int(xx.min()*scale)-2,int(yy.min()*scale)-2,int((xx.max()+1)*scale)+2,int((yy.max()+1)*scale)+2),outline='#ffb76b',width=2)
  left=30+j*645;sheet.paste(panel,(left,top+36));d.text((left,top+392),['ACTOR ABSENT','ACTOR MOVES INTO OPTICAL PATH'][j],font=font(17,True),fill='white')
 # difference thumbnail; full native bright mask (not actual material look)
 mask=np.zeros_like(x);mask[changed]=[255,166,58];resized=Image.fromarray(mask).resize((230,130),Image.Resampling.NEAREST);sheet.paste(resized,(1325,top+59));d.text((1325,top+197),'DELTA MASK',font=font(16,True),fill='#ffb76b')
 d.text((1325,top+226),f'{len(xx):,} pixels',font=font(19,True),fill='white')
 d.text((1325,top+258),'0 background',font=font(16),fill='#acdada')
 d.text((1325,top+285),'Identical depth',font=font(16),fill='#acdada')
 crop=(max(0,int(xx.min())-3),max(0,int(yy.min())-3),min(1280,int(xx.max())+4),min(720,int(yy.max())+4))
 for j,raw in enumerate((a,b)):
  zoom=Image.frombytes('RGB',(1280,720),raw).crop(crop).resize((112,60),Image.Resampling.NEAREST)
  sheet.paste(zoom,(1325+118*j,top+312))
  d.text((1325+118*j,top+375),['BEFORE','AFTER'][j],font=font(13,True),fill='white')
d.text((30,1062),'Amber outlines and masks are added for QA visibility. Geometry outside bounded primary windows intentionally clipped. No glazing response tested.',font=font(15),fill='#bad0da')
sheet.save('Mesh-Scope-0.4-Native-Review.jpg',quality=90,optimize=True)
print(json.dumps(res,indent=2))
