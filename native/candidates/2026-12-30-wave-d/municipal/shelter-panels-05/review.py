"""Review sheet using actual renderer pixels and labeled source panel raster."""
from PIL import Image,ImageDraw,ImageFont,ImageOps
W,H=1660,1220;im=Image.new('RGB',(W,H),'#132731');d=ImageDraw.Draw(im)
base='/usr/share/fonts/truetype/dejavu/'
f=lambda sz,b=False:ImageFont.truetype(base+('DejaVuSans-Bold.ttf' if b else 'DejaVuSans.ttf'),sz)
white='#eff7f9';muted='#a9c0c9';accent='#7ae0cc'
def t(x,y,s,sz=19,color=white,b=False):d.text((x,y),s,font=f(sz,b),fill=color)
def thumb(path,x,y,w,h,label,sub):
 a=Image.open(path).convert('RGB');a=ImageOps.contain(a,(w,h))
 d.rectangle((x,y,x+w-1,y+h-1),fill='#314956');im.paste(a,(x+(w-a.width)//2,y+(h-a.height)//2))
 t(x+1,y+h+10,label,19,white,True);t(x+1,y+h+38,sub,15,muted)
t(38,30,'TEEF MUNICIPAL  /  WAVE 05',18,accent,True)
t(38,60,'Timetables from the published calendar',44,white,True)
t(38,121,'Pinned TfL iBus base 20261223 · service-day aware · not live',22,muted)
thumb('proof/A-native-closeup.ppm',38,174,942,525,'Actual native close-up • Mare Street / Victoria Park Road, Stop R','01:37 and 02:07 on Wednesday belong to Tuesday’s service day. Native Luminar + TexMat.')
thumb('proof/variant-0-dated.ppm',1004,174,618,350,'Actual native shelter • dated display','Exact existing shelter geometry. Test stage, not physical placement.')
thumb('proof/A-off.ppm',1004,593,618,255,'Matched opt-out • display unbound','Same geometry, depth, and lights; only the bound text/map changes.')
thumb('generated/490003314R-wide-04b.png',38,786,463,306,'New Year window • generated panel art','01:54 Woodford Wells / 02:07 Wanstead.')
thumb('generated/490014373LC-wide-04a.png',523,786,455,306,'Well Street • exact stop LC','Different iBus call and times, shared service pattern.')
t(1006,923,'5 source shelter layouts',26,accent,True)
t(1006,969,'18 departures independently checked against XML',18,white)
t(1006,1004,'Expired and unserved windows never invent times',18,white)
t(1006,1040,'No live ETA, lane permission or placement claim',18,white)
d.line((38,1163,1622,1163),fill='#58737d',width=1)
t(38,1177,'Data provided by Transport for London · DfT NaPTAN (OGL v3.0) · source-bound visual candidate / HOLD',15,muted)
im.save('TEEF-Municipal-Wave05-Dated-Panel-Review.jpg',quality=91,subsampling=0,optimize=True)
