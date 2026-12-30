from PIL import Image,ImageDraw,ImageFont,ImageOps
from pathlib import Path
r=Path(__file__).resolve().parents[1]
im=Image.open(r/'native/native-transparent.ppm');im.save(r/'proof/native-frame.jpg',quality=94)
fn='/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf';fb='/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf';font=lambda s,b=False:ImageFont.truetype(fb if b else fn,s)
canvas=Image.new('RGB',(1440,1078),(19,28,38));p=ImageDraw.Draw(canvas);p.text((34,19),'TEEF  /  VEHICLE ARCHIVE                                      C0579   •   WAVE 07',font=font(19,True),fill=(111,205,205));p.text((34,47),'Mercedes Sprinter  |  source-jointed family candidate',font=font(36,True),fill='white');p.text((34,98),'Two original front leaves and four axle joints. Source-derived studio views and the actual native host frame.',font=font(20),fill=(202,213,223))
items=[('exterior.jpg','01    CLOSED STUDIO VIEW','Original CARLA shell, silver basecoat and clearcoat.'),('doors.jpg','02    AUTHORING POSE  /  40°','Both leaves on original pivots. Collision gate fails.'),('driver.jpg','03    CABIN DETAIL','Source steering wheel, dashboard and cabin fittings.'),('native-frame.jpg','04    RUGID HOST FRAME','Actual paint, cabin glass and clear lamp-cover layers.')]
for i,(n,l,desc) in enumerate(items):
 x=34+(i%2)*696;y=149+(i//2)*433;b=Image.open(r/'proof'/n).convert('RGB');b.thumbnail((674,352));canvas.paste(b,(x+(674-b.width)//2,y+(352-b.height)//2));p.text((x,y+361),l,font=font(19,True),fill=(103,208,200));p.text((x,y+390),desc,font=font(18),fill=(228,232,240))
p.line((34,1014,1406,1014),fill=(81,101,119));p.text((34,1028),'CARLA Team / Computer Vision Center · ThreeMojo conversion · CC BY 4.0    |    No OEM, live-title or PS4 qualification',font=font(18),fill=(176,192,207))
canvas.save(r/'TEEF-C0579-Sprinter-Wave07-Review-R1.jpg',quality=91)
