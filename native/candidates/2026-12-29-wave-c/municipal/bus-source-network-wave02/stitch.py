"""Wave02 exact source-only branch reconciliation. No guessed connectors."""
import sys,os
from pathlib import Path
from collections import Counter,defaultdict
import gzip,json,math,hashlib,time
P=Path(__file__).resolve().parent; W=Path(os.environ.get('TEEF_WAVE01_ROOT','/tmp/teef-london-bus-wave01-swarm/root')).resolve()
sys.path.insert(0,str(W))
import network as n
D=W/'data';O=P/'data';O.mkdir(exist_ok=True)
def rd(f):
 with gzip.open(D/f,'rt') as z:
  for l in z:yield json.loads(l)
def wr(name,rows):
 with (O/name).open('wb') as h,gzip.GzipFile(fileobj=h,mode='wb',mtime=0,filename='') as z:
  for row in rows:z.write((json.dumps(row,separators=(',',':'))+'\n').encode())
def hashfile(f):return hashlib.sha256(f.read_bytes()).hexdigest()
# Remove exactly coincident duplicate consecutive source rows only. Preserve exact source tuples and original indices.
def pts(r):return tuple(tuple(q) for q in r['points_bng_wgs84_u6'])
def tangentok(a,x,b):
 # Directional continuity at exact join; no artificial U-turn.
 n1=math.dist(a[:2],x[:2]);n2=math.dist(b[:2],x[:2])
 return n1>0 and n2>0 and (sum((x[i]-a[i])*(b[i]-x[i]) for i in (0,1))/(n1*n2))>=0
def edges(q):
 return [(a,b) for a,b in zip(q,q[1:]) if a[:2]!=b[:2]]
def gen(rs):
 p={r['run']:pts(r) for r in rs}
 # Exact joins are allowed only at the physical end of one source run, and the physical start of the other
 # OR one source endpoint exactly meets a recorded interior vertex on the other. Never proximity-snap.
 joins=defaultdict(list);stats=Counter()
 for a,pa in p.items():
  for b,pb in p.items():
   if a==b:continue
   loc=defaultdict(list)
   for j,q in enumerate(pb[:-1]):loc[q].append(j)
   for i,q in enumerate(pa[1:],1):
    js=loc.get(q,[])
    for j in js:
     if i!=len(pa)-1 and j!=0:continue
     stats['exact_endpoint_or_interior_links']+=1
     u=next((v for v in reversed(pa[:i]) if v[:2]!=q[:2]),None)
     v=next((v for v in pb[j+1:] if v[:2]!=q[:2]),None)
     if not u or not v or not tangentok(u,q,v):
      stats['discontinuous_tangent_rejected']+=1;continue
     joins[a].append((i,b,j))
 out={}; cap=False
 def walk(parts,used):
  nonlocal cap
  if len(out)>2000:cap=True;return
  a,i0,i1=parts[-1]
  pa=p[a]
  if len(parts)>1:
   q=tuple(v for x,j,k in parts for v in p[x][j+(x!=parts[0][0]):k+1])
   if len(q)>=2:
    ee=edges(q); old=out.get(q)
    # Repeated directional edge or same undirected edge in opposite direction after a synthetic join
    # could silently introduce cycle/backtrack. Retain those as nonadmitted candidate ambiguities only.
    safe=len(set(tuple(sorted((u[:2],v[:2]))) for u,v in ee))==len(ee)
    if old is None:out[q]=(parts,safe)
    elif safe!=old[1]:raise AssertionError('same exact path inconsistent cycle flag')
  for i,b,j in joins.get(a,[]):
   if i<=i0 or b in used:continue
   walk(parts[:-1]+[(a,i0,i),(b,j,len(p[b])-1)],used|{b})
 for a,pa in p.items():walk([(a,0,len(pa)-1)],{a})
 return out,stats,cap
