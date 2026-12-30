from pathlib import Path
import json
from PIL import Image,ImageDraw,ImageFont
P=Path(__file__).parent
a=json.load(open(P/'qualification.json'))
im=Image.new('RGB',(1280,730),'#13212b');d=ImageDraw.Draw(im)
f=lambda n,b=False:ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans'+('-Bold' if b else '')+'.ttf',n)
def text(x,y,s,n=21,b=False,c='#e0e8ef'):d.text((x,y),s,font=f(n,b),fill=c)
text(30,24,'ANTIX | TIMED ARCADE CIRCUIT',31,True)
text(30,68,'Four virtual timing controls • native traversal • same corridor and character',20)
text(30,105,'42.1% less completion time than sequential Antix',24,True,'#75e1a3')
names=['Concurrent Antix','Sequential Antix','Reactive (timeout)','First control denied']
cols=['#68d8a3','#8eabc5','#e5a86c','#83bddf']
start=405;scale=19.6
for i,x in enumerate(a['cases']):
 y=175+i*112;text(30,y,names[i],22,True);text(30,y+31,f"{x['cleared']}/4 cleared | {x['attempts']} attempts",18)
 d.rounded_rectangle((start,y,start+40*scale,y+24),5,fill='#283845')
 d.rounded_rectangle((start,y,start+x['seconds']*scale,y+24),5,fill=cols[i])
 for e in x['events']:
  if e['outcome']==1:
   z=start+e['tick']/60*scale;d.line((z,y-5,z,y+32),fill='white',width=2)
  elif e['outcome']==3:
   z=start+e['tick']/60*scale;d.ellipse((z-4,y+29,z+4,y+37),fill='#f3ad7a')
 text(start,y+38,f"{x['seconds']:.2f}s {'DONE' if x['complete'] else 'DNF'}",19,True,cols[i])
 if i==0:text(800,y+38,'307 / 307 active ticks moving',17,c='#96d8b7')
for t in range(0,41,5):
 x=start+t*scale;text(int(x)-10,637,str(t),15)
text(30,673,'Markers = completed controls. Isolated native CPU fixture, not running gait, weapon use, or PS4.',17,c='#b3c2ce')
im.save(P/'Antix-Timed-Course-Results.jpg',quality=93)
