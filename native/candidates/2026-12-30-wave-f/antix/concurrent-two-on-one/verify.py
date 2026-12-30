import csv, json, pathlib, math
P=pathlib.Path(__file__).parent
tr={}; ev={}; se={}; summary={}
for i in range(7):
 d=P/f'q{i}'
 def load(f): return list(csv.DictReader(open(d/f)))
 r=tr[i]=load('trace.csv');e=ev[i]=load('events.csv');s=se[i]=load('senses.csv')
 # actual latency and state admission -- independently evaluate every logged contact witness
 def first_contact(prefix):
  run=0
  for a in r:
   qualifies=any(float(a[f'{prefix}{k}_N'])>=90 and int(a[f'{prefix}{k}_shoe'])>=3 for k in range(2))
   run=run+1 if qualifies else 0
   if run>=3:return int(a['tick'])
  return None
 def event(typ,src):return next((int(x['tick']) for x in e if x['event']==typ and int(x['source'])==src),None)
 l0,l1=event('plate_latched',1),event('plate_latched',2)
 if i&1 or i>=4:assert l0==first_contact('a')
 if i&2 or i>=4:assert l1==first_contact('b')
 if i in (0,2):assert l0 is None
 if i in (0,1,6):assert l1 is None
 # Only one poll per simulation tick; valid visual recognition demands >=5 first hits.
 assert len({a['tick'] for a in s})==len(s)
 assert all(int(a['lag'])>=0 and (int(a['observed'])<0 or int(a['hits'])>=5) for a in s)
 assert all(float(x['min_gap'])>0 and float(x['pair_gap'])>0 for x in r)
 assert all(a['forecast_exact']=='1' for a in r if a['forecast_checked']=='1')
 finish=event('completed',-1);assert finish==first_contact('goal')
 if i==4:assert finish is None and l0 is not None and l1 is not None
 else:assert finish is not None
 firstSeen=[next((int(a['tick'])for a in s if int(a['source'])==j and a['observed']=='1'),None)for j in range(2)]
 for l,v in zip((l0,l1),firstSeen):
  if v is not None:assert l is not None and v>=l
 # proof central action tracks real visual data, not hidden latch.
 summary[i]={'ticks':len(r),'finish_tick':finish,'latch_ticks':[l0,l1],'observed_ticks':firstSeen,'forecast_checks':sum(int(x['forecast_checked']) for x in r),'three_body_vertices':int(r[-1]['vertices']),'min_barrier_gap_m':min(float(x['min_gap'])for x in r),'min_agent_gap_m':min(float(x['pair_gap'])for x in r),'polls':[sum(int(a['source'])==j for a in s)for j in range(2)],'max_poll_delay_ticks':max(int(a['lag'])for a in s),'held_ticks':sum(int(a['held'])for a in r),'last_position':[float(r[-1]['rx']),float(r[-1]['rz'])]}
assert summary[3]['latch_ticks'][0]==summary[3]['latch_ticks'][1]
assert summary[3]['observed_ticks'][0]!=summary[3]['observed_ticks'][1]
assert tr[3]==tr[5] and se[3]==se[5] and sorted((r['tick'],r['event'],r['source'],r['route_length'])for r in ev[3])==sorted((r['tick'],r['event'],r['source'],r['route_length'])for r in ev[5])
assert [r['root_hash'] for r in tr[1]]==[r['root_hash'] for r in tr[6]]
assert summary[3]['finish_tick']>summary[0]['finish_tick']
# Both opposed differs from one, even though the opponent source state is independently simulated.
for i in (1,2):
 assert [r['root_hash']for r in tr[i]]!=[r['root_hash']for r in tr[3]]
summary['totals']={'three_body_ticks':sum(3*summary[i]['ticks']for i in range(7)),'emitted_vertices':sum(summary[i]['three_body_vertices']for i in range(7)),'forecast_matches':sum(summary[i]['forecast_checks']for i in range(7))}
(P/'qualification.json').write_text(json.dumps(summary,indent=2)+'\n')
print(json.dumps(summary,indent=2))
