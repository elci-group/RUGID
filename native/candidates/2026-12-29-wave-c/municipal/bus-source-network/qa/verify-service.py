import json,gzip,sys,math,collections,itertools,hashlib
from pathlib import Path
D=Path(sys.argv[1] if len(sys.argv)>1 else '../root').resolve();A=D/'data';S=D/'service';P=D/'parse'
def rows(path):
 with gzip.open(path,'rt',encoding='utf8') as z:
  for ln in z:yield json.loads(ln)
pt={r['id']:r for r in rows(A/'patterns.ndjson.gz') if r['type']==1}
sh={r['pattern_id']:r for r in rows(A/'shape-joins.ndjson.gz')}
# Confirm every accepted arclength increases and stays in original run.
for p,v in sh.items():
 s=v['stop_s_mm'];assert len(s)>=2 and all(a<b for a,b in zip(s,s[1:])),p
 assert min(s)>=0 and max(s)<=v['run_length_mm']
c=collections.Counter();keys=set();timed=set();moving=set();maxspeed=0;overnight=0
for sv in sorted(S.glob('*.ndjson.gz')):
 pr=P/sv.name;assert pr.is_file()
 for source,final in itertools.zip_longest(rows(pr),rows(sv)):
  assert source is not None and final is not None
  op,ji,pi,bi,start,mask,drive,wait=source
  assert [op,ji,pi,bi,start,mask]==final[:6]
  assert (op,ji) not in keys;keys.add((op,ji));assert 0<mask<1<<31
  p=pt[pi];calls=[r[1] for r in p['calls']]
  dd={(drive[i],drive[i+1]):drive[i+2] for i in range(0,len(drive),3)};ww={wait[i]:wait[i+1] for i in range(0,len(wait),2)}
  assert len(dd)*3==len(drive) and len(ww)*2==len(wait)
  times=[dd[(a,b)] for a,b in zip(calls,calls[1:])];dwell=[ww.get(a,0) for a in calls]
  assert len(times)==len(calls)-1 and times==final[6] and dwell==final[7]
  assert all(t>=0 for t in times+dwell)
  c['timetable_rows']+=1;c['dated_instances']+=mask.bit_count();c['call_time_positions']+=len(calls);timed.add(pi)
  if final[8]:
   q=sh[pi];sx=q['stop_s_mm'];assert len(sx)==len(calls)
   assert all(t>0 and 0<b-a<=t*35000 for a,b,t in zip(sx,sx[1:],times))
   speed=max((b-a)/t for a,b,t in zip(sx,sx[1:],times));maxspeed=max(maxspeed,speed)
   c['movement_rows']+=1;c['movement_dated_instances']+=mask.bit_count();moving.add(pi)
  else:c['timed_only']+=1
  if start>=86400:overnight+=1
assert c['timetable_rows']==451311 and c['dated_instances']==2594080 and c['movement_rows']==159387 and c['movement_dated_instances']==879528
assert len(timed)==2933 and len(moving)==1026
j={'actual_operator_normalized_rows':dict(c),'operators':len(list(S.glob('*.ndjson.gz'))),'productive_timed_patterns':len(timed),'movement_patterns':len(moving),'timed_contract_lines':len({pt[v]['line'] for v in timed}),'movement_contract_lines':len({pt[v]['line'] for v in moving}),'overnight_rows':overnight,'strict_geometry_stop_order_checks':len(sh),'max_movement_leg_speed_mm_per_s_QA_not_limits':maxspeed,'scope':'Independent normalized parse to service data identity, exact stop adjacency, all date masks and movement guard; not independent reparse of every original XML calendar row or live validation. Original selected sample routes source timing independently cross-checked by Luna.'}
Path('parent-service-qa.json').write_text(json.dumps(j,indent=2));print(json.dumps(j,indent=2))
