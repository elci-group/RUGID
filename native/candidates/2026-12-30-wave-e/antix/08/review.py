#!/usr/bin/env python3
from PIL import Image,ImageDraw,ImageFont
import csv,pathlib
P=pathlib.Path(__file__).resolve().parent
I=Image.new('RGB',(1600,1180),'#101a24');D=ImageDraw.Draw(I)
def font(s,b=False):return ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans'+('-Bold' if b else '')+'.ttf',s)
def text(x,y,s,size=22,col='#e9f2fa',bold=False):D.text((x,y),s,font=font(size,bold),fill=col)
text(30,22,'RUGID  /  ANTIX 0.8',40,bold=True)
text(34,77,'Retina evidence • cooperative incremental recovery • native body re-admission',23,'#a4bbcb')
cols=[('158 | sign hidden','No plan admitted','a1-t158'),('188 | OPEN observed','Scoped recovery begins','a1-t188'),('203 | SHUT observed','540 old slots cancelled','a1-t203')]
for k,(s,sub,stem) in enumerate(cols):
    x=30+k*520
    text(x,120,s,25,'#d8f2f1',True);text(x,154,sub,18,'#a4bbcb')
    for j,cam in enumerate(('agent','player')):
        yp=188+j*294
        v=Image.open(P/'r3'/f'{stem}-{cam}.jpg').convert('RGB').resize((500,281),Image.Resampling.LANCZOS)
        I.paste(v,(x,yp))
        D.rectangle((x+4,yp+4,x+248,yp+32),fill='#15242d')
        text(x+11,yp+9,('AGENT VIEW' if cam=='agent' else 'INDEPENDENT PLAYER VIEW'),15,'#f0f6fa',True)
# Actual cumulative grant timelines over the bounded late recovery region.
text(35,791,'Measured native broker grants and admission events',26,'#e9f2fa',True)
text(37,824,'Bar height = actual charged slots (max 36 per agent per tick). Times are 60 Hz simulation ticks.',18,'#a4bbcb')
x0,x1=434,1555
def sx(t):return round(x0+(t-158)/(278-158)*(x1-x0))
for t in [158,188,203,248,263,278]:
    x=sx(t);D.line((x,858,x,1125),fill='#354756',width=1);text(x-15,849,str(t),15,'#9db0c0')
rows=[(1,1,'Late / bay A1','OPEN, commit 248',248,'#6be4be'),
      (3,1,'Revision / bay A1','SHUT, commit 263',263,'#f2b369'),
      (3,2,'Parallel / bay A2','SHUT, commit 248',248,'#6be4be'),
      (2,1,'Insufficient budget','no commit',248,'#f06e73'),
      (4,1,'State mismatch','ready ticket rejected',248,'#f06e73')]
for k,(mode,agent,label,sub,due,col) in enumerate(rows):
    y=889+k*46
    text(35,y-7,label,19,bold=True);text(267,y-7,sub,15,col)
    D.line((x0,y+28,x1,y+28),fill='#526674')
    data=list(csv.DictReader(open(P/f'r{mode}/budget.csv')))
    for r in data:
        t=int(r['tick']);n=int(r[f'a{agent}'])
        if 158<=t<278 and n:
            h=max(2,round(n/36*27));x=sx(t)
            c='#f2b369' if mode==3 and agent==1 and t<203 else '#5ba2b8'
            D.rectangle((x,y+28-h,x+max(1,sx(t+1)-x-1),y+28),fill=c)
    xx=sx(due);D.line((xx,y-4,xx,y+30),fill=col,width=3)
    D.ellipse((xx-4,y-7,xx+4,y+1),fill=col)
text(35,1146,'Primary tests: 11,901 live ticks • 8,176 late broker slots • 6,956 exact selected native states',19,'#c6e9e3',True)
I.save(P/'Antix-0.8-Review.jpg',quality=93,subsampling=0,optimize=True)
