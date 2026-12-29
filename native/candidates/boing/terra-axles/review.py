from PIL import Image, ImageDraw, ImageFont
import struct,zlib,json,math
from pathlib import Path
import numpy as np
from collections import defaultdict
D=Path('/tmp/picc-cycle')
E={x['name']:x for x in json.loads((D/'vehicle-export.json').read_text())}
img=Image.new('RGB',(1120,892),'#101923');draw=ImageDraw.Draw(img)
font=lambda n:ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf',n)
draw.text((26,16),'TEEF · AXLE OWNERSHIP REPAIR',font=font(26),fill='#edf6fc')
draw.text((26,55),'Source mesh side projection at 0.32 m travel · amber = geometry wrongly assigned to wheel roll',font=font(15),fill='#a7c6d5')
for r,name in enumerate(['Lime20','LimeGen4','LimeScooter']):
 j=json.loads(Path(name+'.json').read_text());raw=zlib.decompress((D/(name+'.meshz')).read_bytes()[20:])
 dt=np.dtype([('flags','u1',(8,)),('p','<f4',(3,5))]);a=np.frombuffer(raw,dtype=dt)
 pos=a['p'][:,:,:3].copy();old=a['flags'][:,4];tags=np.zeros(len(old),'u1')
 for obj,parent,start,count,tag in j['ranges']:tags[start:start+count]=tag
 wrong=(old!=0)&(tags==0)
 for col,correct in enumerate([False,True]):
  xyz=pos.copy()
  if correct:
   piv=[(q['centre'],q['tread_radial_max']) for q in j['pivots']];tt=tags
  else:
   piv=[(q[:3],q[3]) for q in E[name]['wheel_groups'][:2]];tt=old
  for tag in range(1,5 if not correct else 3):
   p,rad=piv[(tag-1)%2];p=np.array([p[0],p[1],0]);mask=tt==tag;v=xyz[mask]-p;c,s=math.cos(.32/rad),math.sin(.32/rad)
   xyz[mask]=np.stack((v[:,:,0]*c+v[:,:,1]*s,-v[:,:,0]*s+v[:,:,1]*c,v[:,:,2]),axis=2)+p
  ox=280+560*col;oy=313+r*263;scale=174
  draw.rounded_rectangle((18+560*col,87+r*263,542+560*col,342+r*263),radius=12,fill='#192a35')
  draw.text((31+560*col,95+r*263),name+'  '+('corrected' if correct else 'previous'),font=font(17),fill='#90e0c4' if correct else '#ffbf72')
  draw.line((31+560*col,oy-8,530+560*col,oy-8),fill='#52717e',width=1)
  for i in np.argsort(xyz[:,:,2].mean(axis=1)):
   v=xyz[i];pts=[(ox+p[0]*scale,oy-8-p[1]*scale) for p in v]
   color=(255,163,53) if wrong[i] else tuple(int(x) for x in a['flags'][i,1:4])
   draw.polygon(pts,fill=color)
  draw.text((35+560*col,oy+9),f'{int(wrong.sum()):,} previously wrongly rotating triangles' if not correct else 'All chassis-owned vertices remain fixed',font=font(13),fill='#e7eef4')
img.save('axle-review.jpg',quality=87)
