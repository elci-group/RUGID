"""Verify Wave02 append-only delta against exact Wave01 normalized source, no writes."""
from pathlib import Path
import os,gzip,json,hashlib,math
from collections import Counter
P=Path(__file__).resolve().parent;W=Path(os.environ.get('TEEF_WAVE01_ROOT','/tmp/teef-london-bus-wave01-swarm/root')).resolve()
D=P/'data';OLD=W/'data'
def read(p):
 with gzip.open(p,'rt') as f:
  for x in f:yield json.loads(x)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
 r=json.loads((D/'delta-receipt.json').read_text());rez=json.loads((D/'projection-receipt.json').read_text())
 assert sha(OLD/'shape-joins.ndjson.gz')==rez['source_old_joins_sha256']
 old={x['pattern_id']:x for x in read(OLD/'shape-joins.ndjson.gz')};new={x['pattern_id']:x for x in read(D/'projection-shapes.ndjson.gz')}
 held={q[0] for q in read(D/'projection-holds.ndjson.gz')}
 base_holds={q[0] for q in read(OLD/'shape-holds.ndjson.gz')}
 assert len(old)==1079 and len(new)==48 and len(held)==1836 and set(old).isdisjoint(new) and held.isdisjoint(new) and set(new)|held==base_holds
 assert 6830 in held
 delta={(j[0],j[1]):j for j in read(D/'new-movement-service.ndjson.gz')}
 assert len(delta)==7071
 matched=set();c=Counter();ps=set()
 for f in sorted((W/'service').glob('*.ndjson.gz')):
  assert sha(f)==r['old_service_files_sha256'][f.name]
  for j in read(f):
   k=(j[0],j[1])
   if j[2] not in new: continue
   assert not j[-1]
   c['source_timed_templates']+=1;c['source_timed_date_instances']+=j[5].bit_count()
   arcs=new[j[2]]['stop_s_mm']
   eligible=all(t>0 and 0<(b-a)<=t*35000 for a,b,t in zip(arcs,arcs[1:],j[6]))
   if eligible:
    assert delta[k][:8]==j[:8] and delta[k][-1] is True;matched.add(k);ps.add(j[2])
    c['new_movement_templates']+=1;c['new_movement_dated_instances']+=j[5].bit_count()
   else: assert k not in delta;c['speed_hold']+=1
 assert matched==set(delta) and len(ps)==45
 old_lane=json.loads(gzip.decompress((OLD/'lane-joins.json.gz').read_bytes()));nl=json.loads(gzip.decompress((D/'new-lane-joins.json.gz').read_bytes()))
 def key(q):return q['contract_line'],q['direction'],q['run'],q['lane'],q['s0_mm'],q['s1_mm']
 assert len({key(q) for q in old_lane})==len(old_lane)
 assert len({key(q) for q in nl})==len(nl)==81 and {key(q) for q in old_lane}.isdisjoint({key(q) for q in nl})
 assert len({q['lane'] for q in old_lane+nl})==753
 assert all(q['coverage_ppm']>=900000 and q['max_distance_mm']<=8000 and q['min_direction_cos_milli']>=550 for q in nl)
 print(json.dumps(dict(c)|{'prior_shapes_unchanged':len(old),'new_shapes':len(new),'remaining_held':len(held),'new_lane_intervals':len(nl),'matched_public_lane_ids':753},indent=2))
if __name__=='__main__':main()
