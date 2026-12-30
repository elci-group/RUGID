from pathlib import Path as P
from hashlib import sha256
import csv,json,math,re
def read(mode): return list(csv.DictReader(open(f'trace-{mode}.csv')))
def digest(path):return sha256(P(path).read_bytes()).hexdigest()
A=read(0);B=read(1)
def first(R,p):return next((int(r['tick'])for r in R if p(r)),None)
assert A[:119]==B[:119], "counterfactual diverged prior to changed cue"
assert digest('trace-0.csv')==digest('trace-5.csv'),"packet permutation nondeterminism"
out={}
for i in range(7):
 R=read(i);assert len(R)>1000 and [int(r['tick'])for r in R]==list(range(len(R)))
 out[str(i)]={'sha256':digest(f'trace-{i}.csv'),'ticks':len(R),'first_grasp_fragment':first(R,lambda r:r['p0s']=='3'),'first_grasp_cassette':first(R,lambda r:r['ks']=='3'),'cassette_choice':int(R[-1]['keydest']),'first_gate_motion':first(R,lambda r:float(r['gate'])>0),'rescue_completed':float(R[-1]['gate'])==1,'final_integrity':float(R[-1]['integrity']),'peak_outstanding':max(sum(r[f's{j}']!='0' for j in range(4))for r in R)}
 assert out[str(i)]['rescue_completed']==(i in (0,5))
 for k in ('p0','p1'):
  start=next(j for j,r in enumerate(R) if r[k+'s']=='1')
  accel=[(float(R[j+1][k+'y'])-2*float(R[j][k+'y'])+float(R[j-1][k+'y']))*3600 for j in range(start+2,start+15)]
  assert max(abs(a+9.81) for a in accel)<.006
 assert 'sampled_prop_overlap_ticks=0 max_prop_penetration_m=0.000000 sampled_source_body_overlap_ticks=0 max_source_penetration_m=0.000000' in P(f'qa{i}.txt').read_text()
 assert out[str(i)]['peak_outstanding']>=3
 for k in ['p0','p1','k']:
  for t,r in enumerate(R):
   if r[k+'s']=='3':
    assert r['contact']=='1' and max(abs(float(r[m])) for m in ['gapL','gapR'])<.004
    if t:assert math.dist(tuple(float(r[k+a]) for a in 'xyz'),tuple(float(R[t-1][k+a]) for a in 'xyz'))<.007
 if i==4:assert all(r['p0s']!='6' and r['p1s']!='6' and r['ks']!='6' for r in R)
 if i==2:assert R[-1]['token']=='0' and R[-1]['keydest']=='-1' and R[-1]['p0s']==R[-1]['p1s']=='6'
 if i==3:assert R[-1]['keydest']=='2' and R[-1]['p0s']==R[-1]['p1s']=='6' and all(r['window']=='0' for r in R)
 if i in (1,6):assert R[-1]['keydest']=='3' and R[-1]['p0s']==R[-1]['p1s']=='6'
 log=P(f'events-{i}.txt').read_text();out[str(i)]['preemptions']=log.count('PREEMPT_BEFORE_GRIP');out[str(i)]['commitment_deferral']='DEFER_UNTIL_RELEASE' in log
 if i in (0,5):
  assert out[str(i)]['preemptions']==1 and out[str(i)]['commitment_deferral']
  assert out[str(i)]['first_grasp_cassette']<out[str(i)]['first_grasp_fragment']
  assert 'missed:' in log and out[str(i)]['first_gate_motion']>=1490
  r=R[out[str(i)]['first_gate_motion']];assert r['window']=='1' and r['keydest']=='2' and r['p0s']==r['p1s']=='6' and int(r['clear_streak'])>=45
 if i==1:
  assert out[str(i)]['preemptions']==0 and out[str(i)]['first_grasp_fragment']<out[str(i)]['first_grasp_cassette']
P('qualification.json').write_text(json.dumps(out,indent=2)+'\n')
print(json.dumps(out,indent=2))
