from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
import json
D=Path(__file__).parent;q=json.loads((D/'native-proof.json').read_text())
W,H=1920,1295
im=Image.new('RGB',(W,H),(22,27,33));draw=ImageDraw.Draw(im)
font='/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf';bold='/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf'
def txt(pos,s,size=22,color='#dce4e8',b=False):draw.text(pos,s,font=ImageFont.truetype(bold if b else font,size),fill=color)
txt((25,14),'SOL WAVE 11  /  ELBIO CLUB-RUSH OPTICAL RECOVERY',35,b=True)
txt((25,57),'39,952 exact shipped triangles  •  7 recovered source roles / metric UV  •  no geometry change',21)
for j,s in enumerate(['LEGACY FLAT TINT  /  NATIVE','RECOVERED TEXMAT  /  NATIVE','FINAL TARGET MASK  /  amber = changed']):txt((j*640+11,94),s,19,b=True)
for i,n in enumerate(['Whole clump (left clone remains flat)','Fertile culm close view','Root / dry basal sheath close view']):
 y=122+i*381
 for j,s in enumerate(['off.jpg','on.jpg','mask.png']):
  a=Image.open(D/f'view{i}-{s}').resize((640,360),Image.Resampling.LANCZOS if j<2 else Image.Resampling.NEAREST)
  im.paste(a,(j*640,y))
 v=q['views'][i];txt((11,y+361),f'{n}  |  changed {v["changed_pixels"]:,} / target {v["visible_role_pixels"]:,} pixels  |  max RGB delta {v["max_channel_delta"]}/255',17)
txt((24,1270),'Actual 1280×720 CPU Frame output, downscaled for review. Private optics only; visual fidelity, live title, browser placement and PS4 HOLD.',17)
im.save(D/'SOL-ClubRush-Review.jpg',quality=92,optimize=True)
