import bpy,numpy as np,sys,hashlib,gzip,struct,json,math,collections
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree
D=Path(__file__).resolve().parent;sys.path.insert(0,str(D));from pose import setpose
O=bpy.data.objects;S=bpy.context.scene
mesh=[o for o in sorted(S.objects,key=lambda x:x.name)if o.type=='MESH'];poses=[('stowed',0,0,0,0),('tip',29,0,0,0),('open',0,95,77,90)]
curves=[];refs={}
def extract(posespec):
 name,tip,barn,link,blade=posespec;ram=setpose(tip,barn,link,blade)
 deps=bpy.context.evaluated_depsgraph_get();records=[];bound=[];roles=collections.Counter();skip=0;uvmin=1.;sig=hashlib.sha256();byo={};offset=0;jointsets=collections.Counter()
 for o in mesh:
  e=o.evaluated_get(deps);m=e.to_mesh();m.calc_loop_triangles();M=np.array(o.matrix_world)
  xyz=np.empty(len(m.vertices)*3,dtype=np.float32);m.vertices.foreach_get('co',xyz);xyz=xyz.reshape((-1,3));glob=xyz@M[:3,:3].T+M[:3,3]
  box=glob.min(axis=0),glob.max(axis=0);bound.append(box)
  if o.parent:jointsets[o.parent.name]+=1
  tt=np.empty(len(m.loop_triangles)*3,dtype=np.int32);m.loop_triangles.foreach_get('vertices',tt);idx=tt.reshape(-1,3);p=glob[idx];pm=xyz[idx].astype(np.float64)
  nm=np.cross(pm[:,1]-pm[:,0],pm[:,2]-pm[:,0]);ng=np.cross(p[:,1]-p[:,0],p[:,2]-p[:,0]);area=np.linalg.norm(ng,axis=1);keep=area>1e-10;skip+=np.count_nonzero(~keep);idx=idx[keep];p=p[keep];pm=pm[keep];nm=nm[keep];ng=ng[keep]/area[keep,None];axes=np.abs(nm).argmax(axis=1);UV=np.empty((len(ng),3,2)); 
  for ax in range(3):
   sel=axes==ax;UV[sel]=pm[sel][:,:,[k for k in range(3) if k!=ax]]
  uvarea=np.abs((UV[:,1,0]-UV[:,0,0])*(UV[:,2,1]-UV[:,0,1])-(UV[:,1,1]-UV[:,0,1])*(UV[:,2,0]-UV[:,0,0]));assert np.all(uvarea>0),(o.name,uvarea.min());uvmin=min(uvmin,uvarea.min(initial=1))
  mat=m.materials[0];role=mat['texmat_role'];assert role==o['texmat_role'] and 71<=role<=77
  assert m.uv_layers.active is not None,(o.name,'source mesh missing UV layer')
  t=np.empty((len(idx),3,11),dtype='<f4');t[:,:,:3]=p[:,:,[0,2,1]];t[:,:,2]*=-1;t[:,:,3:5]=UV;t[:,:,5:8]=ng[:,None,[0,2,1]];t[:,:,7]*=-1;t[:,:,8:11]=np.array(mat['sRGB'])[None,None,:]
  rr=np.empty((len(t),),dtype=[('role','<u4'),('v','<f4',(3,11))]);rr['role']=role;rr['v']=t;records.append(rr.tobytes());roles[mat.name]+=len(t)
  part=sig.copy();sig.update(o.name.encode()+idx.tobytes()+bytes([role]))
  byo[o.name]={'first':offset,'count':len(t),'parent':o.parent.name if o.parent else 'fixed'};offset+=len(t)
  e.to_mesh_clear()
 if name=='stowed':(D/'primitive-ranges.json').write_text(json.dumps(byo,indent=2))
 raw=b'FXTRI02\0'+struct.pack('<I',sum(roles.values()))+b''.join(records)
 (D/f'{name}.mesh.gz').write_bytes(gzip.compress(raw,compresslevel=3,mtime=0))
 bounds=np.array(bound)
 return dict(pose=posespec,source_mesh_count=len(mesh),native_triangles=sum(roles.values()),material_triangles=dict(roles),degenerate_omitted=int(skip),min_uv_area=uvmin,bounds_m=[bounds[:,0,:].min(axis=0).tolist(),bounds[:,1,:].max(axis=0).tolist()],role_topology_sha256=sig.hexdigest(),raw_sha256=hashlib.sha256(raw).hexdigest(),moving_meshes=dict(jointsets),ram_proxy_length_m=ram)
