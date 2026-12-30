#!/usr/bin/env python3
"""Source-owned role33 exact shared-edge route graph; no road centreline offsets."""
import numpy as np,gzip,json,hashlib,pathlib,math,collections
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components,dijkstra
import heapq
B=pathlib.Path('/tmp/hackney-luminar-p0-stage/dist/assets')
W=B/'world.bin.gz';M=B/'meta.json'
sha=lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
assert sha(W)=='3eac1168f5ffd9bbf6c3735b2fd507849491b369faafa81dc7017129d11f47a7'
assert sha(M)=='a77d0fb587275a5ffb16a16ca35883e2473b0623b9a3705c5bd68daab0afdd26'
blob=gzip.decompress(W.read_bytes());digest=hashlib.sha256(blob).hexdigest()
assert digest=='20edaf7f48d652b25bfd07231291e5cab1d36f5ce0fead893ec5565948370dc2'
r=np.frombuffer(blob,dtype=np.dtype([('xyz','<f4',3),('rgba','u1',4)])).reshape(-1,3)
m=json.loads(M.read_text());counts=m['meshes']['world']['sourceTriangleCounts'];s=counts['ground'];e=s+counts['routeSurface'];role=r['rgba'][:,:,3];assert (role[:,0,None]==role).all()
v=r['xyz'];assert np.isfinite(v).all();ids=np.flatnonzero(role[s:e,0]==33)+s
p=np.array(v[ids],dtype='f8');u=p[:,1]-p[:,0];w=p[:,2]-p[:,0];n=np.cross(u,w);grade=np.linalg.norm(n[:,[0,2]],axis=1)/np.maximum(abs(n[:,1]),1e-20)
ok=(abs(n[:,1])>1e-8)&(grade<=.20)
# Incenter in projected triangle, lifted exactly by identical barycentric weights.
lens=np.linalg.norm(p[:,[1,2,0]][:,:,[0,2]]-p[:,[2,0,1]][:,:,[0,2]],axis=2)
cent=np.einsum('ij,ijk->ik',lens,p)/np.maximum(lens.sum(1)[:,None],1e-20)
keys=collections.defaultdict(list)
for i in np.flatnonzero(ok):
 for k in range(3):
  A,C=p[i,k],p[i,(k+1)%3]
  if np.linalg.norm((A-C)[[0,2]])<.65:continue
  keys[tuple(sorted((tuple(A),tuple(C))))].append(int(i))
x=[];y=[];mid=[];cost=[];nonmanifold=0
for k,sides in keys.items():
 if len(sides)!=2:
  nonmanifold+=int(len(sides)>2);continue
 a,b=sorted(sides);q=np.mean(k,axis=0)
 l=float(np.linalg.norm(q-cent[a])+np.linalg.norm(q-cent[b]))
 if l<=1e-6:continue
 x.append(a);y.append(b);mid.append(q);cost.append(l)
x=np.array(x);y=np.array(y);mid=np.array(mid);cost=np.array(cost)
graph=coo_matrix((np.r_[cost,cost],(np.r_[x,y],np.r_[y,x])),shape=(len(p),len(p))).tocsr()
nc,lab=connected_components(graph,directed=False)
c=collections.Counter(lab[ok]);print('graph',len(ids),int(ok.sum()),len(x),len(c),c.most_common(5),flush=True)
# Spatial broadphase on exact world triangle AABBs, each triangle assigned to every intersected 8m cell.
mn=v.min(axis=1);mx=v.max(axis=1);step=8.
# Only build bins covering exact source route pavement region, used by graph.
bounds=(p.min(axis=(0,1))[[0,2]]-2,p.max(axis=(0,1))[[0,2]]+2)
subset=np.flatnonzero((mx[:,0]>=bounds[0][0])&(mn[:,0]<=bounds[1][0])&(mx[:,2]>=bounds[0][1])&(mn[:,2]<=bounds[1][1]))
bins=collections.defaultdict(list)
for i in subset:
 a,b=np.floor(mn[i,[0,2]]/step).astype(int);c0,d=np.floor(mx[i,[0,2]]/step).astype(int)
 for a0 in range(a,c0+1):
  for b0 in range(b,d+1):bins[a0,b0].append(int(i))
