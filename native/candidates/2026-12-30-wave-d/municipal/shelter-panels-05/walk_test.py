"""Actual 381 pinned point-only anchors, no asset deployment and no per-stop raster inventory."""
import argparse,csv,json,math,time
from collections import Counter
from pathlib import Path
from display import Index,Pool,templates_dir,BASE

from hashlib import sha256
def main():
 p=argparse.ArgumentParser();p.add_argument('source',type=Path);p.add_argument('w04',type=Path);p.add_argument('out',type=Path);a=p.parse_args()
 start=time.monotonic();reg=templates_dir(a.w04)
 with (a.source/'data/hackney-stop-anchors.csv').open(newline='')as f:
  point={r['atco']:(int(r['easting_m']),int(r['northing_m']))for r in csv.DictReader(f)}
 assert len(point)==381
 excluded=sorted(set(point)-reg.hackney);assert excluded==['490003114S']
 allowed={s:xy for s,xy in point.items() if s in reg.hackney};assert len(allowed)==380
 assert all((reg.rows[s]['e'],reg.rows[s]['n'])==xy for s,xy in point.items()),'cross-snapshot BNG mismatch'
 idx=Index(a.source,point);cold=time.monotonic()-start
 asofs=(BASE,'2026-12-25T08:00:00Z','2026-12-28T08:00:00Z','2027-01-01T08:00:00Z')
 reports={}
 for at in asofs:
  p=Pool(reg,idx,dict.fromkeys(allowed,3))  # conservative maximum of actual source shelter slots.
  captures=[];statuses=Counter();number=0;groups=slots=builds=cache=0;l=[]
  for s,(e,n)in sorted(allowed.items()):
   t=time.perf_counter_ns();out,c=p.update(e,n,at);l.append((time.perf_counter_ns()-t)/1e6)
   assert s in out and out[s] is not None and len(out)<=8
   qty=sum(p.surface_cost[x]for x in out); assert qty<=16 and 0<=c<=4 and len(p.cache)<=64
   q=idx.query(s,at,90,6);statuses[q['status']]+=1; number+=q['event_count']
   groups=max(groups,len(out));slots=max(slots,qty);builds=max(builds,c);cache=max(cache,len(p.cache))
   assert 'Published' not in out[s][1] and 'PUBLISHED SCHEDULE · NOT LIVE' in out[s][1]
   captures.append([s,c,sorted(out),out[s][0],q['status'],q['event_count']])
  reports[at]={'positions_tested':len(allowed),'query_counts':dict(statuses),'total_returnable_events_before_limit':number,
      'max_active_groups':groups,'max_native_slots':slots,'max_builds_per_update':builds,'max_svg_cache_groups':cache,
      'deterministic_trace_sha256':sha256(json.dumps(captures,sort_keys=True,separators=(',',':')).encode()).hexdigest()}
  print(at,json.dumps(reports[at],sort_keys=True),f'P95-update-ms={sorted(l)[int(.95*len(l))]:.3f}',flush=True)
 a.out.write_text(json.dumps({'scope':'Actual source points, task-specific 3-surface budget; no validated world height/kerb/shelter placement','excluded_cross_registry_scope':excluded,'asof_cases':reports},sort_keys=True,indent=2)+'\n')
 print('cold_index_seconds',round(cold,3),'elapsed_seconds',round(time.monotonic()-start,3))
if __name__=='__main__':main()
