import csv,json,pathlib,subprocess,io
from PIL import Image,ImageDraw,ImageFont
P=pathlib.Path('.');q=json.load(open('qualification.json'))
font='/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf';bold='/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf'
F=lambda n:ImageFont.truetype(font,n);B=lambda n:ImageFont.truetype(bold,n)
rows={i:list(csv.DictReader(open(P/f'q{i}/trace.csv'))) for i in range(5)}
navy='#101b25';panel='#1a2b38';white='#edf5f7';muted='#b2c5ce';teal='#64d8cb';amber='#efb96b';orange='#d77c5a'
def value(r,k):return float(r[k])
def getframe(vid,idx):
 b=subprocess.check_output(['ffmpeg','-v','error','-ss',str(idx/20),'-i',str(vid),'-frames:v','1','-f','image2pipe','-vcodec','png','-'])
 return Image.open(io.BytesIO(b)).convert('RGB')
def meter(d,x,y,w,label,val,col,fscale=240):
 d.text((x,y),label,font=F(19),fill=muted);d.text((x+w,y),f'{val:.1f} N',font=B(21),fill=col,anchor='ra')
 d.rounded_rectangle((x,y+29,x+w,y+42),6,fill='#344553')
 if val>0:d.rounded_rectangle((x,y+29,x+max(2,int(w*val/fscale)),y+42),6,fill=col)
def panel_draw(im,r,i,t,done=False):
 d=ImageDraw.Draw(im);major='STRONGER MAIN PROFILE' if i==0 else 'LOWER MAIN STRENGTH'
 d.text((20,8),'RUGID   /   TWO AGAINST ONE',font=B(27),fill=white)
 d.text((20,46),major+' • native planted-body strength contest',font=F(19),fill=muted)
 d.rounded_rectangle((895,87,1260,640),14,fill=panel)
 d.text((915,105),f'Simulation  {t/60:.2f}s',font=B(22),fill=white)
 meter(d,915,153,322,'Main agent',-value(r,'FA'),teal)
 meter(d,915,218,322,'Opponent A',value(r,'FB'),amber)
 meter(d,915,283,322,'Opponent B',value(r,'FC'),orange)
 total=value(r,'FB')+value(r,'FC')
 d.text((915,350),'Combined opposition',font=F(19),fill=muted);d.text((1237,350),f'{total:.1f} N',anchor='ra',font=B(20),fill=amber)
 d.text((915,391),'Carriage position',font=F(19),fill=muted)
 pos=value(r,'q') if not done else q[str(i)]['final_position_m']
 x0=915;x1=1237;pixel=(pos+.12)/.24*(x1-x0)+x0
 d.line((x0,432,x1,432),fill='#667987',width=3);d.line(((x0+x1)/2,420,(x0+x1)/2,445),fill='#8a9aa3',width=2)
 d.ellipse((pixel-7,425,pixel+7,439),fill=teal if pos<0 else orange)
 d.text((915,451),f'{abs(pos)*100:.1f} cm toward '+ ('main' if pos<0 else 'opponents'),font=F(19),fill=white)
 d.text((915,497),'Main sole loads',font=F(19),fill=muted)
 d.text((1237,527),f'{value(r,"loadA0"):.0f} / {value(r,"loadA1"):.0f} N',font=B(21),fill=white,anchor='ra')
 if done:d.text((915,582),'MAIN WINS' if i==0 else 'OPPONENTS WIN',font=B(23),fill=teal if i==0 else orange)
 else:d.text((915,582),'Measured three-way resistance',font=F(17),fill=white)
 d.text((20,670),'Fixed planted feet • shared one-axis load • 4× slow replay; synthetic strength profiles, not human calibration',font=F(17),fill=muted)
def scene(i,idx,done=False):
 raw=getframe(P/f'media{i}/tug.mp4',idx).resize((865,487));canvas=Image.new('RGB',(1280,720),navy);canvas.paste(raw,(20,120))
 tick=min(idx*3,len(rows[i])-1);r=rows[i][-1] if done else rows[i][tick];panel_draw(canvas,r,i,len(rows[i]) if done else tick,done)
 return canvas
# Encode each actual source-frame once; repeated 4× display frames, no intermediate invented movement.
out=subprocess.Popen(['ffmpeg','-v','error','-y','-f','rawvideo','-pix_fmt','rgb24','-s','1280x720','-r','20','-i','-','-an','-c:v','libx264','-pix_fmt','yuv420p','-preset','fast','-crf','23','-threads','2','-movflags','+faststart','RUGID-Direct-Strength-Tug.mp4'],stdin=subprocess.PIPE)
for i,n in [(0,35),(1,19)]:
 for idx in range(n):
  # Render sample and its actual measured force numbers, hold four display frames.
  b=scene(i,idx).tobytes()
  for _ in range(4):out.stdin.write(b)
 b=scene(i,n-1,True).tobytes()
 for _ in range(20):out.stdin.write(b)
out.stdin.close();assert out.wait()==0
# Review sheet: actual native frame with data annotations and a two-condition trace.
im=Image.new('RGB',(1500,1050),navy);d=ImageDraw.Draw(im);d.text((30,19),'RUGID / DIRECT PHYSICAL RESISTANCE',font=B(28),fill=teal);d.text((30,58),'One strength profile vs two opponents',font=B(40),fill=white);d.text((30,117),'All three source-native bodies grip the same guided mechanical frame. The force solver determines the outcome.',font=F(21),fill=muted)
for i,n in [(0,35),(1,19)]:
 x=30+i*735;ss=scene(i,n-1,True).resize((715,402));im.paste(ss,(x,166))
d.rounded_rectangle((30,594,945,1000),12,fill=panel);d.text((55,610),'Actual force traces — stronger profile',font=B(26),fill=white)
r=rows[0];X0,Y0,W,H=95,942,805,258
def pt(t,n):return (X0+t/(len(r)-1)*W,Y0-n/240*H)
for val in [0,60,120,180,240]:
 x,y=pt(0,val);d.line((X0,y,X0+W,y),fill='#38505e');d.text((X0-12,y),str(val),font=F(16),fill=muted,anchor='rm')
for k,col in [('FA',teal),('FB',amber),('FC',orange)]:
 d.line([pt(j,abs(value(x,k))) for j,x in enumerate(r)],fill=col,width=4)
d.line([pt(j,value(x,'FB')+value(x,'FC'))for j,x in enumerate(r)],fill='#f4e2af',width=3)
d.text((85,958),'Main',font=F(17),fill=teal);d.text((190,958),'Opponent A',font=F(17),fill=amber);d.text((335,958),'Opponent B',font=F(17),fill=orange);d.text((470,958),'Combined opposition',font=F(17),fill='#f4e2af')
d.rounded_rectangle((966,594,1470,1000),12,fill=panel);d.text((990,610),'Counterfactual qualification',font=B(24),fill=white)
for i,l in [(0,'Full-strength main'),(1,'Weaker main'),(2,'Only one opponent'),(3,'Main grip disconnected'),(4,'Main low traction')]:
 y=660+i*56;s=q[str(i)];d.text((990,y),l,font=F(19),fill=muted);d.text((1450,y),('Main wins' if s['winner']=='main' else 'Opponents win')+f' · {s["seconds"]:.2f}s',font=B(17),fill=teal if s['winner']=='main' else amber,anchor='ra')
d.text((30,1017),'Quasi-static source-sole load allocation and constrained carriage dynamics; not full free-body wrestling or calibrated muscle physiology.',font=F(17),fill=muted)
im.save('RUGID-Direct-Strength-Review.jpg',quality=92)
