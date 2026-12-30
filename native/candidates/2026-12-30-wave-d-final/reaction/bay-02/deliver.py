"""Build an evidence-aligned caption/audio track from the simulation trace, not its controller."""
import csv,math,struct,wave,random
from pathlib import Path
rows=list(csv.DictReader(open('trace-0.csv'))); fps=24; ticksPerFrame=3; simratio=fps*ticksPerFrame
def timestamp(t):
 cs=round(t*100)
 return f'{cs//360000}:{cs//6000%60:02d}:{cs//100%60:02d}.{cs%100:02d}'
lines=['''[Script Info]
ScriptType: v4.00+
PlayResX: 1280
PlayResY: 720
ScaledBorderAndShadow: yes
[V4+ Styles]
Format: Name,Fontname,Fontsize,PrimaryColour,SecondaryColour,OutlineColour,BackColour,Bold,Italic,Underline,StrikeOut,ScaleX,ScaleY,Spacing,Angle,BorderStyle,Outline,Shadow,Alignment,MarginL,MarginR,MarginV,Encoding
Style: ID,DejaVu Sans,17,&H00FCF1DE,&H00FFFFFF,&H00433628,&H00433628,-1,0,0,0,100,100,1,0,3,5,0,7,26,26,19,1
Style: Word,DejaVu Sans,24,&H00F6F2E9,&H00FFFFFF,&H0025201A,&H0025201A,-1,0,0,0,100,100,0,0,3,6,0,1,28,22,29,1
[Events]
Format: Layer,Start,End,Style,Name,MarginL,MarginR,MarginV,Effect,Text''']
def caption(st,end,style,text):lines.append(f'Dialogue: 0,{timestamp(st/simratio)},{timestamp(end/simratio)},{style},,0,0,0,,{text}')
caption(0,len(rows),'ID','RUGID   /   REACTION     •     BAY 02')
def phase(row):
 t=int(row['tick']);g=float(row['gate'])
 if g>=.99:return 'Rescue lift docked'
 if g>0:return 'External rescue signal  /  shutter opening'
 if t>=515: idx='1';seq='02'
 else: idx='0';seq='01'
 state=int(row['stage'+idx]);ph=int(row['phase'])
 if state==0:return 'Sealed bay  /  waiting'
 if state==1:return f'{seq}   Chute release  /  falling fragment'
 if state==2:return f'{seq}   Obstruction  /  reaching for contact' if ph>=1 else f'{seq}   Impact detected  /  attention shifts'
 if state==3:return f'{seq}   Both hands engaged  /  lifting' if ph<5 else f'{seq}   Both hands engaged  /  moving to belt'
 if state in (4,5):return f'{seq}   Hands released  /  belt to hopper'
 if state==6:return 'Bay clear  /  waiting for rescue' if idx=='1' else 'First fragment contained'
 return ''
period=None
for r in rows:
 text=phase(r)
 if period is None:period=(int(r['tick']),text)
 elif text!=period[1]:caption(period[0],int(r['tick']),'Word',period[1]);period=(int(r['tick']),text)
caption(period[0],len(rows),'Word',period[1]);Path('labels.ass').write_text('\n'.join(lines)+'\n')
# Event sonification: ventilation noise, light metal transients at measured state transitions, and a lift motor, not recordings of a fire.
rng=random.Random(53);sr=24000;dur=math.ceil(len(rows)/ticksPerFrame)/fps
impulses=[]
for i in range(1,len(rows)):
 for key in ('stage0','stage1'):
  cur=int(rows[i][key]);old=int(rows[i-1][key])
  if cur!=old and cur in (1,2,3,4,6):impulses.append((i/simratio,{1:.30,2:.60,3:.13,4:.17,6:.48}[cur],{1:235,2:119,3:415,4:255,6:170}[cur]))
for key in ('y0','y1'):
 for i in range(1,len(rows)-1):
  if float(rows[i][key])+1e-5<min(float(rows[i-1][key]),float(rows[i+1][key])) and float(rows[i][key])>1:impulses.append((i/simratio,.52,135))
out=bytearray();lp=0
for n in range(round(dur*sr)):
 t=n/sr;r=rows[min(len(rows)-1,int(t*simratio))];g=float(r['gate']);lp=.979*lp+.021*rng.uniform(-1,1)
 x=.028*lp+.005*math.sin(t*2*math.pi*62)+(.009*math.sin(t*2*math.pi*92) if 0<g<1 else 0)
 for start,vol,p in impulses:
  a=t-start
  if 0<=a<.42:x+=vol*(.58*math.sin(2*math.pi*p*a)*math.exp(-26*a)+.28*math.sin(2*math.pi*(p*3.13)*a)*math.exp(-19*a)+.50*rng.uniform(-1,1)*math.exp(-48*a))
 out+=struct.pack('<h',int(max(-.95,min(.95,x))*32767))
with wave.open('bay.wav','wb') as w:w.setparams((1,2,sr,0,'NONE',''));w.writeframes(out)
