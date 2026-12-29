import struct,zlib,json,math
from pathlib import Path
import numpy as np
from PIL import Image,ImageDraw,ImageFont
D=Path('/tmp/picc-cycle');fontpath='/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf'
def font(n):return ImageFont.truetype(fontpath,n)
palette=['#71808b','#53bbef','#60dfac','#f1b475','#f2d46d','#bf9bf4','#ec80aa']
image=Image.new('RGB',(1480,950),'#111a22');draw=ImageDraw.Draw(image)
draw.text((28,17),'TERRA • Commercial vehicle rolling ownership',font=font(30),fill='white')
draw.text((28,57),'Exact source triangles • displayed old ownership versus repaired native grouping • travel = 0.64 m',font=font(18),fill='#99b8c8')
for row,name in enumerate(['Truck','Van']):
 j=json.loads(Path(name+'.json').read_text());raw=zlib.decompress((D/(name+'.meshz')).read_bytes()[20:])
 dt=np.dtype([('flags','u1',(8,)),('p','<f4',(3,5))]);a=np.frombuffer(raw,dtype=dt);old=a['flags'][:,4];tags=np.zeros(len(old),'u1')
 for obj,par,first,n,t in j['ranges']:tags[first:first+n]=t
 false=(old!=0)&(tags==0);missing=(old==0)&(tags!=0)
 for col,correct in enumerate([False,True]):
  xyz=a['p'][:,:,:3].copy()
  if correct:
   if j['orientation_180']:xyz[:,:,0]*=-1;xyz[:,:,2]*=-1
   for tag,(x,y,z,r,n) in enumerate(j['native_pivots'],1):
    if not n:continue
    mask=tags==tag;p=np.array([x,y,z]);v=xyz[mask]-p;c,s=math.cos(.64/r),math.sin(.64/r);xyz[mask]=np.stack((v[:,:,0]*c+v[:,:,1]*s,-v[:,:,0]*s+v[:,:,1]*c,v[:,:,2]),axis=2)+p
  # old: actual native legacy disabled wheel roll, not hypothetical spin shown.
  x0=18+740*col;y0=96+row*414;w=722;h=396;draw.rounded_rectangle((x0,y0,x0+w,y0+h),radius=12,fill='#21313d')
  draw.text((x0+16,y0+11),name+' • '+('corrected source ownership' if correct else 'legacy rotation disabled'),font=font(19),fill='#70e8b9' if correct else '#ffc378')
  sx=xyz[:,:,0];sy=xyz[:,:,1];scale=min((w-50)/(sx.max()-sx.min()),(h-90)/(sy.max()-sy.min())); ox=x0+w/2-scale*(sx.max()+sx.min())/2;oy=y0+h-54+scale*sy.min()
  draw.line((x0+20,oy,x0+w-20,oy),fill='#536b76',width=2)
  # +Z near side, sorted far to near
  for i in np.argsort(xyz[:,:,2].mean(axis=1)):
   v=xyz[i];pts=[(ox+p[0]*scale,oy-p[1]*scale) for p in v]
   if correct and tags[i]:c=palette[tags[i]]
   elif not correct and false[i]:c='#ffa845'
   elif not correct and missing[i]:c='#dc6fa8'
   else:
    r,g,b=map(int,a['flags'][i,1:4]);c=(int(r*.65+45),int(g*.65+48),int(b*.65+50))
   draw.polygon(pts,fill=c)
  if correct:
   for i,(x,y,z,r,n) in enumerate(j['native_pivots'],1):
    if not n or z<0:continue
    qx=ox+x*scale;qy=oy-y*scale;dr=r*scale
    draw.ellipse((qx-dr,qy-dr,qx+dr,qy+dr),outline=palette[i],width=2)
    draw.ellipse((qx-4,qy-4,qx+4,qy+4),fill='white')
   label=f'{sum(tags!=0):,} rolling triangles • {sum(tags==0):,} stationary'
  else:label=f'{int(false.sum()):,} false tags • {int(missing.sum()):,} missing roll tags'
  draw.text((x0+16,y0+h-36),label,font=font(17),fill='#e6eef3')
image.save('TEEF-Terra-Commercial-Axles-Review.jpg',quality=91)
