from PIL import Image,ImageDraw,ImageFont
from pathlib import Path
from hashlib import sha256
import json
font=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf',24)
small=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf',16)
a=Image.new('RGB',(1600,1110),'#171d25');d=ImageDraw.Draw(a)
d.text((22,16),'TexMat edge geometry • actual native 720p Luminar comparisons',fill='white',font=font)
panels=[('brick-sharp','Brick / sharp baseline'),('brick-rounded','Brick / material-specific rounded and chipped'),('steel-sharp','Stainless / sharp baseline'),('steel-rounded','Stainless / uniform 0.85mm finished edge')]
for i,(name,label) in enumerate(panels):
 x=i%2*800;y=58+i//2*480
 im=Image.open(name+'.jpg').resize((800,450));a.paste(im,(x,y))
 d.text((x+12,y+454),label,fill='white',font=small)
d.text((22,1034),'Same source geometry, camera and light per pair. Native cooked optics enabled; only edge geometry changes.',fill='#c9d4de',font=small)
d.text((22,1061),'Authored radius/micro-surface proxies, not measured calibration. Offline dense coupon, production HOLD.',fill='#c9d4de',font=small)
a.save('TexMat-Edges-Native-Comparison.jpg',quality=92)
m=Image.new('RGB',(1280,600),'#171d25');d=ImageDraw.Draw(m)
d.text((16,12),'Matched magnified native edge detail • crop only (no synthesis)',fill='white',font=font)
for i,(name,label) in enumerate(panels):
 x=i%2*640;y=55+i//2*270
 box=(430,275,690,375) if i<2 else (300,272,560,372)
 im=Image.open(name+'.jpg').crop(box).resize((640,246))
 m.paste(im,(x,y));d.text((x+10,y+247),label,fill='white',font=small)
m.save('TexMat-Edges-Native-Macros.jpg',quality=91)
Path('jpeg-sha.json').write_text(json.dumps({p.name:sha256(p.read_bytes()).hexdigest() for p in Path('.').glob('*.jpg') if '-v' not in p.name},indent=2)+'\n')
