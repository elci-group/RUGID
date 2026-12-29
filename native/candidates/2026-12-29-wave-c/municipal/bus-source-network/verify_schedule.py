"""Independently compare the three Luna audit samples and every packaged schedule record."""
from __future__ import annotations
from collections import Counter,defaultdict
from pathlib import Path
import argparse,json
from playback import D, SV, nd
def main():
 p=argparse.ArgumentParser(description=__doc__)
 p.add_argument('--independent',type=Path,required=True)
 a=p.parse_args();stats=Counter();groups=defaultdict(dict);maps=Counter()
 pp={x['id']:x for x in nd(D/'patterns.ndjson.gz') if x['type']==1}
 ss={x['pattern_id']:x for x in nd(D/'shape-joins.ndjson.gz')}
 for f in sorted(SV.glob('*.ndjson.gz')):
  stats['operator_files']+=1
  prev=-1
  for row in nd(f):
   op,id,pid,b,t,m,d,w,ready=row;assert f.name==op+'.ndjson.gz' and id>prev and 0<m<1<<31
   assert t>=0 and t<172800 and isinstance(ready,bool)
   q=pp[pid]; assert len(q['calls'])==len(w)==len(d)+1 and all(x>=0 for x in d+w)
   if ready:
    g=ss[pid]['stop_s_mm']
    assert all(x>0 and 0<g[i+1]-g[i]<=35000*x for i,x in enumerate(d))
   else:assert pid not in ss or any(x<=0 or ss[pid]['stop_s_mm'][i+1]-ss[pid]['stop_s_mm'][i]>35000*x for i,x in enumerate(d))
   stats['journey_templates']+=1;stats['dated_journeys']+=m.bit_count();stats['ordered_stop_times']+=len(w)
   if ready:stats['movement_templates']+=1;stats['movement_dated_journeys']+=m.bit_count()
   if m&128 and q['line'] in ('N55','55','106'):groups[(q['line'],op)][id]=row
   prev=id
 for name in ('n55','55','106'):
  r=json.loads((a.independent/('ibus_'+name+'_current.json')).read_text())
  assert r['calendar_day_focus']=='2026-12-29'
  rt=r['route']; archive_operator=r['schedule_file'].split('_')[1]; key=(rt['contract_line_no'],archive_operator);v=groups[key]
  assert {t['block']['operator_code'] for t in r['trips']}=={archive_operator}
  assert set(v)=={t['journey_id'] for t in r['trips']}
  for trip in r['trips']:
   _,_,pid,b,t,m,d,w,ready=v[trip['journey_id']]
   assert (pid,b,t)==(trip['pattern_id'],trip['block_id'],trip['start_seconds'])
   stops=pp[pid]['calls']; assert len(stops)==len(trip['stop_times'])
   at=t
   for i,(s,q) in enumerate(zip(trip['stop_times'],stops)):
    assert s['sequence_no']==q[0] and s['stop_in_pattern_id']==q[1] and s['stop_point_index']==q[2]
    assert s['arrival_seconds_after_service_date_midnight']==at
    assert s['departure_seconds_after_service_date_midnight']==at+w[i]
    if i<len(d):at+=w[i]+d[i]
    stats['independent_exact_stop_times']+=1
   stats['independent_exact_journeys']+=1;maps[key[0]]+=1
 out=dict(stats)|{'independent_exact_journeys_by_route':dict(maps),'status':'PASS'}
 (SV/'independent-schedule-proof.json').write_text(json.dumps(out,indent=2)+'\n');print(json.dumps(out,indent=2))
if __name__=='__main__':main()