for pose in poses:curves.append(extract(pose))
assert len(set(q['role_topology_sha256']for q in curves))==1
# Source-bound sampled clearance tests. Include named structural and moving groups.
grp=lambda prefix:[o for o in mesh if o.name.startswith(prefix)]
tests=[];allpairs=0;narrow=0
def geo(o,d):
 e=o.evaluated_get(d);m=e.to_mesh();vs=[e.matrix_world@v.co for v in m.vertices];faces=[list(p.vertices) for p in m.polygons];e.to_mesh_clear();a=np.array(vs);return (a.min(axis=0),a.max(axis=0),vs,faces)
def check(label,left,right,d):
 global allpairs,narrow
 obs={o.name:geo(o,d)for o in left+right};bvh={};hit=[]
 for a in left:
  for b in right:
   if a==b:continue
   allpairs+=1;A=obs[a.name];B=obs[b.name]
   if np.any(A[0]>B[1]+1e-7) or np.any(B[0]>A[1]+1e-7):continue
   narrow+=1
   for n,x in [(a.name,A),(b.name,B)]:
    if n not in bvh:bvh[n]=BVHTree.FromPolygons(x[2],x[3])
   overlaps=bvh[a.name].overlap(bvh[b.name])
   if overlaps:hit.append([a.name,b.name,len(overlaps)])
 return [label,hit]
bedgrp=grp('Steel bed pan')+grp('Rolled side lower section')+grp('Cage box-section pillar')
fixed=grp('Crowned cab roof')+grp('Back wall lower')+grp('Rear glass header')+grp('Longitudinal C frame')+grp('Arched wheel mudguard')
left=[o for o in mesh if o.parent and o.parent.name=='02 Barn L Z hinge' and not 'hinge knuckle' in o.name]
right=[o for o in mesh if o.parent and o.parent.name=='02 Barn R Z hinge' and not 'hinge knuckle' in o.name]
for mode,arr in [('tip',np.linspace(0,29,13)),('door',np.linspace(0,95,13)),('lift',np.linspace(0,1,13))]:
 for a in arr:
  pose=(a,0,0,0)if mode=='tip'else ((0,a,88,90) if mode=='door'else (0,0,max(0,2*a-1)*77,min(1,2*a)*90));setpose(*pose);d=bpy.context.evaluated_depsgraph_get()
  if mode=='tip':r=[check('bed vs cab/frame/mudguards',bedgrp,fixed,d)]
  elif mode=='door':r=[check('leaf vs peer',left,right,d),check('leaves vs blade',left+right,grp('Extruded dump-over blade'),d)]
  else:r=[check('blade vs bed, rear lamp and rail',grp('Extruded dump-over blade'),grp('Steel bed pan')+grp('Rear lamp cradle')+grp('Rear underrun bar'),d)]
  tests.append([mode,float(a),r])
# Inject a deliberate intersecting fixture into one isolated audit pose; ensure BVH catches it.
setpose(); testobj=O['Extruded dump-over blade']; L0=testobj.location.copy();testobj.location.y-=.36;testobj.location.z-=.16;bpy.context.view_layer.update(); neg=check('injected blade into bed pan',[testobj],grp('Steel bed pan'),bpy.context.evaluated_depsgraph_get())
assert neg[1],neg;testobj.location=L0;bpy.context.view_layer.update()
setpose(0,95,77,90);de=bpy.context.evaluated_depsgraph_get();ba=geo(testobj,de);blade_floor=float(ba[0][2]);blade_hi=float(ba[1][2]);assert .0<blade_floor<.10 and blade_hi-blade_floor<.13,(blade_floor,blade_hi)
setpose()
res={'loaded_platform_bottom_m':blade_floor,'loaded_platform_top_m':blade_hi,'negative_control':neg,'source_sha256':hashlib.sha256((D/'TEEF-DAF-LF-Caged-Tipper.blend').read_bytes()).hexdigest(),'wheelbase_m':(O['Rear L.hub'].location-O['Front L.hub'].location).y,'poses':curves,'sampled_pose_count':len(tests),'pair_tests':allpairs,'narrow_tests':narrow,'surface_intersections':sum(len(hit) for _,_,q in tests for label,hit in q),'tests':tests,'note':'Named non-adjacent mesh pairs only, sampled BVH surface overlap; not complete continuous all-part/mechanical interference qualification. Export uses stable dominant-plane metre UVs from local source mesh.'};(D/'geometry-qa.json').write_text(json.dumps(res,indent=2));print('RESULT',res['source_sha256'],res['wheelbase_m'],[(q['native_triangles'],q['degenerate_omitted'])for q in curves],allpairs,narrow,res['surface_intersections']);print('HITS',[(a,b,c)for a,b,c in tests if any(len(q)>0 for label,q in c)][:3])