bins={k:np.array(a,dtype=np.int32) for k,a in bins.items()}
print('index',len(subset),len(bins),flush=True)
# Conservative prism enclosing the capsule swept by actual H06 radial body extent .555m,
# from .12m above interpolated foot plane to 1.70m. Shoe/ground contact, static actor/vehicle
# collision and temporal gait remain unqualified. This clip considers ALL world triangle streams.
R=.57;LOW=.12;HIGH=1.70
stats=collections.Counter()
def clip_poly(q,axis,limit):
 if len(q)==0:return q
 z=q[:,axis]-limit;result=[]
 for i in range(len(q)):
  a,b=q[i-1],q[i];da,db=z[i-1],z[i]
  if (da<=0)!=(db<=0):result.append(a+(b-a)*da/(da-db))
  if db<=0:result.append(b)
 return np.asarray(result,dtype='f8').reshape(-1,3)
def obstacle(A,C):
 d=C-A;L=np.linalg.norm(d[[0,2]])
 if L<1e-8:return -2
 ux,uz=d[[0,2]]/L;low=np.minimum(A,C);high=np.maximum(A,C)
 # Bounds include square end extension by R along and perpendicular, and conservative y extrapolation.
 ar=R*(abs(ux)+abs(uz));bm=low[[0,2]]-ar;bx=high[[0,2]]+ar
 t0=np.floor(bm/step).astype(int);t1=np.floor(bx/step).astype(int)
 arr=[bins.get((i,j),np.array([],dtype=np.int32)) for i in range(t0[0],t1[0]+1) for j in range(t0[1],t1[1]+1)]
 hit=np.unique(np.concatenate(arr));slope=d[1]/L
 hit=hit[(mx[hit,0]>=bm[0])&(mn[hit,0]<=bx[0])&(mx[hit,2]>=bm[1])&(mn[hit,2]<=bx[1])&(mx[hit,1]>=low[1]+LOW-abs(slope)*R)&(mn[hit,1]<=high[1]+HIGH+abs(slope)*R)]
 if not len(hit):return -1
 z=v[hit].astype('f8')-A;t=z[:,:,0]*ux+z[:,:,2]*uz;l=-z[:,:,0]*uz+z[:,:,2]*ux;h=z[:,:,1]-slope*t
 z=np.stack((t,l,h),axis=2)
 bb_min=z.min(1);bb_max=z.max(1);lo=np.array([-R,-R,LOW]);hi=np.array([L+R,R,HIGH]);keep=np.flatnonzero((bb_min<=hi).all(1)&(bb_max>=lo).all(1))
 stats['broad_triangles']+=len(hit);stats['clip_candidates']+=len(keep)
 for j in keep:
  q=z[j]
  # Halfspace clipping. To represent lower bounds negate each coordinate for that clip.
  for ax in range(3):
   q=clip_poly(q,ax,hi[ax]+1e-9)
   if not len(q):break
   q[:,ax]*=-1;q=clip_poly(q,ax,-lo[ax]+1e-9);q[:,ax]*=-1
   if not len(q):break
  if len(q):return int(hit[j])
 return -1
# Graph uses shortest paths after iterative validation, excluding any blocked connection. No bridging.
adj=[[] for _ in p]
for j,(a,b) in enumerate(zip(x,y)):
 adj[a].append((int(b),j));adj[b].append((int(a),j))
edge_state={};blocked=[];eligible_nodes=np.flatnonzero(ok)
def edge_pass(j):
 if j not in edge_state:
  a,b=x[j],y[j];q=mid[j];h=obstacle(cent[a],q)
  if h==-1:h=obstacle(q,cent[b])
  edge_state[j]=h
  if h!=-1:blocked.append([int(ids[a]),int(ids[b]),h])
 return edge_state[j]==-1
