import collections, hashlib, importlib.util, math, os, pathlib, re, struct, zlib,sys,json
import numpy as np
D=pathlib.Path(__file__).resolve().parent
C=pathlib.Path(os.environ.get('C3_ROOT','/tmp/car1000-wave03-stock'))
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
spec=importlib.util.spec_from_file_location('source_parts',D/'source-parts.py')
mod=importlib.util.module_from_spec(spec);spec.loader.exec_module(mod);mod.ROOT=C
assert sha(C/'donor/vehicle.citroen.c3.gltf')=='de3de53ad6221ccfffc18b81ac993f468d8ec5de6072b8899b046a4ae6d2d4ae'
assert sha(C/'donor/vehicle.citroen.c3.bin')=='7073df0929326ebe8896791dca2805670b8a55367fcc4c250eb413df088d0b74'
d,gg=mod.load()
blob=(C/'native/CitroenC3.meshz').read_bytes()
assert hashlib.sha256(blob).hexdigest()=='8a66e358208cd74b875c3860f491b01b364fb95820aa6627e6c1e76123adc9f1'
magic,n,rz,crc=struct.unpack_from('<8sIII',blob);raw=zlib.decompress(blob[20:]);assert n==22827 and len(raw)==rz==68*n and zlib.crc32(raw)==crc
V=np.ndarray((n,3,5),dtype='<f4',buffer=raw,offset=8,strides=(68,20,4))
R=np.ndarray((n,8),dtype='u1',buffer=raw,offset=0,strides=(68,1))
Q=[];key=[];manifest=[]
for k,g,t,lo,hi,a,f,mi in gg:
 mat=d['materials'][mi]['name'];start=len(Q)
 for j in t:
  ids=f[j]
  Q.append([(a['POSITION'][ids[i]][0],a['POSITION'][ids[i]][1],-a['POSITION'][ids[i]][2],a['TEXCOORD_0'][ids[i]][0],1-a['TEXCOORD_0'][ids[i]][1]) for i in (0,2,1)])
  key.append((k,g))
 manifest.append((k,g,len(t),mat,start,len(Q)))
assert np.array_equal(V,np.asarray(Q,dtype=np.float32))
P=np.asarray(key);assert np.array_equal(P[:,0],R[:,7])
assert all(d['materials'][mi]['name']=={9:'GlassInstance',13:'CarlaHeadLamps'}[k] for k,g,t,lo,hi,a,f,mi in gg if k in (9,13))
print('crc',hex(crc),'mesh',n)
for x in manifest:
 if x[0] in (8,9,13):print(x)
G=V[:,:,:3].astype(float)
N=64
Y=np.array([(1-k/N-j/N,k/N,j/N) for k in range(N+1) for j in range(N+1-k)])
receipts=[]
def hits(points,ids,dirs):
 p0=G[ids,0];d1=G[ids,1]-p0;d2=G[ids,2]-p0
 v=np.cross(dirs[:,None],d2);det=np.einsum('pij,ij->pi',v,d1);good=np.abs(det)>1e-12
 dw=points[:,None]-p0;s=np.where(good,det,1);u=np.einsum('pij,pij->pi',dw,v)/s
 q=np.cross(dw,d1);v=np.einsum('pij,pj->pi',q,dirs)/s;t=np.einsum('pij,ij->pi',q,d2)/s
 ok=good&(u>=-1e-9)&(v>=-1e-9)&(u+v<=1+1e-9)
 return np.where(ok,t,np.nan)
for lensgroup in (0,1):
 ls=np.flatnonzero((P[:,0]==9)&(P[:,1]==lensgroup));bs=np.flatnonzero((P[:,0]==13)&(P[:,1]==1-lensgroup))
 out=[]
 for i in ls:
  pts=Y@G[i]
  n0=np.cross(G[i,1]-G[i,0],G[i,2]-G[i,0]);n0/=np.linalg.norm(n0)
  ds=np.broadcast_to((n0 if n0[0]>0 else -n0),(len(Y),3))
  for test,dr in [('axial',np.broadcast_to([1,0,0],(len(Y),3))),('normal',ds)]:
   r=hits(pts,bs,dr)
   b=np.min(np.where(r<-.0001,-r,np.inf),axis=1);f=np.min(np.where(r>=-.0001,r,np.inf),axis=1)
   mb=np.isfinite(b);mf=np.isfinite(f);both=mb&mf
   out.append((i,test,len(Y),int(mb.sum()),int(mf.sum()),int(both.sum()),int(np.sum(mb&(b<f))),b[mb].tolist()))
 print('lensgroup',lensgroup,'ranges',ls.min(),ls.max(),'backing',bs[0],bs[-1])
 for test in ('axial','normal'):
  z=[r for r in out if r[1]==test];print(test,[sum(r[j] for r in z) for j in range(2,7)], np.percentile([v for r in z for v in r[7]],[0,50,95,100]))
  print('all behind no front', [int(r[0]) for r in z if r[3]==r[2] and not r[4]])
  accepted=[r for r in z if r[3]==r[2] and not r[4]]
  if test=='normal':
   assert [r[0] for r in accepted]==list(range(18638+62*lensgroup,18668+62*lensgroup))
   distances=[w for row in accepted for w in row[7]]
   assert min(distances)>0.0001
   receipts.append(dict(group=lensgroup,accepted_ids=[int(row[0]) for row in accepted],backing_ids=[int(i) for i in bs],all_candidate_faces=len(ls),accepted_samples=len(distances),positive_depth_mm=[float(np.min(distances)*1000),float(np.median(distances)*1000),float(np.max(distances)*1000)],whole_lens_matched=sum(row[3] for row in z),whole_lens_outward=sum(row[4] for row in z)))
result=dict(native_sha256=sha(C/'native/CitroenC3.meshz'),glTF_sha256=sha(C/'donor/vehicle.citroen.c3.gltf'),bin_sha256=sha(C/'donor/vehicle.citroen.c3.bin'),native_crc32=hex(crc),triangles=n,position_UV_exact=True,scoped_material='GlassInstance optical apertures only',existing_backing_material='CarlaHeadLamps separated reflector components, excludes fog',divisions=N,rays_per_face=len(Y),groups=receipts,accepted_faces=60,held_glass_shell_faces=64,no_surfaces_rebuilt=True)
(D/'c3-aperture-audit.json').write_text(json.dumps(result,indent=2)+'\n')
