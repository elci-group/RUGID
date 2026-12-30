from explore import *
from collections import defaultdict
from hashlib import sha256
import gzip,json,zipfile
import struct
D=Path(__file__).parent
F=CHAR
m=m*np.array([-1,1,1]);uv=ns['uv'].astype('f4');packed=np.rint(uv*2048).astype('i8')
idxs=defaultdict(set)
for k in ns['body_faces']:
 for i,j in zip(ns['faces'][k],ns['uvs'][k]):idxs[tuple(packed[j])].add((i,j,k))
v,f,*_=lods[0];skin=np.flatnonzero(f['mat']==7)
xyzs=v['xyz'][f['idx']].astype('i8');uvs=v['uv'][f['idx']].astype('i8')
def det(x): return np.linalg.det(np.swapaxes(x[:,1:].astype('f8')-x[:,:1],1,2))
raw_det=np.rint(det(uvs)).astype(int)
badverts=set(f['idx'][skin[abs(raw_det[skin])<5]].ravel())
controlverts=set(f['idx'][skin[abs(raw_det[skin])>=5]].ravel())-badverts
src_dist=[]
for xy,puv in sorted(set((tuple(v['xyz'][j]),tuple(v['uv'][j])) for j in controlverts)):
 cand=[np.array(xy)-m[i] for i in {x[0] for x in idxs[puv]}]
 cand=[q for q in cand if abs(q[0])<.6 and abs(q[1]-174)<1.2 and abs(q[2]-164)<1.2]
 if len(cand)==1:src_dist.append(cand[0])
ds=np.array(src_dist);med=np.median(ds,axis=0);center=np.mean(ds[abs(ds-med).max(axis=1)<.6],axis=0)
# Centring is inferred from untouched, single-source position+UV matches; require exact reproduction of stored corner quantization.
pos=np.rint(m+center).astype('i8')
geo=np.linalg.norm(np.cross(xyzs[:,1]-xyzs[:,0],xyzs[:,2]-xyzs[:,0]),axis=1)>1
assert len(f)==26242 and int((geo&(abs(raw_det)<5)).sum())==480
def retrieve(ind):
 ans=[]
 for x,u in zip(xyzs[ind],uvs[ind]):
  ss=defaultdict(set)
  for i,j,k in idxs[tuple(u)]:
   if (pos[i]==x).all():ss[k].add((i,j))
  if not ss:return None,'unmatched_corner'
  ans.append(ss)
 match=set(ans[0])&set(ans[1])&set(ans[2])
 if len(match)!=1:return None,'missing_or_ambiguous_shared_polygon'
 k=match.pop()
 if any(len(a[k])!=1 for a in ans):return None,'ambiguous_polygon_corner'
 vv,tt=zip(*(next(iter(a[k])) for a in ans))
 if len(set(vv))!=3:return None,'reused_source_vertex'
 return (k,vv,tt,uv[list(tt)]),'mapped'
control=Counter();holds=Counter();passlist=[];all_mapped=[]
for i in skin:
 if not geo[i]:continue
 q,note=retrieve(i)
 if abs(raw_det[i])>=5:
  control[note]+=1;continue
 holds[note]+=1
 if q is None:continue
 k,si,ui,ss=q
 X=(xyzs[i][1:]-xyzs[i][:1]).astype('f8')/10000
 U=(ss[1:]-ss[:1]).astype('f8')
 uv_det=float(np.linalg.det(U));genuine=abs(uv_det)>1e-10
 anat=(X@X.T)
 L=np.linalg.cholesky(anat);cond=float(np.linalg.cond(np.linalg.solve(L,U))) if genuine else float('inf')
 all_mapped.append([int(i),k,uv_det,cond if np.isfinite(cond) else None,int(raw_det[i])])
 # Rank with conservative anisotropy cap. A sign on the packed nonzero chart must agree.
 if not genuine:holds['authored_zero_area']+=1;continue
 native_uv_det=float(np.float32(U[0,0])*np.float32(U[1,1])-np.float32(U[0,1])*np.float32(U[1,0]))
 if abs(native_uv_det)<np.float32(1e-6):holds['below_existing_native_tangent_gate']+=1;continue
 if abs(uv_det)<1e-8 or cond>24:holds['authored_poor_conditioning']+=1;continue
 if raw_det[i] and np.sign(uv_det)!=np.sign(raw_det[i]):holds['winding_mismatch']+=1;continue
 assert np.array_equal(np.rint(ss*2048).astype(int),uvs[i])
 info=dict(face=int(i),source_polygon=k,source_vertices=si,source_uv_ids=ui,source_uv=ss.tolist(),cartesian_xyz_m=(xyzs[i]/1e4).tolist(),packed_uv_det=int(raw_det[i]),authored_uv_det=uv_det,jacobian_condition=cond)
 passlist.append(info)
archive=F/'TEEF-Character-0.2-Native-Qualification-HOLD.zip'
using=zipfile.ZipFile(archive).read('native/H09.chruv.gz')
raw=gzip.decompress(using);raw_digest=audit.sha(raw)
assert raw_digest=='9681d85635e0f7344789b6f8027236ba090af210ff0ad528f7d4d9e92ec37395'
assert audit.sha(data)=='7bbcfa559e2723f8b0bf528173cb7970f87e7199a14458ad22df76d692d9c158'
assert audit.sha((F/'reference/src/base.obj').read_bytes())=='8e761e6624b8f54536409135d1636da63b32486a90d4897f84e121d144f6fb4c'
count,=struct.unpack_from('<I',raw,12)
records=np.frombuffer(raw,dtype=[('slot','<u4'),('fixed','<u4'),('v','<f4',(3,10))],count=count,offset=16)
assert np.array_equal(records['slot'],f['mat']) and np.array_equal(records['v'][:,:,6:8],uvs/2048)
# Renderer stream's y is rest-on-floor canonical after a common offset; verify exact geometric quantization on every corner.
stream_xyz=np.rint(records['v'][:,:,:3]*10000).astype(int)
delta=stream_xyz-xyzs
assert np.array_equal(delta,np.broadcast_to(delta[0,0],delta.shape))
sidecar=b'H09UV006'+struct.pack('<I',len(passlist))
for hit in passlist:
 i=hit['face'];assert records['fixed'][i] and records['slot'][i]==7
 sidecar+=struct.pack('<I6f',i,*np.array(hit['source_uv']).ravel())
(D/'H09-optical-uv-sidecar.bin').write_bytes(sidecar)
(D/'H09-baseline.chruv.gz').write_bytes(using)
rep=dict(archive_native_raw_sha256=raw_digest,sidecar_sha256=audit.sha(sidecar),stream_xyz_common_offset=delta[0,0].tolist(),source_sha256=audit.sha(data),atlas_sha256=audit.sha(mats[7]['tex'].tobytes()),base_obj_sha256=audit.sha((F/'reference/src/base.obj').read_bytes()),transform=center.tolist(),calibration_observations=len(ds),controls=dict(control),held_skin=sum(geo[skin]&(abs(raw_det[skin])<5)).item(),reasons=dict(holds),source_faces=passlist,all_mapped=all_mapped)
(D/'source-audit.json').write_text(json.dumps(rep,indent=2)+'\n')
print('center',center,'calibration observations',len(ds),'controls',control,'suspect',holds,'admitted',len(passlist))
for r in sorted(passlist,key=lambda q:abs(q['authored_uv_det']),reverse=True)[:15]:
 print(r['face'],r['source_polygon'],r['packed_uv_det'],r['authored_uv_det'],r['jacobian_condition'],np.array(r['cartesian_xyz_m']).mean(axis=0))
