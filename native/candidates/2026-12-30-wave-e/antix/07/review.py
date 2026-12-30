from PIL import Image,ImageDraw,ImageFont
from pathlib import Path
p=Path(__file__).resolve().parent
im=Image.new('RGB',(1440,1000),'#10202b');d=ImageDraw.Draw(im)
font=lambda size:ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf',size)
F=font(31);f=font(21);small=font(17)
d.text((38,24),'RUGID ANTIX 0.7  /  RETINA-GATED CONTINUATION',font=F,fill='#e7f0f0')
d.text((38,69),'Actual native 720p optical frames and source-driven physical movement',font=f,fill='#92aeb9')
for row,col,source,title,sub in [(0,0,'qualified0/agent-158.ppm','01  AGENT: CLEAR OPEN SIGN','Full 4-character evidence; right branch commits immediately.'),(0,1,'qualified3/player-158.ppm','02  PLAYER: SAME HIDDEN-SIGN SCENE','The player sees the character, screen and sign from the side.'),(1,0,'qualified3/agent-158.ppm','03  AGENT: OCCLUDED VIEW','No character regions are visible; no outcome admitted.'),(1,1,'r4/agent-188.ppm','04  AGENT: LATE REVEAL','SHUT read at tick 188; old tickets rejected, fresh forecast.')]:
 x=38+col*694;y=121+row*377
 d.text((x,y),title,font=f,fill='#67d0c1'); v=Image.open(p/source).resize((537,302));im.paste(v,(x+67,y+34));d.text((x,y+342),sub,font=small,fill='#e7f0f0')
d.text((38,904),'3,908 physical ticks  •  2,292 exact forecast states  •  222 invalid observations rejected',font=f,fill='#9ddfcf')
d.text((38,942),'Seven controlled cases. Educational fictional fixture, not full-title or PS4 qualification.',font=small,fill='#9eb1ba')
im.save(p/'Antix-Retina-0.7.jpg',quality=93)
