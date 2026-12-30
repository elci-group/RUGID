"""Recovered original facial art surface, registered to the exact rebuilt character.
No internal/medical anatomy, damage mechanics or physical force model."""
import bpy,sys,json,hashlib
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree
import numpy as np
D=Path(__file__).resolve().parent;M=Path('/tmp/teef-character-rebuild-v02/masters');R=Path('/tmp/teef-character-rebuild-v02/reference')
ns={'__file__':str(R/'franchise.py')};exec((R/'franchise.py').read_text().split('def make(k):')[0],ns)
NAMES=['root']+sum([[n+'.'+s for n in ['upperarm01','lowerarm01','wrist','upperleg01','lowerleg01','foot']]+[f'finger{d}-{k}.{s}' for d in range(1,6) for k in range(1,4)] for s in ('L','R')],[])
def h(p):return hashlib.sha256(p.read_bytes()).hexdigest()
for k,p in enumerate(sorted(M.glob('*.blend'))):
 bpy.ops.wm.open_mainfile(filepath=str(p));id=p.name.split('-')[1];r=bpy.data.objects['HM08 original source reference • NOT weighted'];b=r.data.bones
 name,height,shape,outfit,hair,shoes,age,mass,strength,detail=ns['roster'][k];ethnicity,sex=shape.split('-');morph=ns['morph'];c=ns['base'].copy()+(1-age)*morph(shape+'-young')+age*morph(shape+'-old')+strength*morph('universal-'+sex+'-young-'+mass)
 for d,a in detail.items():c+=a*morph(d)
 for side in ('l','r'):
  for n,f in [(1,.46),(2,.65),(3,.45)]:c+=f*morph(side+'-eye-height'+str(n)+'-incr')
 vals=c[ns['bodyids'],1];sc=height/(vals.max()-vals.min());lo=vals.min();ske=ns['ske']
 def B(q):
  a=np.asarray(q);return np.stack([a[...,0]*sc,-a[...,2]*sc,(a[...,1]-lo)*sc],axis=-1)
 def j(n):return B(c[ske['joints'][n]].mean(0))
 src=np.array([j(ske['bones'][n]['head']) for n in NAMES[1:]])
 dest=np.array([tuple(b[n].head_local) for n in NAMES[1:]])
 off=(dest-src).mean(0);err=np.linalg.norm(dest-src-off,axis=1);assert err.max()<1e-6
 q=B(c)+off
 # Original authored quad/tri skin, only external front face patch. No torso or uncovered full body export.
 tris=[];parent=[]
 for i in ns['body_faces']:
  fa=ns['faces'][i]
  for v in range(1,len(fa)-1):tris.append([fa[0],fa[v],fa[v+1]]);parent.append((i,v-1))
 tris=np.array(tris,np.int32);parent=np.array(parent,np.int32);a=q[tris];cent=a.mean(1);area=np.linalg.norm(np.cross(a[:,1]-a[:,0],a[:,2]-a[:,0]),axis=1)/2
 chin=np.array(b['jaw'].tail_local);top=np.array(b['head'].tail_local);eye=(np.array(b['eye.L'].head_local)+np.array(b['eye.R'].head_local))/2;eye_sep=float(np.linalg.norm(np.array(b['eye.L'].head_local)-np.array(b['eye.R'].head_local)))
 zlo=chin[2]-.012;zhi=eye[2]+.58*(top[2]-eye[2]);ymax=float(b['head'].head_local.y)-.003
 ok=(cent[:,2]>=zlo)&(cent[:,2]<=zhi)&(cent[:,1]<=ymax)&(area>1e-12);a=a[ok];tri=tris[ok];parent=parent[ok]
 unique=np.unique(tri);compact=q[unique];remap=np.searchsorted(unique,tri);tree=BVHTree.FromPolygons(compact.tolist(),remap.tolist(),all_triangles=True)
 # Confirm which visible rebuilt skin vertices are aligned to the source surface. Covered skin is not forced onto the rendered mesh.
 ob=next(o for o in bpy.data.objects if o.type=='MESH' and o.get('semantic_role')=='skin' and o.get('lod')==0)
 v=np.array([v.co[:] for v in ob.data.vertices]);mask=(v[:,2]>=zlo)&(v[:,2]<=zhi)&(v[:,1]<=ymax)
 near=[]
 for pnt in v[mask]:
  hit=tree.find_nearest(Vector(pnt));near.append(hit[3])
 near=np.array(near)
 old=json.load(open(D/f'{id}-source.json'))
 meta=dict(id=id,master=p.name,master_sha256=h(p),source_base_sha256=h(R/'src/base.obj'),source_face_count=len(tri),source_face_area_m2=float(area[ok].sum()),registered_anchor_max_residual_m=float(err.max()),visible_rendered_face_vertices=int(mask.sum()),visible_to_original_surface_p95_m=float(np.percentile(near,95)),visible_to_original_surface_max_m=float(near.max()),visible_within_2mm=int((near<=.002).sum()),source_surfaces='original HM08 authored skin surface, registered to exact character master, no hidden model in live world; masked face source underlay art only',chin=chin.tolist(),eye=eye.tolist(),eye_sep=eye_sep,top=top.tolist(),zlo_m=float(zlo),zhi_m=float(zhi),ymax_m=float(ymax),current_rendered_patch_triangles=old['triangles'],original_to_current_source_area_ratio=float(area[ok].sum()/old['area_m2']))
 np.savez_compressed(D/f'{id}-original.npz',verts=compact.astype(np.float64),tri=remap,source_ids=unique,source_faces=parent)
 (D/f'{id}-original.json').write_text(json.dumps(meta,indent=2));print(id,len(tri),meta['visible_to_original_surface_p95_m'],meta['visible_to_original_surface_max_m'],meta['original_to_current_source_area_ratio'],flush=True)
