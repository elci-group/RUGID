"""Independent final Blender reopen proof for actual applied collider/point geometry."""
import bpy,sys,json,hashlib
from pathlib import Path
import numpy as np
from mathutils.bvhtree import BVHTree
from mathutils import Vector
D=Path(__file__).resolve().parent;sys.path.insert(0,str(D));from dense import build,TARGET,apply
C=['smile','brow_lift','cheek_raise']
def arr(me):a=np.empty(len(me.vertices)*3,np.float32);me.vertices.foreach_get('co',a);return a.reshape(-1,3)
def coords(o):
 dep=bpy.context.evaluated_depsgraph_get();ev=o.evaluated_get(dep);me=ev.to_mesh();a=arr(me);ev.to_mesh_clear();return a
for p in sorted((D/'applied').glob('*.blend')):
 i=p.name.split('-')[1];qa=json.load(open(D/'qa'/f'{i}.json'));assert hashlib.sha256(p.read_bytes()).hexdigest()==qa['actual_master_sha256']
 bpy.ops.wm.open_mainfile(filepath=str(p));root=bpy.data.objects[i+' Facial art controls'];mesh=bpy.data.objects[i+' Facial collision mesh · 100000 facets'];act=bpy.data.objects[i+' Facial actuation points · 100000']
 mesh.hide_set(False);act.hide_set(False)
 src=arr(mesh.data);f=np.array([x.vertices[:] for x in mesh.data.polygons],np.int32);pt=arr(act.data)
 assert len(f)==len(pt)==TARGET
 assert np.max(abs(src[f].mean(1)-pt))<4e-7
 skin=[o for o in bpy.data.objects if o.type=='MESH' and o.get('facial_dense_bound_vertices')]
 for ob in skin:ob.hide_set(False)
 bpy.context.view_layer.update();neutral={ob.name:coords(ob) for ob in skin}
 values=[.65,.45,.25];u=src.copy();w=pt.copy()
 for name,value in zip(C,values):
  root[name]=value
  for ob,a in [(mesh,u),(act,w)]:
   kb=ob.data.shape_keys.key_blocks[name];q=np.empty(len(kb.data)*3,np.float32);kb.data.foreach_get('co',q);q=q.reshape(-1,3);a+=value*(q-arr(ob.data))
 root.update_tag();bpy.context.view_layer.update()
 cp=coords(mesh);ap=coords(act)
 p_err=np.max(abs(cp-u));a_err=np.max(abs(ap-w));cent_err=float(np.max(abs(cp[f].mean(1)-ap)))
 assert p_err<5e-7 and a_err<5e-7 and cent_err<8e-7,(i,p_err,a_err,cent_err)
 result=[]
 for ob in skin:
  # Hidden LODs temporarily unhidden to evaluate actual deformation in each tier.
  base=neutral[ob.name];orig=arr(ob.data);cur=coords(ob);expected=np.zeros_like(orig)
  for n,value in zip(C,values):
   kb=ob.data.shape_keys.key_blocks['FacialDense '+n];a=np.empty(len(kb.data)*3,np.float32);kb.data.foreach_get('co',a);expected+=value*(a.reshape(-1,3)-orig)
  delta=np.linalg.norm(cur-base,axis=1);unbound=(expected==0).all(1);off=float(delta[unbound].max()) if unbound.any() else 0.;err=float(np.max(np.abs(cur-base-expected)))
  assert np.isfinite(delta).all() and delta.max()>0 and off<1e-6 and err<1e-6,(i,off,err)
  result.append(dict(lod=int(ob['lod']),vertices=len(base),vertices_moved=int((delta>5e-7).sum()),bound=int(ob['facial_dense_bound_vertices']),max_artist_delta_m=float(delta.max()),unbound_max_m=off,max_driver_delta_error_m=err))
 qa['evaluated_mesh_driver_max_error_m']=float(p_err);qa['evaluated_points_driver_max_error_m']=float(a_err);qa['evaluated_centroid_max_error_m']=cent_err;qa['evaluated_skin_driver_fixture']=result
 (D/'qa'/f'{i}.json').write_text(json.dumps(qa,indent=2));print('VERIFIED',i,float(p_err),float(a_err),cent_err,result,flush=True)
