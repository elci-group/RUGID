from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
import gzip,numpy as np
D=Path(__file__).parent
canvas=Image.new('RGB',(1440,1030),'#161d29');d=ImageDraw.Draw(canvas)
FONT='/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf'
FP='/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf'
def font(n,b=False):return ImageFont.truetype(FP if b else FONT,n)
def words(x,y,s,n=20,c='#f6f3ed',b=False):d.text((x,y),s,font=font(n,b),fill=c)
words(32,26,'H09 / Source-authored TexMat UVs',37,b=True)
words(34,75,'Native RUGID renderer, 1280 × 720 per view  •  Luminar and layered human TexMat enabled',19,c='#aebed0')
views=(('face','Head / front',16),('ear','Head / left profile',77),('right','Hand / camera A',76),('left','Hand / camera B',59))
for n,(slug,name,delta) in enumerate(views):
 x=34+(n%2)*705;y=133+(n//2)*398
 words(x,y,name,24,b=True);words(x+338,y+4,f'{delta} changed native pixels',16,c='#f5b531')
 pics=[]
 for kind in ('authored','delta'):
  with gzip.open(D/f'native-{slug}-{kind}.ppm.gz','rb') as f:pics.append(Image.open(f).convert('RGB'))
 a=np.asarray(pics[1]); py,px=np.where((a[:,:,0]==245)&(a[:,:,1]==181)&(a[:,:,2]==49));assert len(px)==delta
 cx=int((px.min()+px.max())*.5);cy=int((py.min()+py.max())*.5); w=max(180,px.max()-px.min()+45,py.max()-py.min()+45)
 lx=min(max(0,cx-w//2),1280-w);ly=min(max(0,cy-w//2),720-w)
 for j,img in enumerate(pics):
  pp=x+j*333;canvas.paste(img.crop((lx,ly,lx+w,ly+w)).resize((316,316),Image.Resampling.NEAREST),(pp,y+39))
  words(pp,y+364,'Actual rendered crop' if j==0 else 'Yellow marks RGB differences',15,c='#aebed0')
words(34,955,'59 source-admitted faces  •  228 pixel changes combined  •  maximum 4 of 255 per colour channel',20,b=True)
words(34,989,'Darkened panels show the difference mask. Mesh, base-colour atlas and non-target output stayed unchanged.',17,c='#aebed0')
canvas.save(D/'RUGID-H09-Native-UV-Review.png',optimize=True)
