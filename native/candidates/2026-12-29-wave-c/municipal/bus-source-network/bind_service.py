"""Bind dated iBus operator timing records to exact stop-in-pattern identities."""
from __future__ import annotations
import argparse,gzip,json,math,sys,hashlib
from collections import Counter,defaultdict
from pathlib import Path
P=Path(__file__).resolve().parent;D=P/'data';O=P/'service';O.mkdir(exist_ok=True)
def nd(p):
 with gzip.open(p,'rt',encoding='utf8') as f:
  for l in f:yield json.loads(l)
def compact(rows):
 o={}
 for a,b in rows:
  if a in o:return None
  o[a]=b
 return o
def build_catalog():
 pp={p['id']:p for p in nd(D/'patterns.ndjson.gz') if p['type']==1}
 active={r['pattern_id']:r for r in nd(D/'shape-joins.ndjson.gz')}
 mt={}
 for id,p in pp.items():
  calls=[a[1] for a in p['calls']]
  mt[id]=(calls,list(zip(calls,calls[1:])))
 return pp,active,mt
def bind(pp,active,mt,archive,preview_dates):
 count=Counter();disabled=Counter();readiness=set();timed=set();samples=[]
 dest=O/archive.name
 with dest.open('wb') as out,gzip.GzipFile(fileobj=out,mode='wb',filename='',mtime=0,compresslevel=6) as z:
  for op,ji,pi,bi,t,daymask,ds,ws in nd(archive):
   count['read_journeys']+=1
   if pi not in pp:disabled['pattern_missing_or_nonpassenger']+=1;continue
   calls,pairs=mt[pi]
   assert len(ds)%3==0 and len(ws)%2==0 and daymask>0 and daymask<(1<<31)
   dr=compact((((ds[k],ds[k+1]),ds[k+2]) for k in range(0,len(ds),3)))
   if dr is None or len(dr)!=len(pairs) or any(k not in dr for k in pairs):
    disabled['drive_not_exact_pattern_adjacency']+=1;continue
   wait=compact(zip(ws[::2],ws[1::2]))
   if wait is None or set(wait).difference(calls):
    disabled['wait_not_exact_pattern_call']+=1;continue
   drive=[dr[k] for k in pairs];dwell=[wait.get(k,0) for k in calls]
   # Preserve all valid publisher schedules, even those with derived movement on HOLD.
   count['valid_timetable_journeys']+=1;timed.add(pi)
   count['valid_timetable_service_day_instances']+=int(daymask).bit_count()
   count['exact_passenger_stop_time_positions']+=len(calls)
   if t>=86400: count['overnight_start_journeys']+=1
   shape=active.get(pi)
   mov=False;reason='shape_held'
   if shape:
    sx=shape['stop_s_mm']
    # Simulation QA only, not an actual London legal speed limit.
    if any(sec<=0 or (b-a)>sec*35000 for a,b,sec in zip(sx,sx[1:],drive)):
     reason='nonpositive_or_qa_speed_hold'
    else:
     reason='admitted';mov=True;readiness.add(pi)
   count['movement_journeys' if mov else 'timed_only_journeys']+=1
   if mov:count['movement_service_day_instances']+=int(daymask).bit_count()
   else:disabled[reason]+=1
   z.write((json.dumps([op,ji,pi,bi,t,daymask,drive,dwell,mov],separators=(',',':'))+'\n').encode())
   if mov and pp[pi]['line'] in ('N55','55','106') and any(daymask&(1<<k) for k in preview_dates):
    samples.append([op,ji,pi,bi,t,daymask,drive,dwell,mov])
 return dict(count),dict(disabled),readiness,timed,samples
def main():
 q=argparse.ArgumentParser();q.add_argument('--only',nargs='*');a=q.parse_args()
 pp,active,mt=build_catalog()
 counters=Counter();holds=Counter();patterns=set();timed=set();samples=[];ops={}
 for f in sorted((P/'parse').glob('*.ndjson.gz')):
  if a.only and f.name.split('.')[0] not in a.only:continue
  c,h,p,q,sa=bind(pp,active,mt,f,[7,8]);counters.update(c);holds.update(h);patterns|=p;timed|=q;samples+=sa
  print(f.name,c,h,flush=True);ops[f.name.split('.')[0]]=c
 date_sets={'2026-12-29':7,'2026-12-30':8}
 seed=[]
 for line in ('55','N55','106'):
  for di in (1,2):
   sq=[x for x in samples if pp[x[2]]['line']==line and pp[x[2]]['direction']==di and x[5]&(1<<7) and (x[4]>=86400 if line=='N55' else x[4]>=9*3600)]
   if sq:
    # Prefer true full service over short working then earliest matching time for this demo.
    x=min(sq,key=lambda x:(-len(x[7]),x[4],x[0],x[1]))
    seed.append({'journey':x,'contract_line':line,'direction':di,'service_day':'2026-12-29','pattern':pp[x[2]],'shape_join':active[x[2]]})
 (O/'demo-journeys.json').write_text(json.dumps(seed,indent=2))
 out={'totals':dict(counters),'holds':dict(holds),'service_days':31,'operators_available':len(ops),'operator_counts':ops,'distinct_valid_timed_patterns':len(timed),'distinct_timed_lines':len({pp[k]['line'] for k in timed}),
 'distinct_movement_patterns':len(patterns),'distinct_movement_lines':len({pp[k]['line'] for k in patterns}),'demo_staged':[(x['contract_line'],x['direction'],x['journey'][1],x['journey'][4]) for x in seed]}
 (O/'service-receipt.json').write_text(json.dumps(out,indent=2));print(json.dumps(out,indent=2))
if __name__=='__main__':main()