def search(start, check=False):
 dist={start:0.};prev={};pq=[(0.,start)]
 while pq:
  d,i=heapq.heappop(pq)
  if d!=dist[i]:continue
  for j,k in adj[i]:
   if edge_state.get(k,-1)!=-1:continue
   if check and not edge_pass(k):continue
   nd=d+cost[k]
   if nd<dist.get(j,math.inf):
    dist[j]=nd;prev[j]=(i,k);heapq.heappush(pq,(nd,j))
 return dist,prev
def chain(start,end,prev):
 nodes=[end];edges=[]
 while nodes[-1]!=start:
  i,k=prev[nodes[-1]];nodes.append(i);edges.append(k)
 return list(reversed(nodes)),list(reversed(edges))
# Screen selected long source components and discover obstruction-clear routes. Exact digest ensures
# this is a fixture; no claim of connectivity outside these components or actual authoring path.
routes=[];summ=[]
for comp,num in c.most_common(14):
 if num<200:break
 pool=np.flatnonzero((lab==comp)&ok);start=int(pool[np.argmin(cent[pool,0])])
 # Unvalidated double-sweep far pair, then lazily test all legs on route, reroute or choose shorter component.
 d0,_=search(start);start=max(d0,key=lambda i:(d0[i],i))
 best=None
 for iteration in range(80):
  d,pr=search(start)
  if len(d)<2:break
  end=max(d,key=lambda i:(d[i],i));nodes,edges=chain(start,end,pr)
  if d[end]<55:break
  fail=[k for k in edges if not edge_pass(k)]
  if not fail:
   best=(nodes,edges,d[end]);break
  # If current start is cut out, choose far end to search the remaining region.
  if len(d)<75 or (iteration%10==9):start=end
 summ.append({'source_component_faces':int(num),'attempts':iteration+1,'clear_route_m':None if best is None else best[2]})
 print('component',num,'attempts',iteration+1,'clear',None if best is None else best[2],flush=True)
 if best:
  nodes,edges,length=best;points=[cent[nodes[0]].tolist()];owners=[]
  for a,b,k in zip(nodes,nodes[1:],edges):
   points.extend([mid[k].tolist(),cent[b].tolist()]);owners.extend([int(ids[a]),int(ids[b])])
  lengths=np.linalg.norm(np.diff(np.asarray(points),axis=0),axis=1)
  assert abs(lengths.sum()-length)<1e-8
  routes.append(dict(id=f'owned-{len(routes)+1:02}',length_m=float(length),points=points,owner_triangles=owners,adjacent_face_ids=[int(ids[i]) for i in nodes],max_grade=float(max(grade[nodes]))))
  if len(routes)>=5:break
print('routes',[(r['id'],r['length_m'],len(r['owner_triangles'])) for r in routes],stats,flush=True)
assert routes and max(r['length_m']for r in routes)>70
out=dict(schema='ruGID.teef.owned-pavement-route-candidate.1',world_sha256=digest,world_gzip_sha256=sha(W),meta_sha256=sha(M),source_range=[s,e],role=33,source_triangles=len(ids),projected_degenerate=int((abs(n[:,1])<=1e-8).sum()),eligible_grade_faces=int(ok.sum()),exact_shared_edges=int(len(x)),nonmanifold_edge_rejections=nonmanifold,source_components=int(len(c)),portal_min_m=.65,max_grade=.2,clearance_model={'radius_xz_m':R,'lower_m':LOW,'upper_m':HIGH,'scope':'conservative oriented rectangular sweeps of fixed H06 geometry torso+ arms; no shoe collision or gait/agent collision'},source_actor='Human-06',source_actor_raw_sha256='72a1b520683652196c0a3d24e9a4ec27a1bf149722113ef72db3fb84714b214d',tested_edges=len(edge_state),blocked_edges=len(blocked),blocked_witnesses=blocked,stats=dict(stats),component_searches=summ,routes=routes)
pathlib.Path(__file__).with_name('route-proof.json').write_text(json.dumps(out,separators=(',',':'))+'\n')
