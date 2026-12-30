import csv, json
from pathlib import Path as P
from hashlib import sha256
def rows(path):return list(csv.DictReader(open(path)))
def H(path):return sha256(P(path).read_bytes()).hexdigest()
expected='00f2ade04a87776e3356246d56a9ae7e61c54c31eb490083ccf625dfc02e6aa7'
assert H('legacy/trace-0.csv')==expected
A=rows('active/trace-0.csv');B=rows('legacy/trace-0.csv');C=rows('occluded/trace-0.csv')
assert len(A)==len(B)==len(C)==1645
# Positions, state, body contact, gate, clock and progress:
physical=[k for k in A[0] if k in ['tick','active','phase','aborting','aligning','token','keydest','integrity','aux','window','gate','clear_streak','contact','gapL','gapR'] or k.startswith(('p0','p1','ks','kx','ky','kz'))]
assert all(all(a[k]==b[k]==c[k] for k in physical)for a,b,c in zip(A,B,C))
assert H('active/trace-0.csv')==H('reordered/trace-5.csv')
assert H('active/awareness.csv')==H('reordered/awareness.csv')
assert H('occluded/awareness.csv')==H('policy-check/awareness.csv')
counts={};source3={}
for d in ('active','reordered','occluded','policy-check'):
 R=rows(d+'/awareness.csv');polls={};ages={};events=0;heads=set();focus=set();tracked={}
 for r in R:
  t,i=int(r['tick']),int(r['id']);polls[t]=polls.get(t,0)+int(r['rechecked']);events+=int(r['event']);heads.add(tuple(r[k] for k in ['head_x','head_y','head_z']));focus.add(int(r['focus']))
  if r['known']=='1':assert 0<=int(r['age'])<180 and 0<float(r['confidence'])<=1
  else:assert r['severity']==r['magnitude']=='-1' and r['confidence']=='0'
  tracked.setdefault(i,[]).append(r)
 assert max(polls.values())<=2
 perSource={}
 for i,rr in tracked.items():
  checks=[int(r['tick'])for r in rr if r['rechecked']=='1'];gaps=[b-a for a,b in zip(checks,checks[1:])]
  assert max(gaps or [0])<=123
  perSource[i]={'checks':len(checks),'max_gap':max(gaps or [0]),'successful':int(rr[-1]['successes']),'misses':int(rr[-1]['misses'])}
 counts[d]={'total_observation_calls':sum(polls.values()),'world_ticks':len(A),'max_calls_per_tick':max(polls.values()),'event_checks':events,'unique_actual_head_points':len(heads),'reaction_focus_ids':sorted(focus),'sources':perSource}
 if d=='occluded':
  rr={int(r['tick']):r for r in tracked[3]};first_unknown=next(t for t in range(300,650)if rr[t]['known']=='0')
  assert rr[first_unknown-1]['known']=='1' and rr[first_unknown]['age']=='180'
  assert rr[650]['known']=='1' and rr[650]['rechecked']=='1'
  assert any(rr[t]['known']=='1' and rr[t]['occluded']=='1' for t in range(300,first_unknown))
  assert all(rr[t]['known']=='0' for t in range(first_unknown,650))
  assert all(float(C[t]['r2'])==-1 for t in range(first_unknown,650))
  source3={'mask_begin':300,'expiry':first_unknown,'first_reacquired':650}
# Old adapter creates one source packet set per visible source each tick. Count
# source sets, not channels; new calls are actual query callbacks.
legacy_queries=sum(1+int(t>=36)+int(t>=1100)+2*int(t>=119)+int(B[t]['window']=='1') for t in range(len(B)))
assert counts['active']['total_observation_calls']<legacy_queries
stats={'legacy_prior_sha256':expected,'optout_exact':True,'physical_columns_exact_normal_and_masked':physical,'legacy_eager_source_sets':legacy_queries,'native':counts,'masked_field':source3}
P('native-qualification.json').write_text(json.dumps(stats,indent=2)+'\n')
print(json.dumps(stats,indent=2))
