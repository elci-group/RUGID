import io,zipfile,hashlib,json,csv,gzip, pathlib, numpy as np, math,collections
D=pathlib.Path(__file__).parent
Z=pathlib.Path('/tmp/sol-merge-1515/asset-input/TEEF-Pilot27-Exact-Neutral-Rest-Recovery-Kit.zip')
W=pathlib.Path('/tmp/hackney-luminar-p0-stage/dist/assets/world.bin.gz')
M=W.with_name('meta.json')
A=pathlib.Path('/tmp/teef-london-bus-wave01-swarm/root/data/hackney-stop-anchors.csv')
P=pathlib.Path('/tmp/bus-stop-native-wave09/owned-pavement-audit.json')
B=pathlib.Path('/tmp/hackney-site-verify/.sites-checkout/source-receipts/build.py')
C=pathlib.Path('/tmp/sol-merge-1515/base/route-surfaces.hpp')
sha=lambda b:hashlib.sha256(b).hexdigest()
assert hashlib.file_digest(Z.open('rb'),'sha256').hexdigest()=='ddcaddd864ed16dca117284d2b0be58d9519962eac080f1605c368f22fd9022b'
with zipfile.ZipFile(Z) as z:
 pins={l.split()[1].split('/')[-1]:l.split()[0] for l in z.read('proof/scene-assets.sha256').decode().splitlines()}
 files={n:z.read('scene/assets/'+n) for n in ['surfaces.txt','kerbs.txt','lowered.txt','route-terrain.tld']}
 for n,b in files.items(): assert sha(b)==pins[n]
 assert sha(files['surfaces.txt'])=='2a5f49b94df27b67d9bdebdc0cc3f7cbd14c77312e7fdcba57fb88c0c96d919f'
 assert z.read('src/route-surfaces.hpp')==C.read_bytes()
s=np.loadtxt(io.BytesIO(files['surfaces.txt'])); k=np.loadtxt(io.BytesIO(files['kerbs.txt'])); lowered=np.loadtxt(io.BytesIO(files['lowered.txt']))
assert s.shape==(78131,10) and k.shape==(25922,4) and lowered.shape==(191,5)
tri=s[:,4:].reshape(-1,3,2); roles=s[:,0].astype(int)
assert set(roles)=={26,31,33,38}
meta=json.loads(M.read_text()); bounds=meta['boundary']; assert sha(M.read_bytes())=='a77d0fb587275a5ffb16a16ca35883e2473b0623b9a3705c5bd68daab0afdd26'
def inside(x,z):
 o=False
 for (a,b),(c,d) in zip(bounds,bounds[1:]+bounds[:1]):
  if (b>z)!=(d>z) and x<(c-a)*(z-b)/(d-b)+a:o=not o
 return o
sel=np.array([inside(*q.mean(0)) for q in tri]);ids=np.flatnonzero(sel)
world=gzip.decompress(W.read_bytes());assert sha(world)=='20edaf7f48d652b25bfd07231291e5cab1d36f5ce0fead893ec5565948370dc2'
v=np.frombuffer(world,dtype=[('xyz','<f4',3),('rgba','u1',4)]).reshape(-1,3);assert len(v)==881678
start=meta['meshes']['world']['sourceTriangleCounts']['ground'];end=start+meta['meshes']['world']['sourceTriangleCounts']['routeSurface']
assert end-start==len(ids)==69177 and np.array_equal(v['xyz'][start:end][:,:,[0,2]],tri[sel].astype(np.float32)) and np.array_equal(v['rgba'][start:end,:,3],np.repeat(roles[sel,None],3,axis=1))
browser=np.full(len(tri),-1);browser[ids]=np.arange(start,end)
a=tri[:,0];u=tri[:,1]-a;w=tri[:,2]-a;den=u[:,0]*w[:,1]-u[:,1]*w[:,0];lo=tri.min(axis=1);hi=tri.max(axis=1)
def support(p):
 # Source geometry, use all source faces and no native bbox role shortcuts.
 ids=np.flatnonzero(np.all(lo<=p+1e-9,axis=1)&np.all(hi>=p-1e-9,axis=1)&(abs(den)>1e-12))
 e=p-a[ids];b=(e[:,0]*w[ids,1]-e[:,1]*w[ids,0])/den[ids];c=(u[ids,0]*e[:,1]-u[ids,1]*e[:,0])/den[ids]
 jj=ids[(b>=-1e-9)&(c>=-1e-9)&(b+c<=1+1e-9)]
 return [int(i) for i in jj]
