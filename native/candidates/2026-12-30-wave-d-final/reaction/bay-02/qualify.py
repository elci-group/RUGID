from pathlib import Path as P
import csv, json, hashlib, math, re
def H(x):return hashlib.sha256(P(x).read_bytes()).hexdigest()
def cap(k):return list(csv.DictReader(open(f'trace-{k}.csv')))
def vec(r,i):return tuple(float(r[k+str(i)]) for k in 'xyz')
out={}
for mode in range(6):
 rows=cap(mode);assert [int(r['tick']) for r in rows]==list(range(len(rows)))
 for i in range(2):
  col='stage'+str(i);xyz=[vec(r,i) for r in rows]
  v=[int(r[col]) for r in rows];assert all(b>=a for a,b in zip(v,v[1:]));start=v.index(1);land=v.index(2)
  # Independent finite differences: pure-gravity samples after release; collision rebounds exempt.
  acc=[float((xyz[t+1][1]-2*xyz[t][1]+xyz[t-1][1])*3600) for t in range(start+2,start+15)]
  assert max(abs(x+9.81) for x in acc)<.006
  physical=[r for r in rows if r[col]=='3'];release=next((j for j,q in enumerate(v) if q==4),None)
  if mode in (2,5):assert not physical and release is None
  else:
   assert physical and release and v[-1]==6
   assert all(r['contact']=='1' and max(abs(float(r[k])) for k in ['gapL','gapR'])<.004 for r in physical)
   clamp=[j for j,q in enumerate(v) if q==3];maxStep=max(math.dist(xyz[j],xyz[j-1])for j in clamp)
   assert maxStep<.007 and max(xyz[j][1] for j in clamp)-xyz[land][1]>.14
   assert all(xyz[j][2]<=xyz[j+1][2]+1e-6 for j in range(release,v.index(6)-1))
  out.setdefault(str(mode),{'pieces':[]})['pieces'].append({'piece':i,'fall_tick':start,'settled_tick':land,'gravity_fit_range_m_s2':[min(acc),max(acc)],'clamped_ticks':len(physical),'release_tick':release,'final_state':v[-1]})
 opened=next((i for i,r in enumerate(rows) if float(r['gate'])>0),None)
 assert (opened is not None)==(mode in (0,1,4))
 if opened is not None:assert opened>=1110 and rows[opened]['stage0']==rows[opened]['stage1']=='6' and int(rows[opened]['safe_streak'])>=45
 out[str(mode)].update({'first_gate_motion':opened,'ticks':len(rows),'sha256':H(f'trace-{mode}.csv')})
assert H('trace-0.csv')==H('trace-4.csv')
assert float(cap(0)[-1]['x0'])*float(cap(1)[-1]['x0'])<0
assert all(r['emergency']=='-1' for r in cap(5))
P('qualification.json').write_text(json.dumps(out,indent=2)+'\n')