def main():
 old={x['pattern_id']:x for x in rd('shape-joins.ndjson.gz')}
 holds={x[0]:x for x in rd('shape-holds.ndjson.gz')};pats={q['id']:q for q in rd('patterns.ndjson.gz') if q['type']==1}
 stop={q['id']:q for q in rd('stops.ndjson.gz')}
 by=defaultdict(list)
 for r in rd('run-geometry.ndjson.gz'):by[r['line'],r['direction']].append(r)
 groups=defaultdict(list)
 for i,h in holds.items():groups[h[1],h[2]].append(i)
 stat=Counter();new=[];still=[];rout=[];seq_by={}
 for kd,ids in sorted(groups.items()):
  rs=by[kd];cand,s,cap=gen(rs);stat.update(s)
  if not cand or cap:
   for i in ids:still.append(holds[i]+['no_admissible_exact_composite' if not cap else 'enumeration_cap_hold'])
   continue
  stat['candidate_contract_directions']+=1;stat['candidate_composites']+=len(cand)
  originals=[(r['run'],pts(r),n.mkshape(r['points_bng_wgs84_u6'])) for r in rs]
  composites=[(q,parts,safe,n.mkshape(q)) for q,(parts,safe) in cand.items()]
  for i in ids:
   stat['held_patterns_retested']+=1
   p=pats[i];calls=[stop[q[2]] for q in p['calls']];m=[];bad=False;hit=0
   if any(not n.valid_pos(x['xy']) for x in calls):
    still.append(holds[i]+['invalid_source_stop']);continue
   for run,q,g in originals:
    code,res=n.project(g,calls)
    if code=='ok':m.append((q,[(run,0,len(q)-1)],True,g,res,False))
    elif code=='ambiguous_same_run':bad=True
   for q,parts,safe,g in composites:
    code,res=n.project(g,calls)
    if code=='ok':
     hit+=1;m.append((q,parts,safe,g,res,True))
    elif code=='ambiguous_same_run':bad=True
   if not hit:reason='no_composite_with_ordered_calls'
   elif bad:reason='alternative_stop_projection_ambiguous'
   elif not m or any(not x[2] for x in m):reason='cyclic_or_reversed_candidate'
   elif len({n.shape_equivalence(x[3],x[4]) for x in m})>1:reason='non_equivalent_source_paths'
   else:
    # Only admit a new path if a safely joined real source composite has its join within used stop interval.
    eligible=[]
    for q,parts,safe,g,res,com in m:
     if not com:continue
     at=0;js=[]
     rlookup={r['run']:pts(r) for r in rs}
     for run,a,b in parts[:-1]:
      at+=sum(math.dist(u[:2],v[:2]) for u,v in zip(rlookup[run][a:b],rlookup[run][a+1:b+1]))
      js.append(at)
     if any(res[0][0]<j<res[-1][0] for j in js):eligible.append((q,parts,g,res))
    if not eligible:reason='no_join_inside_passenger_path'
    else:
     q,parts,g,res=min(eligible,key=lambda x:(len(x[1]),x[1]))
     arcs=[round(x[0]*1000) for x in res]
     if any(a>=b for a,b in zip(arcs,arcs[1:])):reason='stop_arc_rounding_hold'
     else:
      tag='W02:'+kd[0]+':'+str(kd[1])+':'+hashlib.sha256(json.dumps(q,separators=(',',':')).encode()).hexdigest()[:16]
      r={'line':kd[0],'direction':kd[1],'run':tag,'source_parts':[list(t) for t in parts],'points_bng_wgs84_u6':q}
      seq_by[tag]=r
      new.append({'pattern_id':i,'line':kd[0],'direction':kd[1],'run':tag,'run_length_mm':round(g[-1]*1000),'stop_s_mm':arcs,
       'offset_mm':[round(x[1]*1000) for x in res],'source_parts':[list(t) for t in parts],
       'equivalent_candidate_count':len(m),'method':'All base runs and exact endpoint/interior source composites tested; unique physically identical clipped mm path and stop arcs; no invented edges or stop skips.'})
      stat['new_unique_stitched_shapes']+=1;continue
   still.append(holds[i]+[reason]);stat[reason]+=1
 assert {r['pattern_id'] for r in new}.isdisjoint(old)
 assert {r['pattern_id'] for r in new}|{r[0] for r in still}==set(holds)
 wr('new-shape-joins.ndjson.gz',new);wr('new-run-geometry.ndjson.gz',seq_by.values());wr('remaining-holds.ndjson.gz',sorted(still))
 out={'old_accepted_unchanged':len(old),'prior_held_patterns':len(holds),'new_unique_stitched_shapes':len(new),'remaining_held':len(still),
   'new_unique_runs':len(seq_by),'new_contract_lines':sorted(set(x['line'] for x in new)-set(x['line'] for x in old.values())),
   'wave01_shape_joins_sha256':hashfile(D/'shape-joins.ndjson.gz'),'wave01_route_geometry_sha256':hashfile(D/'run-geometry.ndjson.gz'),
   'published_shape_link_is_inferred':True,'stats':dict(stat),'new_pat_ids':[x['pattern_id'] for x in new]}
 (O/'stitch-receipt.json').write_text(json.dumps(out,indent=2));print(json.dumps(out,indent=2))
if __name__=='__main__':main()
