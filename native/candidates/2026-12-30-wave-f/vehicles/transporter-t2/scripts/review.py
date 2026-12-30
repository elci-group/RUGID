from PIL import Image,ImageDraw,ImageFont,ImageOps
from pathlib import Path
r=Path(__file__).resolve().parents[1];F='/usr/share/fonts/truetype/dejavu/DejaVuSans';base=Image.new('RGB',(1380,1020),'#151f24');d=ImageDraw.Draw(base)
def font(n,b=False):return ImageFont.truetype(F+('-Bold' if b else '')+'.ttf',n)
def txt(x,y,t,n=19,c='#e7f0ed',b=False):d.text((x,y),t,font=font(n,b),fill=c)
txt(40,24,'TEEF    /    MATERIAL LAB',16,'#7bb6a8',True);txt(40,51,'Volkswagen Transporter T2',43,'#f4f5ef',True);txt(40,112,'C0271    •    Historic CARLA donor    •    Wave 08, staged for review',20,'#aebeb8')
txt(1053,38,'VEHICLE CATALOGUE',16,'#d0ded8',True);txt(1053,69,'01  /  SOURCE STUDY',16,'#7bb6a8')
def card(x,y,w,h,src,title,note):
 im=Image.open(src).convert('RGB');im.thumbnail((w,h));pane=Image.new('RGB',(w,h),'#263239');pane.paste(im,((w-im.width)//2,(h-im.height)//2));base.paste(pane,(x,y));txt(x,y+h+11,title,20,'#ebf2ef',True);txt(x,y+h+39,note,15,'#a8bbb4')
card(40,160,644,300,r/'proof/exterior.jpg','01   Editable master','Cycles studio • original shapes and source UVs')
card(700,160,640,300,r/'native/native-transparent.ppm','02   Actual Teef frame','1280 × 720 CPU • TexMat bank + Luminar on')
card(40,533,644,287,r/'proof/rear.jpg','03   Rear and passenger glazing','Real source lenses and rear backing geometry')
card(700,533,640,287,r/'proof/cabin.jpg','04   Original cabin','LHD steering and seats • dashboard detail remains sparse')
d.line((40,912,1340,912),fill='#536b62',width=2)
txt(40,932,'18,940 SOURCE TRIANGLES',17,'#e4f0eb',True);txt(444,932,'121 EDITABLE SOURCE COMPONENTS',17,'#e4f0eb',True);txt(950,932,'4 VERIFIED WHEEL PIVOTS',17,'#e4f0eb',True)
txt(40,972,'No verified door axle or factory specification. Native figure is a host renderer test, not live console footage.',17,'#a8bbb4')
base.save(r/'TEEF-C0271-Transporter-T2-Review.jpg',quality=91,optimize=True)
Image.open(r/'native/native-transparent.ppm').save(r/'proof/native-1280.png',optimize=True)
