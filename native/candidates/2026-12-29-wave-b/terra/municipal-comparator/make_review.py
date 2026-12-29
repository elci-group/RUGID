from PIL import Image,ImageDraw,ImageFont
from pathlib import Path
import json
P=Path(__file__).resolve().parent
regular='/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf';bold='/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf'
def font(n,b=False):return ImageFont.truetype(bold if b else regular,n)
im=Image.new('RGB',(1344,926),'#152129');d=ImageDraw.Draw(im);ink='#f1f5ed';muted='#b6c6c8';green='#d7e977'
d.text((33,19),'RUGID   /   STREET FLEET STUDY                       NATIVE HOST  •  ASSET 018',font=font(19,True),fill=green)
d.text((30,51),'Elite+ 18t  /  narrow 4×2',font=font(46,True),fill=ink)
d.text((32,112),'St Helier comparator     •     Olympus OL10N + Beta 2 lip lift',font=font(24),fill=muted)
for n,x,y,tag,t in [('1-0',32,164,'01  FRONT','Fitted running pose'),('1-1',687,164,'02  REAR','Lift, hopper and tailgate'),('1-2',32,523,'03  SIDE','3.250 m wheelbase'),('74-1',687,523,'04  MOTION TEST','Illustrative gate articulation')]:
 tile=Image.open(P/f'frame-{n}.jpg');tile.thumbnail((623,320),Image.Resampling.LANCZOS);d.rectangle((x,y,x+622,y+319),fill=tile.getpixel((0,0)));im.paste(tile,(x+(623-tile.width)//2,y))
 d.rectangle((x,y,x+622,y+26),fill='#25343e');d.text((x+10,y+5),tag,font=font(15,True),fill=green)
 d.text((x,y+324),t,font=font(17),fill=ink)
d.line((32,877,1310,877),fill='#41515a');d.text((32,892),'Dimensions and exterior study, not an exact Hackney vehicle, factory CAD or verified lifting mechanism.',font=font(18),fill=muted);im.save(P/'ElitePlus-18t-Review.jpg',quality=91,optimize=True)
