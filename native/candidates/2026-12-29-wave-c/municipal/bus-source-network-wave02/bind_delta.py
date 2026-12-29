"""Resolve prior timed-only records onto newly proven single-run projections; preserve originals."""
from pathlib import Path
from collections import Counter,defaultdict
from datetime import date
import sys,os,gzip,json,math,hashlib
P=Path(__file__).resolve().parent;W=Path(os.environ.get('TEEF_WAVE01_ROOT','/tmp/teef-london-bus-wave01-swarm/root')).resolve()
sys.path.insert(0,str(W))
import playback,numpy
import lane_join as lj
from playback import nd,readgz,Trip
D=W/'data';O=P/'data';SV=W/'service'
def wr(fn,rows):
 with (O/fn).open('wb') as raw,gzip.GzipFile(fileobj=raw,mode='wb',filename='',mtime=0) as z:
  for q in rows:z.write((json.dumps(q,separators=(',',':'))+'\n').encode())
def main():
 new={q['pattern_id']:q for q in nd(O/'projection-shapes.ndjson.gz')};old={q['pattern_id']:q for q in nd(D/'shape-joins.ndjson.gz')}
 assert len(new)==48 and not set(new).intersection(old)
 pat={q['id']:q for q in nd(D/'patterns.ndjson.gz') if q['id'] in new}
 keys={(q['line'],q['direction'],q['run']) for q in new.values()}
 prior={(q['line'],q['direction'],q['run']) for q in old.values()}
 runs={(q['line'],q['direction'],q['run']):q for q in nd(D/'run-geometry.ndjson.gz') if (q['line'],q['direction'],q['run']) in keys}
 labels={c:l for c,l,_ in json.loads((D/'lines.json').read_text())}
 lanes=readgz(D/'lane-register.json.gz');ix=defaultdict(list)
 for lane in lanes['features']:
  h=lane['hours_parsed_conservatively']
  if lane['source_status']=='Live' and lane['carriageway_text']=='Nearside' and lane['bus_text_status']=='bus_named_in_source_vehicle_field' and all(h[k]['status']=='parsed' for k in ('weekday','saturday','sunday')) and h['event_days']['status']=='not_applicable':
   for label in lane['route_labels']:ix[label].append(lane)
 prior_lanes=readgz(D/'lane-joins.json.gz');new_lanes=[]
 for k in sorted(keys-prior):
  q=runs[k];g=lj.segments([a[:2] for a in q['points_bng_wgs84_u6']]);label=labels[q['line']]
  for lane in ix[label]:
   j=lj.candidates(g,lane)
   if j:
    j.update(contract_line=q['line'],direction=q['direction'],run=q['run'],public_label=label)
    new_lanes.append(j)
 all_lanes=prior_lanes+new_lanes
 O.joinpath('new-lane-joins.json.gz').write_bytes(gzip.compress(json.dumps(new_lanes,separators=(',',':')).encode(),mtime=0))
 out=[];c=Counter();held=[];admitted_pat=set();samples={};vmax=0.;svc_max=0.;speeds=Counter()
 input_hash={}
 for f in sorted(SV.glob('*.ndjson.gz')):
  input_hash[f.name]=hashlib.sha256(f.read_bytes()).hexdigest()
  for j in nd(f):
   if j[2] not in new:continue
   assert not j[-1]
   id=j[2];arc=new[id]['stop_s_mm'];drive=j[6]
   assert len(drive)==len(arc)-1 and 0<j[5]<1<<31
   c['newly_resolved_timed_templates']+=1;c['newly_resolved_dated_trips']+=j[5].bit_count()
   if any(t<=0 for t in drive):
    held.append([j[0],j[1],id,'nonpositive_drive']);c['held_nonpositive']+=1;continue
   sp=max((b-a)/1000/t for a,b,t in zip(arc,arc[1:],drive));vmax=max(vmax,sp)
   if sp>35:
    held.append([j[0],j[1],id,'legacy_speed_sanity_hold']);c['held_legacy_speed_sanity']+=1;continue
   c['new_movement_templates']+=1;c['new_movement_date_instances']+=j[5].bit_count();admitted_pat.add(id);svc_max=max(svc_max,sp)
   # Additional report, not statutory speed thresholds. No speed limit data found for actual route edge.
   for mph in (20,30,40,50):
    if sp>mph*0.44704:speeds['max_mean_above_'+str(mph)+'mph']+=1
   out.append(j[:8]+[True])
   if j[5]&128 and pat[id]['line'] not in samples and j[4]>=7*3600:
    k=pat[id]['line'];samples[k]=j[:8]+[True]
 wr('new-movement-service.ndjson.gz',out);wr('new-timing-only-reasons.ndjson.gz',held)
 demo=[];checks=Counter();proof=[]
 for line,j in sorted(samples.items())[:5]:
  q=new[j[2]];p=pat[j[2]];k=(q['line'],q['direction'],q['run'])
  e={'journey':j,'service_day':'2026-12-29','contract_line':q['line'],'direction':q['direction'],'pattern':p,'shape_join':q}
  lanes0=[ln for ln in all_lanes if (ln['contract_line'],ln['direction'],ln['run'])==k]
  t=Trip.build(e,runs[k],lanes0,{ln['id']:ln for ln in lanes['features']})
  last=-1
  for a,b,s in zip(t.arr,t.dep,q['stop_s_mm']):
   assert t.query(a)['phase']=='stop_call' and t.query(b)['phase']=='stop_call'
   assert t.query(a)['trace_s_mm']==t.query(b)['trace_s_mm']==s;checks['stop_arrival_departure_assertions']+=2
  for sec in range(t.arr[0],t.dep[-1]+1):
   r=t.query(sec);assert r==t.query(sec) and r['trace_s_mm']>=last and r['chosen_map_lane'] is None
   checks['exact_repeat_seconds']+=1;last=r['trace_s_mm']
  demo.append(e);proof.append({'line':line,'run':q['run'],'journey':t.id,'calls':len(t.arr),'start':t.query(t.arr[0])['source_clock'],'end':t.query(t.dep[-1])['source_clock']})
 (O/'demo-journeys.json').write_text(json.dumps(demo,indent=2))
 receipt={'counts':dict(c),'old_service_files_sha256':input_hash,'new_movement_patterns':len(admitted_pat),'new_movement_contract_lines':len({pat[i]['line'] for i in admitted_pat}),
  'movement_contract_lines_not_in_prior_shapes':sorted({pat[i]['line'] for i in admitted_pat}-{p['line'] for p in old.values()}),
  'largest_new_candidate_leg_average_m_s':vmax,'largest_new_admitted_leg_average_m_s':svc_max,
  'speed_diagnostic_not_legal_limits':dict(speeds),'new_lane_intervals':len(new_lanes),'new_lane_unique_ids':len({r['lane'] for r in new_lanes}),
  'lane_ids_not_in_prior_join':len({r['lane'] for r in new_lanes}-{r['lane'] for r in prior_lanes}),
  'new_lanes_combined_source_interval_count':len(all_lanes),'engine_lane_edges_authorized':0,
  'demo_replays':proof,'checks':dict(checks)}
 (O/'delta-receipt.json').write_text(json.dumps(receipt,indent=2));print(json.dumps(receipt,indent=2))
if __name__=='__main__':main()
