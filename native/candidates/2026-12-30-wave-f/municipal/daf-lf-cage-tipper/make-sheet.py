from PIL import Image,ImageOps,ImageDraw,ImageFont
from pathlib import Path
D=Path(__file__).resolve().parent
p='/usr/share/fonts/truetype/dejavu/';F=lambda a,b=False:ImageFont.truetype(p+('DejaVuSans-Bold.ttf'if b else'DejaVuSans.ttf'),a)
im=Image.new('RGB',(1440,1032),'#131b23');d=ImageDraw.Draw(im);d.rectangle((0,0,1440,10),fill='#dfc874')
d.text((29,32),'FLEET STUDY  /  07.5 T',font=F(18,1),fill='#f1d57c');d.text((25,61),'DAF LF  /  municipal cage tipper',font=F(40,1),fill='#f4f6f3')
d.text((29,119),'Tipmaster reference configuration. The Hackney award confirms the vehicle class and supplier, not this build.',font=F(19),fill='#bfccd0')
for (X,Y,file,h,sub) in [(25,175,'final-views/front.jpg','01  |  Stowed body','Original Blender geometry • 3.15 m wheelbase'),(735,175,'final-views/tipping.jpg','02  |  Raised body','29° test pose • telescoping illustrative hoist'),(25,590,'native-stowed-1.jpg','03  |  Rear closure','Actual RUGID raster • isolated TexMat pages'),(735,590,'native-open-1.jpg','04  |  Unloaded platform','Two gate hinges • floor 127 mm above ground')]:
 pic=Image.open(D/file);pic=ImageOps.contain(pic,(678,325),method=Image.Resampling.LANCZOS);x=X+(678-pic.width)//2;y=Y+(325-pic.height)//2;d.rectangle((X,Y,X+678,Y+325),fill='#28323c');im.paste(pic,(x,y))
 d.text((X,Y+335),h,font=F(22,1),fill='#f1f3f4');d.text((X,Y+363),sub,font=F(17),fill='#b9c4c9')
d.text((25,1003),'TEEF  /  Engineering candidate     •     Illustrative optics and actuation     •     Not surveyed fleet CAD or live-title qualification',font=F(15),fill='#9da9b0')
im.save(D/'TEEF-LF-7p5-Cage-Review.jpg',quality=89)
