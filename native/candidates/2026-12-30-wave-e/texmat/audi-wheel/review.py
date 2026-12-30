from PIL import Image,ImageFont,ImageDraw
import pathlib,hashlib,json
D=pathlib.Path('.');W,H=1600,1260;im=Image.new('RGB',(W,H),'#141c25');d=ImageDraw.Draw(im)
font='/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf';bold='/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf'
def t(x,y,s,n=30,c='#e2ebf3',b=False):d.text((x,y),s,font=ImageFont.truetype(bold if b else font,n),fill=c)
t(35,24,'SOL WAVE 08  /  AUDI A2 WHEEL-COVER TEXMAT',32,b=True);t(35,69,'Exact source normals restored to scoped native wheel-cover faces • 1,440 of 1,680 admitted',22,'#a8c2d5')
t(35,115,'LEGACY GENERIC ROLE 81',25,b=True);t(815,115,'SOURCE-OWNED NORMAL RESPONSE',25,b=True)
for j in (0,1,2):
 for k,n in enumerate(('off','on')):
  a=Image.open(f'{n}-{j}.ppm').convert('RGB')
  if j==2:a=a.crop((65,0,1105,720));a.thumbnail((758,525))
  else:a.thumbnail((758,360))
  y=150+j*264 if j<2 else 700
  if j<2:a.thumbnail((758,260))
  im.paste(a,(35+k*780+(758-a.width)//2,y))
d.rectangle((30,699,1570,1238),outline='#5c98b8',width=2)
t(35,1238,'Native historical CPU Frame • unchanged geometry, UV, depth, albedo and other materials • optical candidate only',17,'#a8c2d5')
im.save('SOL-A2-Wheel-Cover-Review.jpg',quality=93)
files={str(p):hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(D.glob('*.ppm'))}
(D/'raw-image-hashes.json').write_text(json.dumps(files,indent=2))
