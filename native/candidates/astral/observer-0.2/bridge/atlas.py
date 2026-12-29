from PIL import Image,ImageDraw,ImageFont
import csv,math,sys
from pathlib import Path
base=Path(__file__).resolve().parent
rows=list(csv.DictReader(open(base/'atlas.csv')))
moon=list(map(float,(base/'atlas-moon.txt').read_text().split()[1:]))
fontdir='/usr/share/fonts/truetype/dejavu/'
def F(size,bold=False):return ImageFont.truetype(fontdir+('DejaVuSans-Bold.ttf' if bold else 'DejaVuSans.ttf'),size)
def pos(r,cx,cy):
    az=math.atan2(float(r['e']),float(r['n']))
    rg=307*(1-math.asin(float(r['u']))/(math.pi/2))
    return cx+rg*math.sin(az),cy-rg*math.cos(az)
im=Image.new('RGB',(1500,1010),(8,15,26));d=ImageDraw.Draw(im)
def text(x,y,s,size=20,col=(220,230,240),bold=False):
    d.text((x,y),s,font=F(size,bold),fill=col)
text(48,32,'ASTRAL  /  OBSERVER SKY',40,bold=True)
text(50,89,'D A L S T O N    •    28 DEC 2026    •    00:00 UTC    •    51.5476° N, 0.0754° W',20,(161,187,202))
named={11767:'Polaris',32349:'Sirius',27989:'Betelgeuse',24436:'Rigel',91262:'Vega',69673:'Arcturus',24608:'Capella',37279:'Procyon',80763:'Antares',97649:'Altair',102098:'Deneb',113368:'Fomalhaut'}
for cx,case,title,subtitle in [(380,'dark_visibility','LOW SKY GLOW','Nearby emission disabled'),(1120,'urban_visibility','URBAN SKY GLOW','Two fixture light sources active')]:
    cy=515
    text(cx-310,145,title,28,bold=True)
    text(cx-310,184,subtitle,17,(144,163,185))
    d.ellipse((cx-307,cy-307,cx+307,cy+307),fill=(9,22,40),outline=(102,128,156),width=2)
    for alt in [30,60]:
        rr=307*(1-alt/90)
        d.ellipse((cx-rr,cy-rr,cx+rr,cy+rr),outline=(37,57,77),width=1)
    for dx,dy in [(0,1),(1,0)]:
        d.line((cx-307*dx,cy-307*dy,cx+307*dx,cy+307*dy),fill=(37,57,77),width=1)
    for label,x,y in [('N',cx-8,cy-335),('S',cx-8,cy+315),('W',cx-330,cy-9),('E',cx+315,cy-9)]:
        text(x,y,label,17,(174,202,221),True)
    text(cx+110,cy-14,'60°',12,(102,128,156))
    text(cx+209,cy-14,'30°',12,(102,128,156))
    count=0
    for r in sorted(rows,key=lambda z:-float(z['mag'])):
        v=float(r[case]); m=float(r['mag'])
        if v<=0.02:continue
        count+=1
        x,y=pos(r,cx,cy)
        rad=max(.56,min(4.,2.05*10**(-.1*m)))*max(.4,math.sqrt(v))
        bv=float(r['bv']); warm=max(0.,min(1.,(bv-.35)/1.5))
        rgb=tuple(int(38+(k-38)*(.3+.7*v)) for k in (238,245-40*warm,255-85*warm))
        d.ellipse((x-rad,y-rad,x+rad,y+rad),fill=rgb)
    for r in rows:
        i=int(r['id']);v=float(r[case])
        if i not in named or v<.25:continue
        x,y=pos(r,cx,cy)
        if math.hypot(x-cx,y-cy)<278:
            text(x+7,y-10,named[i],12,(166,194,218))
    mx,my=pos({'e':moon[0],'n':moon[1],'u':moon[2]},cx,cy)
    d.ellipse((mx-7,my-7,mx+7,my+7),fill=(226,217,185),outline=(255,243,207),width=1)
    text(mx+10,my-10,f'Moon {moon[3]*100:.1f}%',13,(239,220,159))
    text(cx-308,869,f'{count:,} stars pass this test visibility threshold',19,(180,210,226),True)
text(50,927,'Same catalogue, time and star positions. Only the illustrative local sky brightness changes.',22,(215,226,235))
text(50,960,'Azimuthal chart, symbolic star sizes. Not a calibrated London light-pollution survey or an in-game screenshot.',16,(129,155,175))
im.save(base.parent/'ASTRAL-Observer-Sky-Atlas.png')
