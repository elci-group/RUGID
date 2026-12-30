from pathlib import Path
import itertools,re,json
import numpy as np
p=Path('/tmp/rugid-puzzle-room')
out={}
for name in ['variant0','variant1','missing']:
 d=p/name;log=(d/'planner.log').read_text();a=np.genfromtxt(d/'trace.csv',delimiter=',',names=True)
 F=re.findall(r'^  FACT (\w+) (\d+) (\d+)$',log,re.M)
 T={};C=[];S=[]
 for k,v,w in F:
  v=int(v);w=int(w)
  if k=='chip':C.append(v)
  elif k=='stone':S.append(v)
  elif k!='inert_decoy':T[k]=(v,w)
 assert len(F)==15
 salt,allowed=T['optical_cue'];targetWeight=T['weight_cue'][0];portal=T['portal_cue'][0];mixA,mixB=T['mixer_operator'];mul,mod=T['relay_operator']
 sols=[]
 for x,y in itertools.combinations(sorted(C),2):
  tone=(mixA*x+mixB*y+salt)%mod
  for c,e in itertools.combinations(sorted(S),2):
   seal=(tone+mul*c*e+salt)%mod
   if tone in [allowed,(allowed+1)%mod] and c+e==targetWeight and seal==portal:sols.append({'chips':[x,y],'stones':[c,e],'tone':tone,'seal':seal})
 assert len(sols)==(0 if name=='missing' else 1)
 rc=np.stack([a['x'],a['z']],axis=1); maxstep=np.max(np.linalg.norm(np.diff(rc,axis=0),axis=1));assert maxstep<.02
 gate=np.flatnonzero(a['gate']>0)
 commits=re.findall(r'^COMMIT symbolic action (\d+) type (\d+) args (\d+),(\d+) out (\d+) tick (\d+)',log,re.M)
 if sols:
  assert len(commits)==3 and len(gate)>0
  m=sols[0];by={int(c[1]):[int(c[2]),int(c[3]),int(c[4])] for c in commits}
  assert by[0]==m['chips']+[m['tone']] and by[1]==m['stones']+[targetWeight] and by[2]==[m['tone'],m['stones'][0]*m['stones'][1],portal]
  assert int(commits[-1][5])<gate[0] # one sample per consecutive tick
  prev=-1
  for c in commits:
   tick=int(c[5])
   idx=(a['tick']>prev)&(a['tick']<tick)&(a['aim0']>.9999)&(a['aim1']>.9999)&(a['contact0']==1)&(a['contact1']==1)
   assert idx.any();prev=tick
  assert a['z'][-1]>15.4 and a['seal'][-1]==portal
 else:
  assert not len(gate) and not len(commits) and a['z'][-1]<13 and a['seal'][-1]==-1
 out[name]={'observed_facts':len(F),'enumerated_solutions':sols,'committed_actions':len(commits),'gate_first_motion':int(gate[0]) if len(gate) else None,'poses':len(a),'max_root_tick_m':float(maxstep),'final_z':float(a['z'][-1])}
json.dump(out,open('independent.json','w'),indent=2);print(json.dumps(out,indent=2))
