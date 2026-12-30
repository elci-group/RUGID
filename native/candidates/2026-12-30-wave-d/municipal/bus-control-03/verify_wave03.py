"""Verify exact source pins, deny overlay keys and independent mathematical gate."""
from collections import Counter
import json
import speed_audit as a
def main():
 d=a.D;w1,w2=a.W1,a.W2
 rec=json.loads((d/'speed-audit-receipt.json').read_text())
 for pin in rec['source_pin']:
  if pin['name']=='wave01 shape-joins':f=w1/'data/shape-joins.ndjson.gz'
  elif pin['name']=='wave02 projection-shapes':f=w2/'data/projection-shapes.ndjson.gz'
  elif pin['source_wave']==1:f=w1/'service'/pin['name']
  else:f=w2/'data'/pin['name']
  assert a.digest(f)==pin['sha256']
 old={x['pattern_id']:x for x in a.rows(w1/'data/shape-joins.ndjson.gz')};new={x['pattern_id']:x for x in a.rows(w2/'data/projection-shapes.ndjson.gz')};assert old.keys().isdisjoint(new);shape=old|new
 held={(x['operator'],x['journey_id']):x for x in a.rows(d/'dispatch-holds.ndjson.gz')};seen=set();c=Counter();keys=set()
 for f in sorted((w1/'service').glob('*.ndjson.gz'))+[w2/'data/new-movement-service.ndjson.gz']:
  for j in a.rows(f):
   if not j[-1]:continue
   k=(j[0],j[1]);assert k not in keys;keys.add(k)
   s=shape[j[2]]['stop_s_mm'];dist=[y-x for x,y in zip(s,s[1:])]
   high=[i for i,(x,t) in enumerate(zip(dist,j[6])) if x*100>50*44704*t]
   c['movement_templates']+=1;c['dated_instances']+=j[5].bit_count()
   if high:
    h=held[k];i=h['leg_index'];assert i in high and h['distance_mm']==dist[i] and h['drive_seconds']==j[6][i]
    assert h['pattern']==j[2] and h['date_mask']==j[5];seen.add(k)
    is70=any(dist[i]*100>70*44704*j[6][i] for i in high)
    assert h['status']==('HOLD_ABSOLUTE_70MPH_CONTRADICTION' if is70 else 'HOLD_UNVERIFIED_HIGH_SPEED_GEOMETRY')
    c['held_templates']+=1;c['held_dated_instances']+=j[5].bit_count()
   else:assert k not in held
 assert seen==set(held) and c=={'movement_templates':166458,'dated_instances':921812,'held_templates':2180,'held_dated_instances':13556}
 print(json.dumps(dict(c)|{'status':'PASS'},indent=2))
if __name__=='__main__':main()
