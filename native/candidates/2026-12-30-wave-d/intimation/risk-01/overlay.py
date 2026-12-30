#!/usr/bin/env python3
"""Caption actual captured native frame index; no planned positions or invented outcomes."""
import csv,pathlib,math
D=pathlib.Path('.');profiles=['CAUTIOUS','BALANCED','RISK-SEEKING'];paths=[]
rate=[18,30.5,46.5,64]
def ts(sec):
 h=int(sec//3600);m=int(sec//60)%60;s=sec%60
 return f'{h}:{m:02}:{s:05.2f}'
base='''[Script Info]
ScriptType: v4.00+
PlayResX: 1280
PlayResY: 720
WrapStyle: 2
[V4+ Styles]
Format: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding
Style: Header,DejaVu Sans,26,&H00FFFFFF,&H00FFFFFF,&H00172832,&H00172832,1,0,0,0,100,100,0,0,3,7,0,7,28,20,17,1
Style: Info,DejaVu Sans,20,&H00E4FCF2,&H00FFFFFF,&H00172832,&H00172832,0,0,0,0,100,100,0,0,3,6,0,7,28,20,70,1
Style: Footer,DejaVu Sans,22,&H00FFFFFF,&H00FFFFFF,&H00172832,&H00172832,1,0,0,0,100,100,0,0,3,8,0,1,28,30,23,1
Style: Legend,DejaVu Sans,16,&H00FFFFFF,&H00FFFFFF,&H00172832,&H00172832,0,0,0,0,100,100,0,0,3,5,0,9,30,35,18,1
[Events]
Format: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text
'''
for i,name in enumerate(profiles):
 stem=f'risk-{i}-8-396';rows=list(csv.DictReader(open(stem+'-frames.csv')));assert rows
 spans=[]
 def label(r):
  stage=int(r['stage']);branch='EXPOSED SHORTCUT' if int(r['branch']) else 'PROTECTED BYPASS';tick=int(r['tick']);event=int(r['outcome']);rem=int(r['remaining']);remSec=math.ceil(rem/60)
  game='GAME EVENT: NONE'
  if r['done']=='1':game='FINISHED  /  all four checkpoints reached'
  elif r['terminal']=='1':game='ATTEMPT LOST  /  fatality abstraction, run ends'
  elif event==1 and rem:game=f'TIME LOSS  /  stopping command for {remSec} s'
  elif event==2 and rem:game=f'MOBILITY PENALTY  /  speed capped at 0.32 m/s for {remSec} s'
  elif event==1:game='TIME PENALTY SERVED  /  movement resumes'
  elif event==2:game='MOBILITY PENALTY EXPIRED  /  movement resumes'
  return (f'RUGID   /   {name}   /   STAGE {stage} OF 4',rf'{branch}  ·  Stage exposed risk {rate[stage-1]:g}%\NPolicy cost: safe {float(r["safe_cost"]):.1f}s  |  risk {float(r["risk_cost"]):.1f}s',game,rf'Replay excerpts · 2×\NSimulation {int(tick/60):02}s  |  Seed 396\NTeal = protected · Red/amber = risk')
 old=None
 for n,r in enumerate(rows):
  assert int(r['frame'])==n
  k=label(r)
  if k!=old:
   if old is not None:spans.append((start,n,old))
   old=k;start=n
 spans.append((start,len(rows),old))
 with open(stem+'.ass','w') as f:
  f.write(base)
  for a,b,l in spans:
   for style,text in zip(['Header','Info','Footer','Legend'],l):
    f.write(f'Dialogue: 0,{ts(a/24)},{ts(b/24)},{style},,0,0,0,,{text}\n')
 print(stem,len(rows),round(len(rows)/24,3))
