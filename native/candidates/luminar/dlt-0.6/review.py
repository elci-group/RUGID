from PIL import Image, ImageDraw, ImageFont
import gzip
import numpy as np
im=[]
for n in ['collimated-source','finite-cone-source']:
 with gzip.open(n+'.ppm.gz','rb')as f:im.append(Image.open(f).convert('RGB'))
a,b=[np.asarray(i) for i in im];d=np.max(np.abs(a.astype('int16')-b.astype('int16')),2);h=np.zeros_like(a);h[:,:,0]=np.minimum(d*3,255);h[:,:,1]=np.minimum(d*1.1,255);h[:,:,2]=40
out=Image.new('RGB',(1260,810),'#111923');dr=ImageDraw.Draw(out);ft=lambda x:ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf',x)
dr.text((20,10),'LUMINAR DLT 0.6 · FINITE SOURCE CONE',font=ft(30),fill='white')
dr.text((20,49),'Native 720p Frame | same camera, same geometry, same emitter flux and visible apertures',font=ft(17),fill='#9fc6d5')
for i,(p,t) in enumerate(zip(im,['0.5 · collimated source illumination','0.6 · finite cone illumination (16 angular samples)'])):
 x=12+624*i;dr.text((x,83),t,font=ft(18),fill='#e1f4fc');out.paste(p.resize((612,344),Image.Resampling.LANCZOS),(x,111))
dr.text((12,473),'Source-only difference (RGB intensity ×3)',font=ft(18),fill='#e1f4fc');out.paste(Image.fromarray(h).resize((520,293),Image.Resampling.LANCZOS),(12,498))
for y,line in enumerate(['360,604 geometry pixels changed','0 background pixels changed','Same source power, depth and camera boundaries','1,664,407 cone rays vs 429,192 collimated','Max energy residual: 5.09 × 10⁻¹³','Controlled scene · not yet full-game or PS4']):
 dr.text((565,520+y*37),line,font=ft(20 if y<2 else 16),fill='#a1e5cb' if y<2 else '#c6d7df')
out.save('DLT06-native-comparison.jpg',quality=88)