def role_set(ids):return sorted(set(int(roles[i]) for i in ids))
ka=k[:,:2];kd=k[:,2:]-ka;kl=np.linalg.norm(kd,axis=1);assert np.min(kl)>.049 and np.max(kl)<2.001
nodes=collections.defaultdict(list)
for i,(p,q) in enumerate(zip(k[:,:2],k[:,2:])):
 nodes[tuple(p)].append((i,0));nodes[tuple(q)].append((i,1))
# Walk actual graph along unique endpoint branch, up to required 1.5m each direction.
def walk(i,t,dist):
 cur=i;f=t;rem=abs(dist);sign=1 if dist>0 else -1
 traversed=[i]
 for it in range(100):
  cap=(1-f)*kl[cur] if sign>0 else f*kl[cur]
  if rem<=cap+1e-10:
   tt=f+sign*rem/kl[cur];return ka[cur]+tt*kd[cur],cur,tt,traversed
  rem-=cap;end=tuple(k[cur,2:] if sign>0 else k[cur,:2]);altern=[(j,flag) for j,flag in nodes[end] if j!=cur]
  if len(altern)!=1:return None
  j,flag=altern[0]
  if j in traversed:return None
  prev=sign*kd[cur]/kl[cur];nxt=(1 if flag==0 else -1)*kd[j]/kl[j]
  if np.dot(prev,nxt)<math.cos(math.radians(30)):return None
  cur=j;f=float(flag);sign=1 if flag==0 else -1;traversed.append(cur)
 return None
