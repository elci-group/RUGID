import csv,sys,json
from pathlib import Path
mode=int(sys.argv[1]);R=list(csv.DictReader(open(f'c{mode}/trace.csv')))
fps=24;stride=3;ratio=fps*stride;end=(len(R)+stride-1)//stride/fps
def stamp(s):
 q=round(s*100);return f'{q//360000}:{q//6000%60:02d}:{q//100%60:02d}.{q%100:02d}'
H="""[Script Info]
ScriptType: v4.00+
PlayResX: 1280
PlayResY: 720
ScaledBorderAndShadow: yes
[V4+ Styles]
Format: Name,Fontname,Fontsize,PrimaryColour,SecondaryColour,OutlineColour,BackColour,Bold,Italic,Underline,StrikeOut,ScaleX,ScaleY,Spacing,Angle,BorderStyle,Outline,Shadow,Alignment,MarginL,MarginR,MarginV,Encoding
Style: Chip,DejaVu Sans,21,&H00F9F3E7,&H00FFFFFF,&H00433628,&H00433628,-1,0,0,0,100,100,0,0,3,7,0,7,26,26,19,1
Style: Bottom,DejaVu Sans,25,&H00F6F2E9,&H00FFFFFF,&H0025201A,&H0025201A,-1,0,0,0,100,100,0,0,3,7,0,1,28,22,29,1
Style: Title,DejaVu Sans,20,&H00ECDDC9,&H00FFFFFF,&H001D2B2B,&H001D2B2B,-1,0,0,0,100,100,1,0,3,8,0,7,26,26,19,1
[Events]
Format: Layer,Start,End,Style,Name,MarginL,MarginR,MarginV,Effect,Text"""
L=[H]
def event(lo,hi,style,s):L.append(f'Dialogue: 0,{stamp(lo)},{stamp(hi)},{style},,0,0,0,,{s}')
name={0:"A  /  NEAR-BALANCED CHOICES",1:"B  /  WITHDRAWAL CUE LESS SEVERE",3:"C  /  ROUTE CUE CHANGES MID-REACH"}[mode]
event(0,end,'Title',r'{\pos(26,17)}RUGID / FIGHT OR FLIGHT    •    '+name)
for t in range(0,len(R),12):
 r=R[t];e=min(end,(t+12)/ratio);selected=int(r['choice']);p=int(r['phase'])
 for j,key in enumerate(('control','retreat')):
  q=float(r[key+'_cost']);risk=float(r['observed_control_risk' if j==0 else 'observed_route_risk'])
  state='UNKNOWN' if risk<0 else 'COMMITTED' if j==selected else 'BLOCKED' if q<0 else 'AVAILABLE'
  col='&HA6EBA9&' if j==selected else '&H8CE5EF&' if state=='AVAILABLE' else '&HBBBABE&'
  head='ENGAGE / CONTROL' if j==0 else 'WITHDRAW / RETREAT'
  txt=head+' | '+state+r'\N'+('Estimated cost '+f'{q:.3f}' if q>=0 else 'Estimated cost unavailable')+'   |   '+('Cue risk '+f'{risk:.2f}' if risk>=0 else 'Cue not yet observed')
  event(t/ratio,e,'Chip',r'{\pos('+str(26+j*620)+r',55)\c'+col+'}'+txt)
 event(t/ratio,e,'Chip',r'{\pos(26,110)}'+f"ABSTRACT GAME RESERVE {float(r['reserve']):.1f}/100  |  elapsed {t/60:.1f}s  |  60Hz physics, ≤2 sensory queries/tick")
def label(r):
 t=int(r['tick']);act=int(r['choice']);ph=int(r['phase'])
 if r['success']=='1':return 'SUCCESS: entire source mesh has cleared the actual open gate'
 if t<36:return 'Identical initial scene; the agent has not observed either option yet'
 if t<119:return 'Risk cue arrives; retreat evidence still unknown, decision deferred'
 if r['rewind']=='1':return 'RECONSIDER: new observable cue lowers retreat cost; withdraw before grasp'
 if act==0:
  if ph in (1,2):return 'ENGAGE selected after comparing costs; source hands reach for control object'
  if ph in (3,4,5,6,7):return 'Verified bilateral hand contact; move the control object into its socket'
  if ph==8:return 'Control seated; physical condition for the short gate is satisfied'
  if float(r['bench'])>-1.70:return 'Supported rack parks; gate unlocks after the actual physical intervention'
  return 'Intimation-driven gait follows the short, now available exit'
 if act==1:
  if float(r['bench'])>-1.70:return 'RETREAT selected; hazard stays unresolved while rack clears the route'
  return 'Intimated withdrawal along the longer route; unresolved game risk still costs points'
 return 'No action chosen without usable observations'
start=0;prior=label(R[0])
for t,r in enumerate(R):
 val=label(r)
 if val!=prior:
  event(start/ratio,t/ratio,'Bottom',prior);start=t;prior=val
event(start/ratio,end,'Bottom',prior)
last=R[-1]
event(end,end+2.5,'Title',r'{\pos(24,24)}'+name)
event(end,end+2.5,'Bottom',f"ACTUAL OUTCOME: {float(last['reserve']):.1f} reserve left   |   {int(last['step_count'])} accepted physical steps")
if mode==3:
 q=end+2.5
 event(q,q+6.5,'Title',r'{\pos(28,26)}EIGHT RUNS  /  FICTIONAL EXPECTED COST AND REALISED GAME SCORE')
 rows=[("A  Balanced cue", "Engage 16.160  vs  Retreat 16.175  /  actual 40.41"),
       ("B  Less severe route", "Retreat 13.375  vs  Engage 16.160  /  actual 38.95"),
       ("Same cues, effort weight ↑", "Retreat 17.150  vs  Engage 17.360  /  actual 50.78"),
       ("C  Cue arrives during reach", "Reconsider at tick155  /  no grip  /  actual 39.70"),
       ("Neither option available", "No crossing; deadline expires  /  actual 95.93"),
       ("Retreat gate closes later", "Observe revocation at260; stops outside  /  actual 87.74")]
 for j,(a,b) in enumerate(rows):
  event(q,q+6.5,'Chip',r'{\pos(28,'+str(95+j*84)+')}'+a+r'\N'+b)
 event(q,q+6.5,'Bottom','Game cost units only / actual source-mesh exit checks / no real danger calibration')
Path(f'labels-{mode}.ass').write_text('\n'.join(L)+'\n')
