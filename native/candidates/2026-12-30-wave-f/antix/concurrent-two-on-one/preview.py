import pathlib, csv, json, subprocess
from PIL import Image,ImageDraw,ImageFont
P=pathlib.Path(__file__).parent
q=json.loads((P/'qualification.json').read_text())
vid=P/'media3/contest.mp4'
# Render frames were sampled at every ten physics ticks, playback 12fps (2x simulation time).
def frame(t,path):
 subprocess.run(['ffmpeg','-v','error','-y','-ss',str((t//10)/12),'-i',str(vid),'-frames:v','1',str(path)],check=True)
base=Image.new('RGB',(1500,1070),'#101b25');d=ImageDraw.Draw(base);font='/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf';bold='/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf'
F=lambda n:ImageFont.truetype(font,n);B=lambda n:ImageFont.truetype(bold,n)
d.text((30,20),'RUGID / CONCURRENT INTIMATION',font=B(28),fill='#8dc9cb')
d.text((30,62),'Two opponents. One task.',font=B(45),fill='#f3f6f6')
d.text((30,124),'Actual native H09 bodies • independent pressure switches • one visual region per tick',font=F(23),fill='#adc0c8')
st=[(120,'1  APPROACH','Both opponents moving toward their own controls'),(190,'2  CONCURRENT CHANGES','Two physical contacts; the runner observes both'),(q['3']['finish_tick']-10,'3  GOAL','The runner detours around the two gates')]
for i,(t,title,sub) in enumerate(st):
 path=P/f'frame{i}.jpg';frame(t,path);im=Image.open(path).convert('RGB').resize((462,260))
 x=30+i*490;d.rounded_rectangle((x,175,x+470,530),12,fill='#1b2b38');d.text((x+10,186),title,font=B(21),fill='white');base.paste(im,(x+4,221));d.text((x+9,493),sub,font=F(15),fill='#bdd0d8')
d.rounded_rectangle((30,552,950,1012),12,fill='#1b2b38')
d.text((52,570),'Accepted body trajectories: top view',font=B(26),fill='white')
left,top,w,h=95,635,765,320
# plot x horizontally, route progress along y; rotate plot for easy reading.
def xy(x,z):return (left+int(z/14.2*w),top+int((x+3)/6*h))
colors=['#9fa8ad','#e5be6e','#d89368','#64dad4']
for idx in range(4):
 tr=list(csv.DictReader(open(P/f'q{idx}/trace.csv')))
 points=[xy(float(a['rx']),float(a['rz'])) for a in tr[::4]]
 d.line(points,fill=colors[idx],width=4 if idx==3 else 2)
for x,hx in [(-.55,.65),(.75,.65)]:
 a=xy(x-hx,7.11);b=xy(x+hx,7.39);d.rectangle((a[0],a[1],b[0],b[1]),fill='#d85c56')
for i,lab in enumerate(['No opposition','Opponent A','Opponent B','Both opponents']):
 x=60+(i%2)*220;y=965+(i//2)*20;d.line((x,y+10,x+20,y+10),fill=colors[i],width=4);d.text((x+27,y),lab,font=F(16),fill='#dbe6e9')
d.rounded_rectangle((970,552,1470,1012),12,fill='#1b2b38')
d.text((994,570),'Completion results',font=B(26),fill='white')
y=625
for i,l in [(0,'No opposition'),(1,'Opponent A only'),(2,'Opponent B only'),(3,'Both opponents'),(4,'Second signal obscured')]:
 v=q[str(i)]['finish_tick'];val=f'{(v+1)/60:.2f} s' if v is not None else 'Held safely'
 d.text((994,y),l,font=F(20),fill='#dee8ed');d.text((1438,y),val,font=B(20),fill='#68d7be' if v is not None else '#e9b66e',anchor='ra');y+=50
d.text((994,900),f"Both latches: tick {q['3']['latch_ticks'][0]}",font=F(20),fill='#d4e5e8')
d.text((994,931),f"Observed: {q['3']['observed_ticks'][0]} and {q['3']['observed_ticks'][1]}",font=F(20),fill='#d4e5e8')
d.text((35,1035),'Bounded competitive control challenge, not unscripted physical fighting or full-title deployment.',font=F(18),fill='#a6b7c1')
base.save(P/'RUGID-Two-on-One-Review.jpg',quality=91)
