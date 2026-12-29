"""Alternate stricter continuous polyline snap qualification for previously held single-run patterns.
No nearest candidate selection across different passages or branch runs."""
import sys,os
from pathlib import Path
from collections import Counter,defaultdict
import json,math,gzip,hashlib
import numpy as np
P=Path(__file__).resolve().parent; W=Path(os.environ.get('TEEF_WAVE01_ROOT','/tmp/teef-london-bus-wave01-swarm/root')).resolve()
sys.path.insert(0,str(W))
import network as n
import stitch as s
D=W/'data';O=P/'data'
def local_candidates(shape,point,dmax=23.):
 a,v,L,ss,_=shape;p=np.array(point['xy'],dtype='float64')
 t=((p-a)*v).sum(axis=1)/(L*L)
 f=np.clip(t,0.,1.);dist=np.linalg.norm(p-a-f[:,None]*v,axis=1)
 hd=point['heading']
 if hd is not None and 0<=hd<360:
  ang=np.radians(hd);u=np.array([np.sin(ang),np.cos(ang)]);cos=v@u/L
 else:cos=np.ones(len(L))
 good=(dist<=dmax)&(cos>=.34)
 out=[];reasons=Counter()
 for i in np.flatnonzero(good):
  x=a[i]+f[i]*v[i]
  # A constrained endpoint can be a true local minimum only if no
  # adjacent heading-compatible source segment continues downhill in
  # squared distance. This is analytical one-sided derivative, not
  # shortest path, distance ranking, or branch-heuristic.
  if t[i]<=0 and i>0 and cos[i-1]>=.34 and np.linalg.norm(a[i-1]+v[i-1]-x)<.0001:
   if float((x-p)@(-v[i-1]))<-1e-7:
    reasons['nonlocal_endpoint_removed']+=1;continue
  if t[i]>=1 and i+1<len(a) and cos[i+1]>=.34 and np.linalg.norm(a[i+1]-x)<.0001:
   if float((x-p)@v[i+1])<-1e-7:
    reasons['nonlocal_endpoint_removed']+=1;continue
  out.append((float(ss[i]+f[i]*L[i]),float(dist[i]),float(cos[i]),int(i)))
 # A shared source vertex can be emitted by the adjacent segment pair.
 # Dedup only if source arclength matches (not if separate curve visits nearby).
 z={}
 for x in out:
  k=round(x[0]*1000000)
  if k in z:
   assert abs(x[1]-z[k][1])<1e-7
   reasons['same_vertex_duplicate_removed']+=1
  z[k]=x
 return list(z.values()),reasons
def unique_project(shape,points):
 layers=[];tot=Counter()
 for p in points:
  q,rs=local_candidates(shape,p);layers.append(q);tot.update(rs)
 if min(map(len,layers),default=0)==0:return ('offset_or_heading',None,tot)
 states=[(1,[q]) for q in layers[0]]
 for lvl in layers[1:]:
  cur=[]
  for q in lvl:
   cnt=0;chosen=None
   for k,prev in states:
    if prev[-1][0]+.001<q[0]:
     if chosen is None:chosen=prev+[q]
     cnt=min(2,cnt+k)
   if cnt:cur.append((cnt,chosen))
  states=cur
  if not states:return ('nonmonotonic',None,tot)
 if sum(k for k,r in states)!=1:return ('ambiguous',None,tot)
 return ('unique',states[0][1],tot)
def main():
 held={x[0]:x for x in s.rd('shape-holds.ndjson.gz')};old={x['pattern_id']:x for x in s.rd('shape-joins.ndjson.gz')}
 pat={x['id']:x for x in s.rd('patterns.ndjson.gz') if x['type']==1};st={x['id']:x for x in s.rd('stops.ndjson.gz')}
 by=defaultdict(list)
 for r in s.rd('run-geometry.ndjson.gz'):by[r['line'],r['direction']].append(r)
 stat=Counter();new=[];reasons=[];refs=[]
 for i,h in held.items():
  # Do not use the stricter projection to choose one of multiple source shapes or stitched path alternatives.
  if len(by[h[1],h[2]])!=1:
   reasons.append(h+['multi_run_requires_separate_proof']);stat['multi_run_unchanged']+=1;continue
  row=by[h[1],h[2]][0];shape=n.mkshape(row['points_bng_wgs84_u6']);calls=[st[q[2]] for q in pat[i]['calls']]
  code,pr,rs=unique_project(shape,calls);stat.update(rs)
  if code!='unique':
   reasons.append(h+[code]);stat[code]+=1;continue
  # Validate already-qualified physical nearest snaps within source threshold; no changes to old records.
  # True local minimum uniqueness must improve only a structural false-ambiguity HOLD; do not
  # promote no-monotonic/heading failure of the original path matcher (could hide former group bug).
  if h[3]!='ambiguous_shape':
   reasons.append(h+['not_original_ambiguity']);stat['not_original_ambiguity_hold']+=1;continue
  q=[round(x[0]*1000) for x in pr]
  if not all(a<b for a,b in zip(q,q[1:])):
   reasons.append(h+['quantization_hold']);stat['quantization_hold']+=1;continue
  rr={'pattern_id':i,'line':row['line'],'direction':row['direction'],'run':row['run'],'run_length_mm':round(shape[-1]*1000),
      'stop_s_mm':q,'offset_mm':[round(x[1]*1000) for x in pr],
      'method':'Only same-direction single source run; strict continuous constrained local distance minima with actual heading, 23m threshold; exact unique monotonic chain; no shortest route or selection between distinct geometric minima.'}
  new.append(rr);stat['single_run_unique_projection']+=1
  refs.append({'pattern_id':i,'accepted_stop_candidate_segments':[x[3] for x in pr],'old_hold_reason':h[3],'removed_false_endpoints_total':rs['nonlocal_endpoint_removed'],
               'min_heading_cos_milli':round(1000*min(x[2] for x in pr)),'max_offset_mm':max(rr['offset_mm'])})
 assert set(old).isdisjoint({r['pattern_id'] for r in new})
 assert set(held)=={r['pattern_id'] for r in new}|{a[0] for a in reasons}
 s.wr('projection-shapes.ndjson.gz',new);s.wr('projection-proof.ndjson.gz',refs);s.wr('projection-holds.ndjson.gz',reasons)
 out={'source_old_joins_sha256':s.hashfile(D/'shape-joins.ndjson.gz'),'unchanged_prior_shapes':len(old),'new_unique_shapes':len(new),
      'remaining_held':len(reasons),'new_distinct_lines':len({x['line'] for x in new}),'new_contract_lines':sorted(set(x['line'] for x in new)-set(x['line'] for x in old.values())),'stats':dict(stat),
      'max_new_offset_mm':max((max(r['offset_mm']) for r in new),default=None)}
 (O/'projection-receipt.json').write_text(json.dumps(out,indent=2));print(json.dumps(out,indent=2))
if __name__=='__main__':main()
