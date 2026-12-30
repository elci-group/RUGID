import csv
from pathlib import Path as P
R=list(csv.DictReader(open('capture/trace-0.csv')))
T={}
for r in csv.DictReader(open('capture/awareness.csv')):T[int(r['tick']),int(r['id'])]=r
def stamp(seconds):
 c=round(seconds*100);return f'{c//360000}:{c//6000%60:02d}:{c//100%60:02d}.{c%100:02d}'
H="""[Script Info]
ScriptType: v4.00+
PlayResX: 1280
PlayResY: 720
ScaledBorderAndShadow: yes
[V4+ Styles]
Format: Name,Fontname,Fontsize,PrimaryColour,SecondaryColour,OutlineColour,BackColour,Bold,Italic,Underline,StrikeOut,ScaleX,ScaleY,Spacing,Angle,BorderStyle,Outline,Shadow,Alignment,MarginL,MarginR,MarginV,Encoding
Style: Chip,DejaVu Sans,19,&H00F9F3E7,&H00FFFFFF,&H00433628,&H00433628,-1,0,0,0,100,100,0,0,3,8,0,7,26,26,19,1
Style: Bottom,DejaVu Sans,23,&H00F6F2E9,&H00FFFFFF,&H0025201A,&H0025201A,-1,0,0,0,100,100,0,0,3,7,0,1,28,22,29,1
Style: Title,DejaVu Sans,20,&H00ECDDC9,&H00FFFFFF,&H001D2B2B,&H001D2B2B,-1,0,0,0,100,100,1,0,3,8,0,7,26,26,19,1
Style: Result,DejaVu Sans,31,&H00F7EFDF,&H00FFFFFF,&H00313732,&H00313732,-1,0,0,0,100,100,0,0,3,10,0,7,34,26,19,1
[Events]
Format: Layer,Start,End,Style,Name,MarginL,MarginR,MarginV,Effect,Text"""
L=[H]
def event(lo,hi,style,s):L.append(f'Dialogue: 0,{stamp(lo)},{stamp(hi)},{style},,0,0,0,,{s}')
end=(len(R)+3)//4/24
names=['Ambient','Fragment 1','Fragment 2','Field relay','Reserve relay','Lift cue']
event(0,end,'Title',r'{\pos(25,18)}RUGID / REACTION AWARENESS     •     NATIVE MASKED-SENSOR TEST')
for lo in range(0,len(R),12):
 hi=min(lo+12,len(R));r=R[lo]
 for id in range(1,5):
  a=T.get((lo,id));x=24+(id-1)*310
  if not a:line=r'{\c&HACB0B1&}'+names[id].upper()+r' / UNDISCOVERED\NNo query permitted'
  else:
   known=a['known']=='1';occluded=a['occluded']=='1';recent=int(a['age'])<12
   status='UNKNOWN' if not known else 'LAST KNOWN' if occluded else 'FRESH CHECK' if recent else 'CACHED'
   co='&HA4ADEE&' if not known else '&H65D6F4&' if occluded else '&HA9E9A9&' if recent else '&HDECFB9&'
   risk=f"{float(a['severity']):.2f}" if known else '--';age=int(a['age'])/60
   line=r'{\c'+co+'}'+names[id].upper()+' / '+status+r'\N'+f"Checks {a['checks']}  |  age {age:.1f}s"+r'\N'+f"Risk {risk}  |  next every {int(a['cadence'])/60:.2f}s"
  event(lo/96,hi/96,'Chip',r'{\pos('+str(x)+',55)}'+line)
 id=int(r['focus']);text='Reaction focus: '+(names[id] if id>=0 and id<len(names) else 'none')+'    |    Physical solver: 60 Hz    |    sensory budget: max 2/tick'
 event(lo/96,hi/96,'Title',r'{\pos(25,133)}'+text)
def label(t):
 if t<119:return 'Hazards enter the agent model only when observable cues are delivered'
 if t<300:return 'Significant relay and nearby fragment compete for bounded re-observation'
 if t<458:return 'Field cue deliberately masked from agent sensors; remembered evidence ages'
 if t<650:return 'FIELD UNKNOWN: evidence expired; player camera still renders the room'
 if t<780:return 'Field cue reappears and is sampled immediately; no hidden knowledge'
 if t<1490:return 'Checks are asynchronous to the continuing native physical simulation'
 return 'Gate and contact dynamics continue unchanged under sensory scheduling'
prev=label(0);start=0
for t in range(len(R)):
 curr=label(t)
 if curr!=prev:event(start/96,t/96,'Bottom',prev);prev=curr;start=t
event(start/96,end,'Bottom',prev)
# End card reports measured 60-second test counts, not scaled estimates.
q=end
event(q,q+6.5,'Result',r'{\pos(36,36)}MEASURED RE-OBSERVATIONS PER 60 SECONDS')
rr=[('Same severity','near 75   /   far 50'),('Same distance','high severity 82   /   low severity 40'),('Magnitude alone','high 56   /   low 51'),('Distance vs importance','distant significant 76   /   nearby minor 42'),('Same source changes','far/minor 34   →   near/significant 142'),('Overload','worst actual wait 2.00s   /   bound 2.12s')]
for j,(a,b) in enumerate(rr):
 event(q,q+6.5,'Result',r'{\pos(42,'+str(112+j*82)+r')}'+a+r'   •   '+b)
event(q,q+6.5,'Bottom','Game telemetry only / actual fixed 60-second counts / no real-world safety calibration')
P('awareness.ass').write_text('\n'.join(L)+'\n')
