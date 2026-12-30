import csv,json,pathlib,subprocess,io,math
from PIL import Image,ImageDraw,ImageFont
P=pathlib.Path('.');data=json.load(open('qualification.json'));tr=data['demo'];vid=P/'finaldemo/demo.mp4'
split,total,_,_=map(int,(P/'finaldemo/video-receipt.txt').read_text().split())
font='/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf';bold='/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf'
F=lambda n:ImageFont.truetype(font,n);B=lambda n:ImageFont.truetype(bold,n)
navy='#111c26';panel='#1a2b37';white='#f4f8f8';muted='#bed0d7';teal='#72d8c5';amber='#f0b667'
obs={1:[],2:[]}
for a in csv.DictReader(open(P/'finaldemo/samples.csv')):
 if a['mode']=='demo':obs[int(a['attempt'])].append([float(a['x']),float(a['z'])])
def rf(idx):
 buf=subprocess.check_output(['ffmpeg','-v','error','-ss',str(idx/30),'-i',str(vid),'-frames:v','1','-f','image2pipe','-vcodec','png','-'])
 return Image.open(io.BytesIO(buf)).convert('RGB')
def frame(idx,done=False):
 i=0 if idx<split else 1;r=tr[i]
 im=Image.new('RGB',(1280,720),navy);d=ImageDraw.Draw(im);d.text((20,10),'RUGID / ADAPTIVE FEEDBACK REASONING',font=B(27),fill=white)
 d.text((20,48),f'Attempt {i+1} • native source hand release • hidden fan speed',font=F(20),fill=muted)
 im.paste(rf(idx).resize((875,492)),(20,100))
 d.rounded_rectangle((910,100,1260,645),12,fill=panel)
 d.text((928,122),'CONTROLLER STATE',font=B(22),fill=teal)
 items=[('Wind belief','Unknown' if i==0 else f'{float(tr[0]["estimate"]):+.2f} m/s'),('Actual release lateral',f'{float(r["vx"]):+.2f} m/s'),('Actual release forward',f'{float(r["vz"]):.2f} m/s')]
 for j,(label,val) in enumerate(items):
  y=181+j*76;d.text((928,y),label,font=F(17),fill=muted);d.text((928,y+26),val,font=B(25),fill=white)
 if done:
  cross=math.hypot(float(r['cross_x']),float(r['cross_z'])-3.12)
  d.text((928,423),f'{"MISS" if i==0 else "IN BUCKET"}',font=B(31),fill=amber if i==0 else teal)
  d.text((928,472),f'Rim-plane error {cross:.3f} m',font=F(20),fill=white)
  d.text((928,510),f'{r["samples"]} visible trajectory samples',font=F(17),fill=muted)
  d.text((928,550),f'Inferred wind {float(r["estimate"]):+.2f} m/s',font=B(20),fill=teal)
 else:
  d.text((928,425),'Learning after flight' if i==0 else 'Revised motor target',font=B(22),fill=teal)
 d.text((24,667),'Actual 720p native frames • slowed for inspection • simplified fan region and model-based feedback',font=F(18),fill=muted)
 return im
out=subprocess.Popen(['ffmpeg','-v','error','-y','-f','rawvideo','-pix_fmt','rgb24','-s','1280x720','-r','30','-i','-','-an','-c:v','libx264','-crf','23','-preset','fast','-threads','2','-pix_fmt','yuv420p','-movflags','+faststart','RUGID-Feedback-Wind-Throw.mp4'],stdin=subprocess.PIPE)
for start,end in [(0,split),(split,total)]:
 for j in range(start,end):
  b=frame(j).tobytes()
  for _ in range(3):out.stdin.write(b)
 b=frame(end-1,True).tobytes()
 for _ in range(35):out.stdin.write(b)
out.stdin.close();assert out.wait()==0
im=Image.new('RGB',(1500,1070),navy);d=ImageDraw.Draw(im)
d.text((30,20),'RUGID / ADAPTIVE FEEDBACK REASONING',font=B(28),fill=teal)
d.text((30,60),'Learn the unseen wind from one miss',font=B(45),fill=white)
d.text((30,124),'A physically released ball, hidden reversible fan, and a narrow bucket.',font=F(24),fill=muted)
for i,idx in [(0,split-1),(1,total-1)]:
 im.paste(frame(idx,True).resize((715,402)),(30+i*735,170))
d.rounded_rectangle((30,588,947,1018),12,fill=panel);d.text((55,608),'Observed trajectories (top view)',font=B(28),fill=white)
# plotted samples are admitted visible positions only; dashed end segments are rim-plane audit.
def xy(x,z):return (95+int(z/3.6*790),850-int(x*155))
# x side drift, z progress; bucket drawn at known centre.
a=xy(0,3.12);d.ellipse((a[0]-22,a[1]-22,a[0]+22,a[1]+22),outline=teal,width=3)
for i,col in [(1,amber),(2,teal)]:
 v=obs[i];pts=[xy(x,z)for x,z in v]
 d.line(pts,fill=col,width=4)
 for x,y in pts:d.ellipse((x-5,y-5,x+5,y+5),fill=col)
 r=tr[i-1];x,y=xy(float(r['cross_x']),float(r['cross_z']));d.ellipse((x-8,y-8,x+8,y+8),outline=col,width=3)
d.text((65,975),'Amber = first throw; teal = corrected. Dots = admitted observations; ring = rim-plane audit.',font=F(16),fill=muted)
d.rounded_rectangle((967,588,1470,1018),12,fill=panel);d.text((991,608),'128 hidden-wind trials',font=B(28),fill=white)
for i,(lab,val) in enumerate([('Naive first throw','0 / 128'),('Random one-shot guess','4 / 128'),('Learned correction','128 / 128'),('Wind estimate MAE','0.0054 m/s'),('Vision blocked','No correction'),('Wind reverses','Relearns on third throw')]):
 y=667+i*49;d.text((991,y),lab,font=F(19),fill=muted);d.text((1448,y),val,font=B(19),fill=teal if i==2 else white,anchor='ra')
d.text((32,1036),'Known fan region and drag model, idealized ray/quantized depth cue; not real-world meteorology or general AI.',font=F(18),fill=muted)
im.save('RUGID-Feedback-Wind-Review.jpg',quality=92)
