import sys,json,datetime,collections,pathlib
sys.path.insert(0,'/tmp/municipal-wave05')
from dated import Index
P=pathlib.Path(__file__).parent;rr=json.loads((P/'stop-height-context.json').read_text());ids={x['atco']for x in rr}
index=Index('/tmp/teef-london-bus-wave01-swarm/root',ids)
# All exact indexed template departures within UTC calendar day, including previous service day spill.
out={}
for s in sorted(ids):
 events=collections.Counter()
 for hour in range(24):
  t=f'2026-12-30T{hour:02d}:00:00Z';r=index.query(s,t,60,1);events['total']+=r['event_count']
  if r['event_count']:events['hours_with_service']+=1
 # Cross-validate with exact service-day masks and offset math independent of query implementation.
 direct=collections.Counter()
 for v in index.by[s]:
  for i in [6,7,8]: # 28,29,30 Dec
   if v.mask&(1<<i) and (8-i)*86400<=v.depart<(9-i)*86400:direct[v.call.public]+=1
 assert sum(direct.values())==events['total']
 out[s]={'published_nonterminal_departures_2026_12_30':events['total'],'hours_with_events':events['hours_with_service'],'route_counts':dict(sorted(direct.items()))}
print(json.dumps(out,indent=2));(P/'scheduled-activity.json').write_text(json.dumps(out,indent=2)+'\n')
