import csv,re,subprocess
from pathlib import Path
F=list(csv.DictReader(open('capture/frames.csv')))
# Observer events recorded from actual source pad contacts.
L=Path('capture/planner.log').read_text().splitlines()
obs=[]
for i,l in enumerate(L):
 m=re.match(r'OBSERVE station (\d+) tick (\d+)',l)
 if m:
  facts=[]
  for q in L[i+1:i+4]:
   _,k,a,b=q.split()
   names={'chip':'chip','stone':'weight','optical_cue':'optic cue','weight_cue':'sum clue','portal_cue':'portal glyph','mixer_operator':'mixer rule','balancer_operator':'balance rule','relay_operator':'relay rule','inert_decoy':'inert decoy'}
   if k=='optical_cue': facts.append(f'salt {a} / allowed {b},{(int(b)+1)%7}')
   elif k in ('mixer_operator','relay_operator','balancer_operator'):facts.append(names[k])
   elif k=='inert_decoy':facts.append('ornament')
   else:facts.append(f'{names[k]} {a}')
  obs.append((int(m.group(2)),f'INSPECT {int(m.group(1))+1}/5  |  '+ '  /  '.join(facts)))
plan=[]
for l in L:
 m=re.match(r'PLAN (\w+) (\d+),(\d+) => (\d+)',l)
 if m:plan.append((m.group(1),*map(int,m.groups()[1:])))
plan=plan[-3:]
labels=[]
for f in F:
 tick,phase,action,stage=map(int,(f['tick'],f['phase'],f['action'],f['stage']))
 if phase==0:
  text='EXPLORE | object properties unknown until supported inspection'
  for t,q in obs:
   if t<=tick:text=q
 elif phase==1:
  a,x,y,o=plan[min(action,len(plan)-1)]
  text=({'MIX':f'MIX chips {x} + {y} -> tone {o}','BALANCE':f'BALANCE weights {x} + {y} -> sum {o}','RELAY':f'RELAY tone {x} + product {y} -> seal {o}'})[a]
  text=f'PLAN {min(action+1,3)}/3 | '+text+' | physical confirmation'
 elif phase==2:text='TARGET GLYPH MATCHED | symbolic portal interlock opens'
 elif phase==3:text='EXIT GOAL | route replanned through the opened portal'
 else:text='HOLD | no observed-state solution'
 labels.append(text)
runs=[]
i=0
while i<len(labels):
 j=i+1
 while j<len(labels) and labels[j]==labels[i]:j+=1
 runs.append((i/24,j/24,labels[i]));i=j
def esc(t):return t.replace(':','\\:').replace("'","’").replace(',','\\,').replace('%','\\%')
vf=','.join(f"drawtext=text='{esc(t)}':fontfile=/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf:fontsize=17:x=22:y=665:fontcolor=white:box=1:boxcolor=0x18292c@0.95:boxborderw=8:enable='gte(t,{a:.6f})*lt(t,{b:.6f})'" for a,b,t in runs)
subprocess.run(['ffmpeg','-v','error','-y','-i','capture/Puzzle-Room.mp4','-vf',vf,'-an','-c:v','libx264','-pix_fmt','yuv420p','-crf','25','-preset','fast','-threads','2','-movflags','+faststart','RUGID-Symbolic-Escape-Room.mp4'],check=True)
