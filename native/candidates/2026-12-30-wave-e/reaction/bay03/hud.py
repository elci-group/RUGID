import csv,sys
from pathlib import Path
mode=int(sys.argv[1]);limit=int(sys.argv[2]) if len(sys.argv)>2 else 3000
R=list(csv.DictReader(open(f'trace-{mode}.csv')))
# Native render emits each 4th tick; 24fps output.
scale=96
def timestamp(t):
 cs=round(t*100/scale);return f'{cs//360000}:{cs//6000%60:02d}:{cs//100%60:02d}.{cs%100:02d}'
header="""[Script Info]
ScriptType: v4.00+
PlayResX: 1280
PlayResY: 720
ScaledBorderAndShadow: yes
[V4+ Styles]
Format: Name,Fontname,Fontsize,PrimaryColour,SecondaryColour,OutlineColour,BackColour,Bold,Italic,Underline,StrikeOut,ScaleX,ScaleY,Spacing,Angle,BorderStyle,Outline,Shadow,Alignment,MarginL,MarginR,MarginV,Encoding
Style: Chip,DejaVu Sans,17,&H00F9F3E7,&H00FFFFFF,&H00433628,&H00433628,-1,0,0,0,100,100,0,0,3,8,0,7,26,26,19,1
Style: Bottom,DejaVu Sans,25,&H00F6F2E9,&H00FFFFFF,&H0025201A,&H0025201A,-1,0,0,0,100,100,0,0,3,7,0,1,28,22,29,1
Style: Title,DejaVu Sans,18,&H00ECDDC9,&H00FFFFFF,&H001D2B2B,&H001D2B2B,-1,0,0,0,100,100,1,0,3,8,0,7,26,26,19,1
[Events]
Format: Layer,Start,End,Style,Name,MarginL,MarginR,MarginV,Effect,Text"""
lines=[header]
def event(lo,hi,style,txt):lines.append(f'Dialogue: 0,{timestamp(lo)},{timestamp(hi)},{style},,0,0,0,,{txt}')
N=min(len(R),limit);names=['DEBRIS 01','DEBRIS 02','FIELD RELAY','RESERVE RELAY'];deadline=[1320,1600,1110 if mode==1 else 620,780]
event(0,N,'Title',r'{\pos(24,17)}RUGID / REACTION BAY 03     •     '+('BASE RUN     /     FIELD SIGNAL URGENT' if mode==0 else 'COUNTERFACTUAL     /     FIELD SIGNAL LOWER PRIORITY'))
def state(r):
 active=int(r['active']);ab=int(r['aborting']);p=int(r['phase']);g=float(r['gate']);k=int(r['keydest']);window=r['window']=='1'
 if g>=.999:return 'Rescue access granted  /  both fragments deposited + field secured'
 if g>0:return 'Rescue window accepted  /  shutter rises'
 if ab>=0:return 'PREEMPT: withdraw unlatched hands  /  reconsider observed hazards'
 if r.get("aligning")=="1":return "Motor stages the unresolved parcel and aligns the selected cassette"
 if r.get("aligning")=="2":return "Cassette parked; original parcel returned for the next decision"
 if int(r['tick'])>=1855 and g<.99:return 'FAILED: cassette spent on reserve; field unresolved and rescue window closed'
 if active>=0:
  if active==2 and p in (3,4,5,6,7) and float(r['r3'])>float(r['r2'])+.18:return 'NEW HIGHER PRIORITY: reserve cue rises / defer until both hands can release'
  if active>=2:
   if p in (1,2):return f'REACH: {names[active]}  /  reject competing use of the only cassette'
   if p in (3,4,5,6,7):return f'{names[active]}  /  bilateral contact; allocate cassette to chosen socket'
   if p==8:return 'Cassette placed  /  alternate allocation blocked by empty resource'
  if p in (1,2):return f'REACH: {names[active]}  /  verify opposing grip surfaces'
  if p in (3,4,5,6,7):return f'TRANSFER: {names[active]}  /  two hands constrained'
  if p==8:return 'Hands withdrawn  /  moving conveyor discharges fragment'
 if window:return 'Rescue offer cannot be accepted yet  /  unresolved requirements'
 if int(r['tick'])>=1490:return 'Await external rescue conditions'
 if k==2:return 'Cassette spent on field  /  reserve unavailable  /  reassess falling objects'
 if k==3:return 'Cassette spent on reserve  /  required field unavailable'
 return 'Observe changing stimuli  /  temporary deferral as shock falls'
for lo in range(0,N,20):
 hi=min(N,lo+20);r=R[lo];t=int(r['tick']);act=int(r['active'])
 for i in range(4):
  st=int(r[f's{i}']);risk=float(r[f'r{i}']);status=['DORMANT','AVAILABLE','BLOCKED'][st]
  if i==act:status='ACTIVE'
  if i==int(r['keydest']) or (i<2 and int(r[f'p{i}s'])==6):status='RESOLVED'
  colors={'DORMANT':'&HC1B6AD&','AVAILABLE':'&H65D6F4&','BLOCKED':'&HAAAAE5&','ACTIVE':'&H98F7AE&','RESOLVED':'&HA5D8A0&'}
  colour=colors[status];value='-' if risk<0 else f'{risk:.2f}'
  event(lo,hi,'Chip',r'{\pos('+str(24+i*312)+r',48)\c'+colour+'}'+names[i]+('  |  '+status)+r'\N'+f'Priority {value}    Goal +{max(0,(deadline[i]-t)/60):.1f}s')
 s=f"CASSETTES {r['token']}   /   BAY INTEGRITY {float(r['integrity']):.0f}%   /   RESERVE {float(r['aux']):.0f}%   /   EXTERNAL LIFT "+('AVAILABLE' if r['window']=='1' else 'OFFLINE')
 event(lo,hi,'Chip',r'{\pos(24,101)}'+s)
period=(0,state(R[0]))
for i,r in enumerate(R[:N]):
 txt=state(r)
 if txt!=period[1]:
  event(period[0],i,'Bottom',period[1]);period=(i,txt)
event(period[0],N,'Bottom',period[1])
Path(f'hud-{mode}.ass').write_text('\n'.join(lines)+'\n')
