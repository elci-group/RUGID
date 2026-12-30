from PIL import Image,ImageFont,ImageDraw
import pathlib,hashlib,json
D=pathlib.Path('.');W,H=1600,1370;im=Image.new('RGB',(W,H),'#141c25');d=ImageDraw.Draw(im)
font='/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf';bold='/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf'
def t(x,y,s,n=30,c='#e2ebf3',b=False):d.text((x,y),s,font=ImageFont.truetype(bold if b else font,n),fill=c)
t(35,24,'SOL WAVE 09  /  SPRINTER SOURCE TYRE TEXMAT',32,b=True);t(35,69,'Donor normal + occlusion / roughness / metallic channels • 1,061 of 1,062 tyre triangles',22,'#a8c2d5')
t(35,115,'LEGACY GENERIC TYRE SURFACE',25,b=True);t(815,115,'SOURCE-OWNED MATERIAL RESPONSE',25,b=True)
for j in (0,1,2):
 for k,n in enumerate(('off','on')):
  a=Image.open(f'{n}-{j}.ppm').convert('RGB')
  if j==2:a=a.crop((290,0,1120,720));a.thumbnail((758,568))
  else:a=a.crop((325,143,1040,580));a.thumbnail((758,280))
  y=150+j*299 if j<2 else 751
  im.paste(a,(35+k*780+(758-a.width)//2,y))
d.rectangle((30,750,1570,1322),outline='#5c98b8',width=2)
t(35,1332,'Native historical CPU Frame • intact vehicle geometry, UVs, depth, glazing, paint • donor faceting and tyre topology HOLD',18,'#a8c2d5')
im.save('SOL-Sprinter-Tyre-Review.jpg',quality=93)
files={str(p):hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(D.glob('*.ppm'))}
(D/'raw-image-hashes.json').write_text(json.dumps(files,indent=2)+'\n')
