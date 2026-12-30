from PIL import Image,ImageDraw,ImageFont
from pathlib import Path
import csv,math
P=Path(__file__).parent
a=list(csv.DictReader((P/'r0/live.csv').open()))
im=Image.new('RGB',(1200,790),'#14232c');d=ImageDraw.Draw(im)
font='/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf';bold='/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf'
def t(x,y,s,sz=19,fill='#e5f0f4',b=False):d.text((x,y),s,font=ImageFont.truetype(bold if b else font,sz),fill=fill)
t(24,16,'RUGID ANTIX 0.4  |  CONCURRENT MOTOR CHANNELS',29,b=True)
t(24,55,'Actual native source-rig frames • Luminar / TexMat on • no pose playback',18,'#a8c0cc')
for j,(ep,tick,lab) in enumerate([(1,100,'Episode 1 • left wrist / right gesture'),(2,294,'Episode 2 • roles reversed')]):
 src=Image.open(P/f'r0/epoch{ep}.jpg').crop((450,28,980,545)).resize((535,462));x=24+j*580
 im.paste(src,(x,98));t(x,568,lab,19,b=True);t(x,594,f'Tick {tick}  |  walking {float(a[tick]["speed"]):.2f} m/s',16,'#adc5ce')
# measured concurrent channels across first ~6 seconds; actual task request amplitudes and head/eye angles
x0,y0,w,h=48,646,1100,104;d.rectangle((x0,y0,x0+w,y0+h),fill='#10202a',outline='#42616d')
cols=[('arm0','#61d6ab'),('arm1','#f8b875'),('head_yaw','#c4a1e3'),('eye_yaw','#83b9e5')]
for key,col in cols:
 pts=[(x0+i/360*w,y0+h-min(1,abs(float(a[i][key])))*h) for i in range(361)];d.line(pts,fill=col,width=3)
for tick in [0,60,120,180,240,300,360]:
 x=x0+tick/360*w;d.line((x,y0+h,x,y0+h+5),fill='#92a9b3');t(x-5,y0+h+7,str(tick//60),14,'#a8c0cc')
for i,(key,c) in enumerate(cols):
 label=['Left arm','Right arm','Head yaw','Eye yaw'][i];x=50+i*265;d.line((x,635,x+24,635),fill=c,width=4);t(x+32,623,label,16,'#e5f0f4')
t(1030,768,'seconds',13,'#a8c0cc')
im.save(P/'Antix-Multitasking.jpg',quality=83,optimize=True)
