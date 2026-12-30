import csv, json, hashlib, statistics
from pathlib import Path
P=Path(__file__).resolve().parent
releases=[.55,1.95,3.45,4.9];periods=[85,97,89,103];offsets=[11,31,61,19]
out=[]
for mode in range(4):
 p=P/f'r{mode}';rows=list(csv.DictReader(open(p/'trace.csv')));ev=list(csv.DictReader(open(p/'events.csv')))
 ints=['tick','released','cleared','attempts','miss','deny','active','gesture','result','forecast_hash','actual_hash','foot_support']
 for r in rows:
  for k in ints:r[k]=int(r[k])
  for k in ['x','y','z','speed','mesh_gap']:r[k]=float(r[k])
 prev={'cleared':0,'released':0,'attempts':0,'miss':0,'deny':0,'active':0}
 started=[];res=[];earliest=-1;active=0;moving=0;max_height=0
 for t,r in enumerate(rows):
  assert r['tick']==t and r['foot_support']==1 and r['mesh_gap']>0
  assert r['released']==max(prev['released'],sum(r['z']>=z for z in releases))
  assert r['cleared']<=r['released'] and r['released']<=4
  new=r['attempts']-prev['attempts'];assert new in (0,1)
  if new:
   assert prev['cleared']<prev['released'] and prev['active']==0
   started.append(t)
  if r['active'] or r['result']:
   active+=1;moving+=r['speed']>.2
  outcome=r['result']
  assert r['cleared']-prev['cleared']==int(outcome==1) and r['miss']-prev['miss']==int(outcome==2) and r['deny']-prev['deny']==int(outcome==3)
  if outcome:
   i=prev['cleared'];phase=(t+offsets[i])%periods[i]
   assert r['gesture']>=30 and r['active']==0 and (outcome==3 or (outcome==1)==(phase<40))
   if outcome==3: assert mode==3 and r['attempts']==1
   if mode!=2:
    e=ev[r['attempts']-1];assert int(e['target'])==i and int(e['start_tick'])==started[-1] and int(e['review_tick'])+int(e['offset'])==t
    assert int(e['fail_hash'] if outcome==3 else e['accept_hash'])==r['forecast_hash']==r['actual_hash']
   res.append({'tick':t,'token':i,'outcome':outcome,'phase':phase,'start':started[-1]})
  if earliest<0 and ((r['x'])**2+(r['z']-6.2)**2)**.5<.15:earliest=t
  prev=r
 final=rows[-1];complete=final['cleared']==4 and (final['x']**2+(final['z']-6.2)**2)**.5<.15
 assert complete==(mode!=2)
 assert final['attempts']==final['cleared']+final['miss']+final['deny']+bool(final['active'])
 out.append(dict(mode=mode,complete=complete,ticks=len(rows),seconds=len(rows)/60,first_finish_zone_tick=earliest,cleared=final['cleared'],misses=final['miss'],denied=final['deny'],attempts=final['attempts'],active_ticks=active,moving_active_ticks=moving,mesh_gap_min=min(r['mesh_gap']for r in rows),max_speed=max(r['speed']for r in rows),events=res,trace_sha256=hashlib.sha256((p/'trace.csv').read_bytes()).hexdigest()))
assert out[0]['ticks']<out[1]['ticks'] and out[0]['misses']==0 and out[3]['denied']==1
q={'cases':out,'total_native_ticks':sum(x['ticks'] for x in out),'time_saving_pct':100*(out[1]['ticks']-out[0]['ticks'])/out[1]['ticks'],'scope':'fictional timed digital tokens, ordinary native traversal, no firearms, no targeting/ballistics/tactics, no real human sprint or global optimality'}
(P/'qualification.json').write_text(json.dumps(q,indent=2));print(json.dumps(q,indent=2))
