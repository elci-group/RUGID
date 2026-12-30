"""Separate route-arclength conflict from offset-aware straight-distance lower bound."""
import math,json
from collections import Counter
import speed_audit as a
def main():
 p=a.W1/'data';w=a.W2/'data';st={q['id']:q for q in a.rows(p/'stops.ndjson.gz')}
 old={q['pattern_id']:q for q in a.rows(p/'shape-joins.ndjson.gz')};new={q['pattern_id']:q for q in a.rows(w/'projection-shapes.ndjson.gz')}
 assert old.keys().isdisjoint(new);q=old|new;c=Counter();rows=[]
 for h in a.rows(a.D/'dispatch-holds.ndjson.gz'):
  sh=q[h['pattern']];i=h['leg_index'];x=st[h['from_stop_point']]['xy'];y=st[h['to_stop_point']]['xy'];dist=math.dist(x,y)
  # Use +1mm per offset for round-to-mm uncertainty. Triangle inequality:
  # distance between snapped points >= direct(stop points) - offset1 - offset2.
  off=(sh['offset_mm'][i]+sh['offset_mm'][i+1]+2)/1000.
  lb=max(0.,dist-off);t=h['drive_seconds'];mph=50 if h['status']=='HOLD_UNVERIFIED_HIGH_SPEED_GEOMETRY' else 70
  l=lb/t/.44704;b=dist/t/.44704
  if l>mph:cls='offset_aware_lower_bound_exceeds_threshold'
  elif b>mph:cls='source_stop_straight_exceeds_threshold_only'
  else:cls='route_arclength_only_exceeds_threshold'
  c[f'{mph}mph:{cls}']+=1;c[f'{mph}mph:{cls}:dated']+=h['date_mask'].bit_count()
  rows.append([h['operator'],h['journey_id'],h['pattern'],i,round(dist,6),round(off,6),round(lb,6),round(b,6),round(l,6),mph,cls])
 a.gzwrite('offset-bound-audit.ndjson.gz',rows)
 out={'counts':dict(c),'raw_source_offsets_plus_2mm_rounding_margin':True,'interpretation':'A lower bound above threshold survives the particular inferred centreline stop snap offsets; no statement about actual vehicle travel or perfect source accuracy.'}
 (a.D/'offset-bound-receipt.json').write_text(json.dumps(out,indent=2)+'\n');print(json.dumps(out,indent=2))
if __name__=='__main__':main()
