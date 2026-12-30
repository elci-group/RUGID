from PIL import Image,ImageDraw,ImageFont
from pathlib import Path
P=Path(__file__).parent
bg=Image.new('RGB',(1348,890),'#141a21');d=ImageDraw.Draw(bg)
def F(n,b=False):return ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans'+('-Bold' if b else '')+'.ttf',n)
d.text((24,15),'SOL W05.1 / H03 LEON — TAILORED KNIT NECKLINE',font=F(24,True),fill='#e6eee7')
d.text((24,50),'Actual Blender Cycles closeups | unchanged skin | narrow source-fitted seam',font=F(16),fill='#bddbc6')
for col,pose in enumerate(['front','rear','reach']):
 x=24+col*317
 for row,t in enumerate(['before','band']):
  y=93+row*342;im=Image.open(P/f'{t}-{pose}.jpg').convert('RGB');im.thumbnail((307,307));bg.paste(im,(x,y))
  d.text((x,y+310),f'{("BEFORE" if t=="before" else "W05.1") } / {pose.upper()}',font=F(14,True),fill='#eef1ed')
x=988
d.text((x,98),'INDEPENDENT QA',font=F(20,True),fill='#d2edde')
d.text((x,141),'0 / 14',font=F(47,True),fill='#d3f1da')
d.text((x,204),'band-skin overlap checks',font=F(17),fill='#d3f1da')
d.text((x,253),'48 original meshes exact',font=F(17),fill='#eef2ee')
d.text((x,287),'21 packed images exact',font=F(17),fill='#eef2ee')
d.text((x,340),'14 mm narrow seam',font=F(18,True),fill='#eef2ee')
d.text((x,377),'LOD0/1 only',font=F(17),fill='#eef2ee')
d.text((x,443),'VISUAL CHANGE',font=F(18,True),fill='#a9ddb7')
d.text((x,481),'Front zigzag eliminated',font=F(16),fill='#cde9d4')
d.text((x,512),'Rear tab concealed',font=F(16),fill='#cde9d4')
d.text((x,560),'Scoped Blender result',font=F(16),fill='#e8c58a')
d.text((x,593),'Not native title / SOTA',font=F(16),fill='#e8c58a')
d.text((24,789),'Actual scene/source screenshots. Residual inherited clothing overlaps remain; separate neck actuation and coarse LOD held.',font=F(16),fill='#bdcbbf')
d.text((24,833),'Source texture maps, skin geometry and original garment topology preserved. Root-bound band adds no new skin-overlap candidates in tested poses.',font=F(14),fill='#bdcbbf')
bg.save(P/'TEEF-H03-Collar-Band-Comparison.png')
