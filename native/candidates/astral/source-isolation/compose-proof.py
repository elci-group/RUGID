import sys,hashlib,json
from pathlib import Path
from PIL import Image,ImageChops,ImageDraw,ImageFont
import numpy as np
D=Path(sys.argv[1]);O=Path(sys.argv[2]);names=['solar-10','solar-14','lunar-04','direction-14-in-10','lunar-visible-04']
font=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf',20);sfont=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf',14)
W=430;H=242;R=H+53;M=8
available=[n for n in names if (D/(n+'-off.ppm')).exists() and (D/(n+'-on.ppm')).exists()]
board=Image.new('RGB',(3*(W+M)+M,60+len(available)*R),(20,24,33));draw=ImageDraw.Draw(board)
draw.text((12,12),'ASTRAL • NATIVE CELESTIAL DIRECT SOURCE ISOLATION',font=font,fill='#e2eced')
draw.text((12,40),'Identical camera and retained sky/LED, actual 1280×720 native frames; difference visualization only is amplified.',font=sfont,fill='#a6b6c5')
stats={}
for i,n in enumerate(available):
 off=Image.open(D/(n+'-off.ppm')).convert('RGB');on=Image.open(D/(n+'-on.ppm')).convert('RGB')
 a=np.asarray(off,dtype=np.int16);b=np.asarray(on,dtype=np.int16);d=np.abs(a-b);k=64 if 'lunar' in n else 5
 diff=Image.fromarray(np.asarray(np.clip(d*k,0,255),dtype=np.uint8))
 y=63+i*R
 draw.text((M,y),n.upper()+'  |  OFF',font=font,fill='#eef6f8')
 draw.text((W+2*M,y),'ON',font=font,fill='#eef6f8')
 q=int(np.count_nonzero(np.any(a!=b,axis=2)));maxch=int(d.max())
 draw.text((2*W+3*M,y),f'DIFFERENCE ×{k}',font=font,fill='#eef6f8')
 for j,im in enumerate((off,on,diff)):board.paste(im.resize((W,H),Image.Resampling.LANCZOS),(M+j*(W+M),y+28))
 draw.text((2*W+3*M,y+H+31),f'{q:,} pixels  ·  max unamplified channel {maxch}',font=sfont,fill='#b0e3e8')
 stats[n]={'size':off.size,'changed_rgb_pixels':q,'max_channel_delta':maxch,'sum_abs_channel_delta':int(d.sum()),'off_ppm_sha256':hashlib.sha256((D/(n+'-off.ppm')).read_bytes()).hexdigest(),'on_ppm_sha256':hashlib.sha256((D/(n+'-on.ppm')).read_bytes()).hexdigest(),'difference_visual_multiplier':k}
 for suf,im in [('off',off),('on',on)]:im.save(O/(n+'-'+suf+'.jpg'),quality=93,subsampling=0)
board.save(O/'Astral-Direct-Isolation-Review.jpg',quality=93,subsampling=0)
(O/'pixel-audit.json').write_text(json.dumps(stats,indent=2))
print(json.dumps(stats,indent=2))
