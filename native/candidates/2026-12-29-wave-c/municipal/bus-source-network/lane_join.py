"""Conservative geographic bus-priority corridor overlay; not map lane authorization."""
from __future__ import annotations
from collections import Counter,defaultdict
from pathlib import Path
import os
import numpy as np
import json,gzip,math
P=Path(__file__).resolve().parent
D=P/'data'
L=Path(os.environ.get('TEEF_TFL_LANE_REGISTER','/tmp/teef-london-bus-wave01-swarm/lane-lane/london-lanes.native-crs.json'))
def nd(path):
 with gzip.open(path,'rt') as f:
  for ln in f:yield json.loads(ln)
def segments(points):
 xy=np.array(points,dtype='float64')
 a=xy[:-1];v=np.diff(xy,axis=0);l=np.linalg.norm(v,axis=1)
 z=l>.01
 return a[z],v[z],l[z],np.r_[0.,l.cumsum()[:-1]][z]
def candidates(g,lane):
 a,v,L,ss=g
 geom=lane['geometry']['paths']
 if not len(a) or len(geom)!=1:return None
 aa,vv,ll,qq=segments(geom[0])
 if not len(aa) or not ll.sum()>=18:return None
 xy=np.array(geom[0])
 if not np.all(xy.max(axis=0)+8>=a.min(axis=0)) or not np.all(xy.min(axis=0)-8<=a.max(axis=0)):return None
 samples=[];tangents=[]
 for b,w,n in zip(aa,vv,ll):
  k=max(1,math.ceil(n/5.))
  samples.extend(b+w*(i+.5)/k for i in range(k));tangents.extend([w/n]*k)
 pts=np.array(samples);tan=np.array(tangents)
 diff=pts[:,None,:]-a[None,:,:]
 f=np.clip((diff*v).sum(axis=2)/(L*L),0.,1.)
 distance=np.linalg.norm(diff-f[:,:,None]*v,axis=2)
 rt=v/L[:,None]
 lane_dir=np.array(lane['direction_unit_vector_bng']);lane_dir=lane_dir/np.linalg.norm(lane_dir)
 align=np.abs(tan@rt.T)
 cv=rt@lane_dir
 eligible=(distance<=8)&(align>=.84)&(cv[None,:]>=.55)
 match=np.where(eligible,distance,np.inf).argmin(1)
 sel=np.any(eligible,axis=1)
 if sel.sum()<.90*len(sel):return None
 # All interior failures and ambiguous multiple encounters are HOLD.
 idx=np.flatnonzero(sel)
 if not np.all(sel[idx[0]:idx[-1]+1]):return None
 r=match[sel]; ii=np.flatnonzero(sel)
 s=ss[r]+f[ii,r]*L[r]
 ds=np.diff(s); delta=s[-1]-s[0]
 if abs(delta)<14 or abs(delta)>1.18*ll.sum() or (np.sign(delta)*ds<-.20).any():return None
 # A nearby second pass on the same GPS lane is unresolved, not selected by score.
 for row,k,w in zip(ii,r,s):
  alt=ss+f[row]*L
  if np.any(eligible[row] & (np.abs(alt-w)>25)):return None
 lo,hi=sorted([round(float(s[0])*1000),round(float(s[-1])*1000)])
 return {'lane':lane['id'],'road':lane['road_name'],'s0_mm':lo,'s1_mm':hi,'max_distance_mm':round(float(distance[ii,r].max())*1000),
    'coverage_ppm':round(float(sel.mean())*1000000),'min_direction_cos_milli':round(float(cv[r].min())*1000),
    'status':'SOURCE_PRIORITY_CORRIDOR_ONLY__NO_MAP_LANE_AUTHORIZATION'}
def main():
 d=json.loads(L.read_text());D.joinpath('lane-register.json.gz').write_bytes(gzip.compress(L.read_bytes(),compresslevel=9,mtime=0))
 ix=defaultdict(list);keys=set()
 for lane in d['features']:
  if lane['source_status']!='Live' or lane['carriageway_text']!='Nearside' or lane['bus_text_status']!='bus_named_in_source_vehicle_field':continue
  cal=lane['hours_parsed_conservatively']
  if any(cal[k]['status']!='parsed' for k in ('weekday','saturday','sunday')):continue
  if cal['event_days']['status']!='not_applicable':continue
  for line in lane['route_labels']:ix[line].append(lane)
  keys.add(lane['id'])
 pub={c:n for c,n,z in json.loads((D/'lines.json').read_text())}
 chosen={(q['line'],q['direction'],q['run']) for q in nd(D/'shape-joins.ndjson.gz')}
 out=[];hits=set();lines=set()
 for q in nd(D/'run-geometry.ndjson.gz'):
  k=(q['line'],q['direction'],q['run'])
  if k not in chosen:continue
  if not pub.get(q['line']):continue
  g=segments([p[:2] for p in q['points_bng_wgs84_u6']])
  for lane in ix[pub[q['line']]]:
   r=candidates(g,lane)
   if r:
    r.update(contract_line=q['line'],direction=q['direction'],run=q['run'],public_label=pub[q['line']])
    out.append(r);hits.add(r['lane']); lines.add(q['line'])
 out.sort(key=lambda r:(r['contract_line'],r['direction'],r['run'],r['s0_mm'],r['lane']))
 (D/'lane-joins.json.gz').write_bytes(gzip.compress(json.dumps(out,separators=(',',':')).encode(),mtime=0))
 proof={'source_lane_records':len(d['features']),'strict_eligible_lane_register_inputs':len(keys),'matched_lane_ids':len(hits),'matched_directed_intervals':len(out),'matched_source_lines':len(lines),
 'acknowledged_in_title_lane_edges':0,'n55_55_106': [x for x in out if x['contract_line'] in ('N55','55','106')]}
 (D/'lane-join-receipt.json').write_text(json.dumps(proof,indent=2));print(json.dumps(proof,indent=2))
if __name__=='__main__':main()
