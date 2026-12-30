import csv,subprocess,sys
from PIL import Image,ImageDraw,ImageFont
from pathlib import Path
v=int(sys.argv[1]); base=Path('final')
rows=list(csv.DictReader(open(base/f'trace-{v}-8.csv')))
frames=[i for i in range(len(rows)) if i==0 or i*24//60 !=(i-1)*24//60]
W,H=1280,720
font='/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf'; small=ImageFont.truetype(font,14); med=ImageFont.truetype(font,17)
src=base/f'course-{v}-8.mp4'; out=base/f'RUGID-Intimation-Obstacle-{"Right" if v==1 else "Left"}-Barrier.mp4'
dec=subprocess.Popen(['ffmpeg','-v','error','-i',str(src),'-f','rawvideo','-pix_fmt','rgb24','-'],stdout=subprocess.PIPE)
enc=subprocess.Popen(['ffmpeg','-v','error','-y','-f','rawvideo','-pix_fmt','rgb24','-s','1280x720','-r','24','-i','-','-an','-c:v','libx264','-crf','22','-preset','fast','-threads','2','-pix_fmt','yuv420p','-movflags','+faststart',str(out)],stdin=subprocess.PIPE)
def xy(x,z):return (1122+int(x*47),650-int(z*35.5))
def rect(d,x,z,hx,hz,col):d.rectangle([xy(x-hx,z+hz),xy(x+hx,z-hz)],fill=col)
for fi,i in enumerate(frames):
 data=dec.stdout.read(W*H*3)
 if not data:raise RuntimeError(f'early EOF {fi}')
 im=Image.frombytes('RGB',(W,H),data);d=ImageDraw.Draw(im)
 d.rectangle((990,76,1260,705),fill='#16232d')
 d.text((1003,88),'ACTUAL ROOT TRACK',font=med,fill='#d3e4e7')
 d.text((1003,681),'Goal only • 60 Hz solver',font=small,fill='#b0c5cb')
 rect(d,-.62,2.8,.47,.20,'#4b92b8');rect(d,.66,11.7,.48,.20,'#4b92b8')
 gate=int(rows[i]['gate'])
 if gate:rect(d,.65 if v==1 else -.65,7.1,.62,.20,'#e3a049')
 track=[xy(float(r['x']),float(r['z'])) for r in rows[:i+1:3]]
 if len(track)>1:d.line(track,fill='#74e4b7',width=3)
 for point,color in [(xy(float(rows[i]['x']),float(rows[i]['z'])),'white'),(xy(0,14.65),'#72e1bd')]:
  x,y=point;d.ellipse((x-5,y-5,x+5,y+5),fill=color)
 text='BARRIER INSERTED • route recalculated' if gate else 'INITIAL WORLD • goal assigned'
 d.rounded_rectangle((22,655,495,697),radius=8,fill='#17262e');d.text((36,666),text,font=med,fill='#f1e2c5' if gate else '#c9d8da')
 enc.stdin.write(im.tobytes())
assert not dec.stdout.read(1)
enc.stdin.close();assert dec.wait()==0 and enc.wait()==0
print(out,len(frames))
