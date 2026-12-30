"""Deterministic neutral facial-art surface tessellation and independent actuation.
No force, damage, injury, weapon, biological or medical model. Art/cloth clearance only."""
import argparse,json,hashlib,heapq
from pathlib import Path
import numpy as np
TARGET=100000
def sha(b):return hashlib.sha256(b).hexdigest()
def area(v,f):
 q=v[f];return .5*np.linalg.norm(np.cross(q[:,1]-q[:,0],q[:,2]-q[:,0]),axis=1)
def edges(f):
 e=np.concatenate([f[:,[0,1]],f[:,[1,2]],f[:,[2,0]]]);e.sort(axis=1);return np.unique(e,axis=0,return_counts=True)
def tessellate(v,f,target=TARGET):
 v=np.asarray(v,np.float64);f=np.asarray(f,np.int32);assert f.ndim==2 and f.shape[1]==3 and len(f)>0 and len(f)<=target
 n=int(np.sqrt(target//len(f)));assert n>=1
 outv=[];vf=[];vb=[];faces=[];parents=[];cache={}
 def vertex(key,pi,b):
  if key not in cache:
   cache[key]=len(outv);outv.append(b@v[f[pi]]);vf.append(pi);vb.append(b)
  return cache[key]
 for pi,tri in enumerate(f):
  nodes={}
  for i in range(n+1):
   for j in range(n+1-i):
    w=np.array([n-i-j,i,j]);on=np.flatnonzero(w)
    if len(on)==1:key=('v',int(tri[on[0]]))
    elif len(on)==2:
     a,b=on;ia,ib=int(tri[a]),int(tri[b]);key=('e',min(ia,ib),max(ia,ib),int(w[b] if ia<ib else w[a]))
    else:key=('f',pi,i,j)
    nodes[i,j]=vertex(key,pi,w/n)
  for i in range(n):
   for j in range(n-i):
    faces.append([nodes[i,j],nodes[i+1,j],nodes[i,j+1]]);parents.append(pi)
    if i+j<n-1:faces.append([nodes[i+1,j],nodes[i+1,j+1],nodes[i,j+1]]);parents.append(pi)
 assert len(faces)==len(f)*n*n
 def bary(pi,pos):
  t=v[f[pi]];e=np.stack((t[1]-t[0],t[2]-t[0]),axis=1);sol=np.linalg.lstsq(e,pos-t[0],rcond=None)[0];return np.asarray([1-sol.sum(),sol[0],sol[1]])
 remaining=target-len(faces)
 if remaining%2:
  ee,cnt=edges(np.asarray(faces));one=ee[cnt==1];assert len(one)>0,'need open patch boundary for odd refinement'
  edge=tuple(map(int,one[0]));idx=next(i for i,t in enumerate(faces) if all(x in t for x in edge));t=faces[idx];pi=parents[idx]
  for z in range(3):
   a,b,c=t[z],t[(z+1)%3],t[(z+2)%3]
   if set((a,b))==set(edge):break
  loc=(outv[a]+outv[b])*.5;mid=vertex(('boundary',a,b),pi,bary(pi,loc))
  faces[idx]=[a,mid,c];faces.append([mid,b,c]);parents.append(pi);remaining-=1
 # Centroid splitting is conforming: only interior edges created, original boundary untouched.
 # More samples on broad source triangles; no invented new silhouette detail.
 order=np.argsort(-area(np.asarray(outv),np.asarray(faces)),kind='stable')[:remaining//2]
 assert len(order)*2==remaining
 for i in order:
  aa,bb,cc=faces[i];pi=parents[i];pos=(outv[aa]+outv[bb]+outv[cc])/3
  mid=vertex(('centroid',int(i)),pi,bary(pi,pos));faces[i]=[aa,bb,mid];faces.extend([[bb,cc,mid],[cc,aa,mid]]);parents.extend([pi,pi])
 ov=np.asarray(outv,np.float64);of=np.asarray(faces,np.int32);par=np.asarray(parents,np.int32);vf=np.asarray(vf,np.int32);vb=np.asarray(vb,np.float64)
 assert len(of)==target and len(par)==target
 # Exact per-parent area preservation and independent source interpolation.
 sourcearea=area(v,f);microarea=area(ov,of);sums=np.bincount(par,weights=microarea,minlength=len(f));assert np.all(microarea>1e-15)
 err=float(np.max(abs(sums-sourcearea)));assert err<1e-11,(err,sourcearea.max())
 pred=np.einsum('ij,ijk->ik',vb,v[f[vf]]);assert np.max(np.linalg.norm(pred-ov,axis=1))<1e-9
 assert np.all(vb>=-1e-7) and np.all(vb<=1+1e-7) and np.allclose(vb.sum(1),1)
 es,ct=edges(of);orig_es,orig_ct=edges(f)
 # Boundary edges inherited; extra 1 if a boundary was split for parity.
 expected=int((orig_ct==1).sum())*n+int((target-len(f)*n*n)%2)
 assert int((ct==1).sum())==expected,(int((ct==1).sum()),expected)
 assert int((ct>2).sum())==int((orig_ct>2).sum())*n
 # Coverage as projected source primitives, same winding.
 q=ov[of];mnorm=np.cross(q[:,1]-q[:,0],q[:,2]-q[:,0]);t=v[f[par]];snorm=np.cross(t[:,1]-t[:,0],t[:,2]-t[:,0]);assert (np.einsum('ij,ij->i',mnorm,snorm)>0).all()
 meta=dict(base_triangles=len(f),subdivision_grid=n,collider_primitives=target,vertices=len(ov),actuation_points=target,source_area_m2=float(sourcearea.sum()),collider_area_m2=float(microarea.sum()),max_parent_area_abs_error_m2=err,min_collider_area_m2=float(microarea.min()),boundary_edges=int((ct==1).sum()),source_boundary_edges=int((orig_ct==1).sum()),nonmanifold_edges=int((ct>2).sum()),source_nonmanifold_edges=int((orig_ct>2).sum()),vertex_binding_max_error_m=float(np.max(np.linalg.norm(pred-ov,axis=1))))
 return ov,of,par,vf,vb,microarea,meta
def field(points,meta):
 """Artist-space controls: smile, brow lift, cheek rise; not anatomically calibrated."""
 p=np.asarray(points);eye=np.array(meta['eye']);chin=np.array(meta['chin']);w=max(.04,float(meta['eye_sep']));z=p[:,2];x=p[:,0];y=p[:,1]
 # smooth artistic masks around mouth corners, eyebrows and cheek zones, using authored face scale
 mouth=chin[2]+.32*(eye[2]-chin[2]);brow=eye[2]+.030;cheek=eye[2]-.030
 # use smooth falloff to keep boundary fixed, layer influence intentionally small for facial animation
 edge=np.clip((z-meta['zlo_m'])/.018,0,1)*np.clip((meta['zhi_m']-z)/.018,0,1)*np.clip((meta['ymax_m']-y)/.020,0,1)
 sm=np.exp(-((np.abs(x)-.34*w)/(.40*w))**2-((z-mouth)/.022)**2)*edge
 br=np.exp(-((np.abs(x)-.42*w)/(.60*w))**2-((z-brow)/.019)**2)*edge
 ch=np.exp(-((np.abs(x)-.68*w)/(.42*w))**2-((z-cheek)/.020)**2)*edge
 a=np.stack([sm,br,ch],axis=1)
 return np.clip(a,0,1)
DIRS=np.array([[0,-.001,.004],[0,0,.0035],[0,-.0015,.002]],np.float64)
def apply(v,f,areas,weights,controls,edits=None):
 """Centroid actuators are independent input records; shared vertices average local contributions.
 No force or physical failure, only constrained graphics displacement."""
 c=np.asarray(controls,np.float64);assert c.shape==(3,) and np.isfinite(c).all() and ((c>=-1)&(c<=1)).all()
 d=(weights*c[None,:])@DIRS
 if edits is not None:
  ids,offsets=edits;ids=np.asarray(ids);offsets=np.asarray(offsets,np.float64)
  assert ids.ndim==1 and offsets.shape==(len(ids),3) and np.all((ids>=0)&(ids<len(f))) and len(np.unique(ids))==len(ids)
  assert np.isfinite(offsets).all() and (np.linalg.norm(offsets,axis=1)<=.005).all()
  d[ids]+=offsets
 accum=np.zeros_like(v);den=np.zeros(len(v));w=areas
 for k in range(3):np.add.at(accum,f[:,k],d*w[:,None]);np.add.at(den,f[:,k],w)
 assert (den>0).all()
 out=v+accum/den[:,None];return out,out[f].mean(axis=1)
def build(data,meta):
 ov,of,par,vf,vb,ar,qa=tessellate(data['verts'],data['tri'])
 pts=ov[of].mean(1);w=field(pts,meta);assert len(pts)==TARGET and len(w)==TARGET and np.isfinite(w).all()
 rest,restpts=apply(ov,of,ar,w,[0,0,0]);assert np.array_equal(rest,ov) and np.array_equal(restpts,pts)
 i=len(of)//2;single,_=apply(ov,of,ar,w,[0,0,0],([i],[[.001,0,0]]));changed=np.flatnonzero((single!=ov).any(axis=1));assert set(changed.tolist())==set(of[i].tolist())
 results=[];displacements=[]
 for ctr in ([1,0,0],[0,1,0],[0,0,1],[.65,.45,.25]):
  p,a=apply(ov,of,ar,w,ctr);pp,aa=apply(ov,of,ar,w,ctr);assert np.array_equal(p,pp) and np.array_equal(a,aa)
  assert np.isfinite(p).all() and np.isfinite(a).all()
  # Verify no inverted microfacet relative to neutral patch in the ordinary artistic fixture.
  q=ov[of];t=p[of];n0=np.cross(q[:,1]-q[:,0],q[:,2]-q[:,0]);n1=np.cross(t[:,1]-t[:,0],t[:,2]-t[:,0]);dot=np.einsum('ij,ij->i',n0,n1)
  results.append(dict(controls=ctr,vertices_moved=int(np.count_nonzero((p!=ov).any(1))),actuators_moved=int(np.count_nonzero((a!=pts).any(1))),max_artist_offset_m=float(np.linalg.norm(p-ov,axis=1).max()),inverted_or_zero_faces=int((dot<=0).sum()),repeat_exact=True))
  displacements.append((p,a))
 qa['single_actuator_edit_moved_vertices']=int(len(changed));qa['expression_fixtures']=results
 qa['source_sha256']=meta['master_sha256'];qa['vertex_geometry_sha256']=sha(ov.astype('<f8').tobytes());qa['colliders_sha256']=sha(of.astype('<i4').tobytes());qa['actuation_points_sha256']=sha(pts.astype('<f8').tobytes());qa['actuation_weights_sha256']=sha(w.astype('<f8').tobytes())
 return dict(vertices=ov,faces=of,parents=par,vertex_parent=vf,vertex_bary=vb,areas=ar,points=pts,weights=w,poses=displacements,qa=qa)
if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('source',type=Path);p.add_argument('meta',type=Path);p.add_argument('--report',type=Path,required=True);a=p.parse_args();d=build(np.load(a.source),json.load(open(a.meta)));a.report.write_text(json.dumps(d['qa'],indent=2));print(json.dumps(d['qa'],indent=2))
