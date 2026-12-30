from PIL import Image,ImageDraw,ImageFont
from pathlib import Path
P=Path(__file__).parent
W,H=1308,906;bg=Image.new('RGB',(W,H),'#141a21');d=ImageDraw.Draw(bg)
def F(n,b=False):return ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans'+('-Bold' if b else '')+'.ttf',n)
d.text((24,14),'SOL W05 / H03 LEON — COLLAR CLEARANCE',font=F(26,True),fill='#e3ece7')
d.text((24,55),'Blender-only candidate • visual seam still HOLD • source skin/materials preserved',font=F(17),fill='#d9c2a0')
for col,pose in enumerate(['front','rear','reach']):
 x=24+col*322
 for row,t in enumerate(['before','after']):
  y=94+row*339;im=Image.open(P/f'{t}-{pose}.jpg').convert('RGB');im.thumbnail((314,300));bg.paste(im,(x,y))
  d.text((x,y+303),f'{t.upper()} / {pose.upper()}',font=F(14,True),fill='#f0f2ee')
x=1000
d.text((x,98),'FIXED ROI',font=F(21,True),fill='#b7d9c1')
for y,a,b in [(147,'LOD0','2021 → 1647'),(229,'LOD1','1475 → 945'),(311,'LOD2','760 → 760')]:
 d.text((x,y),a,font=F(16),fill='#baccc0');d.text((x,y+25),b,font=F(24,True),fill='#eef4ed')
d.text((x,415),'7 poses × 3 LODs',font=F(16,True),fill='#eef4ed')
d.text((x,455),'710 garment vertices',font=F(16),fill='#eef4ed')
d.text((x,486),'17.1 mm max move',font=F(16),fill='#eef4ed')
d.text((x,535),'Source skin, UVs, weights',font=F(14),fill='#bdcec3');d.text((x,556),'and image bytes exact.',font=F(14),fill='#bdcec3')
d.text((x,618),'NOT SOTA',font=F(18,True),fill='#e2bf88');d.text((x,651),'No independent neck rig.',font=F(14),fill='#e2bf88')
d.text((24,790),'Mechanical improvement: fewer broad BVH overlap candidates, not resolved contact or signed penetration depth.',font=F(16),fill='#cbd8d1')
d.text((24,827),'Visible front jagged seam and rear centre tab remain. Coarse LOD retained exactly; only localized garment fit admitted.',font=F(16),fill='#d9c2a0')
bg.save(P/'TEEF-H03-Collar-Comparison.png')