# For a chosen heading, left curb must have source pavement on the heading-left side.
headings={'N':(0,-1),'NE':(1,-1),'E':(1,0),'SE':(1,1),'S':(0,1),'SW':(-1,1),'W':(-1,0),'NW':(-1,-1)}
prior=json.load(P.open())['rows'];stops=list(csv.DictReader(A.open()));assert len(stops)==len(prior)==381
result=[]; counts=collections.Counter()
for r,old in zip(stops,prior):
 p=np.array([int(r['native_x_m']),int(r['native_z_m'])],float);assert r['atco']==old['atco'] and [p[0],p[1]]==[old['x'],old['z']]
 h=np.array(headings[r['heading_source']],float);h/=np.linalg.norm(h);left=np.array([h[1],-h[0]])
 ts=np.clip(((p-ka)*kd).sum(1)/(kl**2),0,1);pr=ka+ts[:,None]*kd;ds=np.linalg.norm(p-pr,axis=1);near=int(np.argmin(ds))
 base={'atco':r['atco'],'name':r['name'],'xz':p.tolist(),'heading':r['heading_source'],'nearest_source_kerb_index':near,'nearest_source_kerb_distance_m':float(ds[near]),'nearest_projection':pr[near].tolist(),'production_placement_y':None,'physical_stop_or_cage':None}
 # Nearest original segment only, conservative 6 m link; no switching to farther convenient kerbs.
 if ds[near]>6:base['status']='HOLD_FAR_FROM_RECOVERED_KERB';result.append(base);counts[base['status']]+=1;continue
 v0=kd[near]/kl[near];sign=1 if np.dot(v0,h)>=0 else -1;direction=sign*v0;ang=float(math.degrees(math.acos(np.clip(np.dot(direction,h),-1,1))));side=float(np.dot(p-pr[near],np.array([direction[1],-direction[0]])))
 anchor_ids=support(p);base.update({'nearest_alignment_heading_difference_deg':ang,'anchor_heading_left_side_m':side,'anchor_source_triangles':anchor_ids,'anchor_source_roles':role_set(anchor_ids),'source_kerb_endpoints':k[near].reshape(2,2).tolist()})
 if ang>30:base['status']='HOLD_HEADING_MISMATCH';result.append(base);counts[base['status']]+=1;continue
 if side<.10:base['status']='HOLD_ANCHOR_NOT_CLEARLY_HEADING_LEFT';result.append(base);counts[base['status']]+=1;continue
 if role_set(anchor_ids)!=[33]:base['status']='HOLD_ANCHOR_NOT_EXCLUSIVELY_SOURCE_PAVEMENT';result.append(base);counts[base['status']]+=1;continue
 # For each heading-aligned curb chain station at -1.5,-.75,0,+.75,+1.5m, require both sides at .25/.5m.
 samples=[];complete=True
 for offset in [-1.5,-.75,0,.75,1.5]:
  q=walk(near,float(ts[near]),offset*sign)
  if q is None: complete=False;break
  pos,j,t,path=q;tangent=kd[j]/kl[j];tangent*=1 if np.dot(tangent,h)>=0 else -1;normal=np.array([tangent[1],-tangent[0]])
  if np.dot(tangent,h)<math.cos(math.radians(30)):complete=False;break
  sidepts=[]
  for off in [.25,.5,-.25,-.5]:
   pp=pos+normal*off;ii=support(pp);rr=role_set(ii)
   sidepts.append({'side_offset_m':off,'xz':pp.tolist(),'source_faces':ii,'source_roles':rr,'browser_faces':[int(browser[f]) for f in ii]})
  samples.append({'chain_offset_m':offset,'source_segment':int(j),'parameter':float(t),'xz':pos.tolist(),'chain_indices':path,'side_samples':sidepts})
 base['chain_samples']=samples
 if not complete:base['status']='HOLD_NO_CONTINUOUS_SOURCE_CHAIN'
 elif not all(q['source_roles']==([33] if q['side_offset_m']>0 else [31]) and all(x>=0 for x in q['browser_faces']) for s0 in samples for q in s0['side_samples']):base['status']='HOLD_NO_EXCLUSIVE_ROAD_PAVEMENT_ADJACENCY'
 else:base['status']='SOURCE_KERB_AND_ROLE_ADJACENCY_DIAGNOSTIC_ONLY'
 result.append(base);counts[base['status']]+=1
summary={'archive_sha256':hashlib.file_digest(Z.open('rb'),'sha256').hexdigest(),'source_member_sha256':{n:sha(b) for n,b in files.items()},'route_surfaces_code_sha256':sha(C.read_bytes()),'browser_build_code_sha256':sha(B.read_bytes()),'browser_world_raw_sha256':sha(world),'anchor_csv_sha256':sha(A.read_bytes()),'prior_wave09_sha256':sha(P.read_bytes()),'source_surface_count':len(tri),'source_kerb_count':len(k),'source_lowered_count':len(lowered),'browser_route_source_faces_exact':len(ids),'source_counts_by_role':dict(collections.Counter(map(int,roles))),'kerb_within_6m':sum(x['nearest_source_kerb_distance_m']<=6 for x in result),'kerb_within_15m':sum(x['nearest_source_kerb_distance_m']<=15 for x in result),'anchor_counts':dict(counts),'actual_placements':0}
print(summary)
for r in result:
 if r['nearest_source_kerb_distance_m']<=6: print(r['atco'],r['name'],round(r['nearest_source_kerb_distance_m'],3),r['status'])
(D/'kerb-audit.json').write_text(json.dumps({'summary':summary,'rows':result},separators=(',',':'))+'\n')
