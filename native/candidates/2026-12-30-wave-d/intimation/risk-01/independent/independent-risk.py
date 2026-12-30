import csv,glob,json,math
from pathlib import Path
import numpy as np
P=Path('/tmp/rugid-risk-astra')
rates=[(.14,.03,.01),(.20,.08,.025),(.28,.13,.055),(.30,.22,.12)]
weights=[10,2.2,.22];mask=(1<<64)-1
def draw(seed,stage):
 x=(seed+(stage+1)*0x9e3779b97f4a7c15)&mask
 x=((x^(x>>30))*0xbf58476d1ce4e5b9)&mask
 x=((x^(x>>27))*0x94d049bb133111eb)&mask
 x=x^(x>>31)
 return (x>>11)*2**-53
def outcome(u,p):
 d,m,l=p
 return 3 if u<l else 2 if u<l+m else 1 if u<l+m+d else 0
R={}
for i in range(3):
 events=list(csv.DictReader(open(P/f'risk-{i}-8-396-events.csv')))
 decisions=[e for e in events if e['type']=='DECISION'];gates=[e for e in events if e['type']=='GATE']
 assert len(decisions)==len(gates)==4
 seq=[];results=[];err=0
 for j,(d,g) in enumerate(zip(decisions,gates)):
  a=float(d['safe_length'])/.64
  delay,slow,lost=rates[j];cost=delay*2.2+slow*3*(1-.32/.88)+lost*(18+8*j)
  b=float(d['risk_length'])/.88+weights[i]*cost
  err=max(err,abs(a-float(d['safe_cost'])),abs(b-float(d['risk_cost'])))
  assert int(d['branch'])==int(b<a)==int(g['branch'])
  u=draw(396,j);assert abs(u-float(g['roll']))<5e-10
  assert int(g['outcome'])==(outcome(u,rates[j]) if int(g['branch']) else 0)
  assert abs(float(g['x']))>=.78 and ((float(g['x'])*(1 if j%2==0 else -1)>0)==bool(int(g['branch'])))
  seq.append('risk' if int(d['branch']) else 'safe');results.append(int(g['outcome']))
 assert err<1e-6
 a=np.genfromtxt(P/f'risk-{i}-8-396.csv',delimiter=',',names=True)
 root=np.stack([a['x'],a['z']],axis=1);step=np.linalg.norm(np.diff(root,axis=0),axis=1);assert step.max()<.02
 R[str(i)]={'decisions':seq,'outcomes':results,'max_cost_error':err,'ticks':len(a),'max_root_step_m':float(step.max()),'min_reported_clearance':float(a['clearance'].min()),'end':[float(a['x'][-1]),float(a['z'][-1])]}
emp=[];published=list(csv.DictReader(open(P/'probability.csv')))
for stage,p in enumerate(rates):
 counts=[0]*4
 for s in range(100000,200000):counts[outcome(draw(s,stage),p)]+=1
 expected=[1-sum(p),p[0],p[1],p[2]]
 assert counts==[int(published[stage][k]) for k in ['clean_count','delay_count','mobility_count','lost_count']]
 held=[0]*4
 for s in range(200000,300000):held[outcome(draw(s,stage),p)]+=1
 for k in range(4): assert abs(held[k]/1e5-expected[k])<.006
 emp.append({'stage':stage+1,'expected':expected,'observed':[c/1e5 for c in counts],'counts':counts,'heldout_counts':held})
json.dump({'policies':R,'monte_carlo':emp},open('qualification.json','w'),indent=2)
print(json.dumps({'policies':R,'monte_carlo':emp},indent=2))
