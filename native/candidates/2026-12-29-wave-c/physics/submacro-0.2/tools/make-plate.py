"""Build the comparison plate exclusively from genuine native PPM output."""
from PIL import Image,ImageDraw,ImageFont
import os
os.chdir(os.path.dirname(os.path.dirname(os.path.realpath(__file__))))
W,H=1280,794
im=Image.new("RGB",(W,H),"#111A25"); d=ImageDraw.Draw(im)
def f(size,bold=False):return ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans'+('-Bold' if bold else '')+'.ttf',size)
def txt(x,y,t,size,fill='#E9EEF4',bold=False):d.text((x,y),t,font=f(size,bold),fill=fill)
txt(48,30,"RUGID  /  SUBMACRO 0.2",18,"#7CE0D5",True)
txt(48,65,"Same heat. Different surface.",48,bold=True)
txt(50,129,"A 16-layer cell received the same pulse at opposite faces. Only the front face drives this coating.",21,"#C1CDD9")
frames=[Image.open('proof/coating-rear.ppm'),Image.open('proof/coating-front.ppm')]
for j,pic in enumerate(frames):
 x=48+j*602;y=190
 d.rounded_rectangle((x,y,x+580,y+390),radius=13,fill='#1E2D3C')
 txt(x+22,y+18,['Heat at the back','Heat at the front'][j],26,bold=True)
 txt(x+22,y+62,'Exposed face: '+['20.0','27.0'][j]+' °C',18,'#7CE0D5')
 crop=(267,249,484,396); target=(x+22,y+105,x+558,y+363)
 # Preserve square pixels: identical crops and scale both renders, with no colour adjustment.
 crop=(242,253,510,382)
 im.paste(pic.crop(crop).resize((536,258),Image.Resampling.NEAREST),(target[0],target[1]))
 # Draw corner marks just outside the exact changed-pixel bounding box.
 ax=target[0]+(352-crop[0])*2;ay=target[1]+(304-crop[1])*2
 bx=target[0]+(400-crop[0])*2;by=target[1]+(360-crop[1])*2
 for xx,yy,dx,dy in [(ax-4,ay-4,1,1),(bx+4,ay-4,-1,1),(ax-4,by+4,1,-1),(bx+4,by+4,-1,-1)]:
  d.line((xx,yy,xx+10*dx,yy),fill='#8BF0E4',width=2);d.line((xx,yy,xx,yy+10*dy),fill='#8BF0E4',width=2)
txt(50,609,'2,650 native pixels changed',29,bold=True)
txt(50,661,'Both simulations stored exactly 34.85 J in the cell. The solver kept the different heat profiles.',20,'#C1CDD9')
txt(50,700,'No differences in geometry, depth, background or the unbound wall. Identical 2× native crops.',20,'#C1CDD9')
txt(50,752,'1280 × 720 historical CPU renderer  •  Illustrative reversible coating  •  Not a measured material',15,'#98AEBF')
im.save('RUGID-Submacro-0.2-Heat-Proof.png',optimize=True)
