import csv,collections,hashlib,json,re
from pathlib import Path
import numpy as np
D=Path(__file__).resolve().parent
rows=list(csv.DictReader(open(D/'trace.csv')));assert len(rows)==24000
rs=collections.defaultdict(list)
for r in rows:rs[(int(r['actor']),int(r['fixture']))].append(r)
assert len(rs)==40 and all(len(r)==600 for r in rs.values())
results=collections.defaultdict(list)
for line in (D/'results.log').read_text().splitlines():
 z=line.split();d={z[i]:float(z[i+1]) for i in range(2,len(z),2)}
 results[int(z[1])].append(d)
out={'scope':'ordinary art locomotion only, fixed-step fitted source limb geometry, not physical force dynamics or production game test','headless_ticks':len(rows),'replayed_tick_count':len(rows),'ordinary_fixture_count':len(rs),'profiles':10,'fixtures':{}}
for fix in range(4):
 distances=[];steps=[];max_root=0;support=0;max_accel=0;max_stop_drift=0
 for (actor,f),rr in rs.items():
  if f!=fix:continue
  assert rr[-1]['left_planted']==rr[-1]['right_planted']=='1'
  p=np.asarray([[float(x['root_x']),float(x['root_z'])] for x in rr]);distances.append(float(np.linalg.norm(p[-1])));steps.append(int(rr[-1]['steps']))
  vel=np.diff(p,axis=0)*60;acc=np.diff(vel,axis=0)*60;max_accel=max(max_accel,float(np.max(np.linalg.norm(acc,axis=1))))
  max_stop_drift=max(max_stop_drift,float(np.max(np.linalg.norm(p[550:]-p[550],axis=1))))
  support+=sum(1 for x in rr if x['left_planted']=='1' and x['right_planted']=='1')
  if fix==3:max_root=max(max_root,p[:,1].max())
 assert max_accel<=2.80001 and max_stop_drift<1e-10
 if fix==3:assert max_root<=1.18 and min(steps)>=3
 else:assert min(distances)>4.8 and min(steps)>=16
 rr=results[fix]
 out['fixtures'][['flat walk','turn','rolling slope','blocked ordinary step'][fix]]={'distance_range_m':[min(distances),max(distances)],'completed_step_range':[min(steps),max(steps)],'max_observed_root_accel_m_s2':max_accel,'max_stop_drift_after_9.17s_m':max_stop_drift,'double_support_ticks':support,'stance_anchor_checks':int(sum(x['stanceChecks'] for x in rr)),'max_stance_anchor_slip_m':max(x['slip'] for x in rr),'min_target_sole_clearance_m':min(x['minClear'] for x in rr),'max_reach_excess_m':max(x['maxReachError'] for x in rr),'max_pelvis_per_tick_m':max(x['maxPelvisStep'] for x in rr),'obstructed_root_clearance_m':1.35-max_root if fix==3 else None}
assert all(x['max_stance_anchor_slip_m']==0 for x in out['fixtures'].values())
native=(D/'native-proof.log').read_text();line=next(x for x in native.splitlines() if x.startswith('Native IK checks'));m=re.search(r'checks (\d+) max residual m ([\d.e+-]+) controlled comparison stance checks (\d+) new max m ([\d.e+-]+) old max m ([\d.e+-]+) new total m ([\d.e+-]+) old total m ([\d.e+-]+)',line);assert m
out['native']=dict(zip(('ik_checks','max_ik_residual_m','controlled_stance_pairs','max_new_ankle_slip_m','max_old_raw_fixture_ankle_slip_m','sum_new_ankle_slip_m','sum_old_raw_fixture_ankle_slip_m'),[int(m[1]),float(m[2]),int(m[3]),float(m[4]),float(m[5]),float(m[6]),float(m[7])]))
assert (D/'trace.csv').read_bytes()==(D/'trace-ubsan.csv').read_bytes()
out['ubsan_exact']=True
(D/'SUMMARY.json').write_text(json.dumps(out,indent=2));print(json.dumps(out,indent=2))
