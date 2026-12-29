import gzip,io,hashlib
from PIL import Image,ImageDraw,ImageFont
from pathlib import Path
P=Path('.')
img=Image.new('RGB',(1500,1040),'#101a24');d=ImageDraw.Draw(img)
f=lambda n:ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf',n)
def tx(x,y,t,n=22,c='#e9f2f8'):d.text((x,y),t,font=f(n),fill=c)
tx(30,16,'RUGID / LUMINAR DLT 0.8',32);tx(30,61,'Exact sparse incident light · identical native pixels · no lower precision',22,'#9ec3d9')
for i,v in enumerate(['A','B']):
 a=gzip.decompress((P/f'dense-{v}.ppm.gz').read_bytes());b=gzip.decompress((P/f'packed-{v}.ppm.gz').read_bytes());assert a==b
 im=Image.open(io.BytesIO(b)).convert('RGB');im.thumbnail((720,405));x=25+i*745
 img.paste(im,(x,120));tx(x,98,f'Native view {v} — dense = sparse (raw pixels exact)',19)
 tx(x,532,hashlib.sha256(b).hexdigest()[:28]+'…',15,'#a6c3d2')
tx(35,589,'Measured resident light-data allocations (MiB)',25)
dense=[4248208,9442560,1809408];packed=[4248208,3036544,752684];colors=['#4a9dc5','#50c3ae','#e4ac62'];names=['Source coefficients (unchanged)','Incident aggregate (−67.8%)','Camera snapshot (−58.4%)']
for i,n in enumerate(names):
 x=38+490*i;d.rounded_rectangle((x,637,x+18,655),radius=3,fill=colors[i]);tx(x+28,633,n,19)
for i,(vals,label) in enumerate([(dense,'DLT 0.7 dense'),(packed,'DLT 0.8 sparse')]):
 y=704+i*115;tx(36,y-30,label,20);x=36
 for k,v in enumerate(vals):
  w=1300*v/sum(dense);d.rounded_rectangle((x,y,x+w,y+60),radius=4,fill=colors[k]);tx(x+9,y+15,f'{v/1048576:.2f}',23,'#101820');x+=w
 tx(x+14,y+15,f'{sum(vals)/1048576:.2f} MiB',22)
tx(35,931,'48.1% less resident light data · 1,664,407 identical source ray segments',26,'#88e5c7')
tx(35,976,'Controlled 14-panel/75-TexMat native fixture; not whole-game memory or PS4 performance.',18,'#a0b9c9')
img.save('DLT08-native-memory-review.jpg',quality=92)
