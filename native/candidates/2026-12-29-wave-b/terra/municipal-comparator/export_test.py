import bpy,os,struct,gzip,hashlib,json,math,numpy as np
from pathlib import Path
from collections import Counter
from mathutils import Vector
P=Path(__file__).resolve().parent
bpy.ops.wm.open_mainfile(filepath=str(P/'ElitePlus-18t-OL10N-Beta2.blend'));sc=bpy.context.scene
objects=sorted((o for o in sc.objects if o.type=='MESH'),key=lambda x:x.name);gate=bpy.data.objects['Controller | rear tailgate'];lift=bpy.data.objects['Controller | Beta lifter visual only']
assert len([o for o in sc.objects if ' outer casing' in o.name])==4 and len([o for o in sc.objects if ' twin casing' in o.name])==2
assert max(abs((sc.objects['Wheel pivot '+a].location-sc.objects['Wheel pivot '+b].location).x-3.25) for a,b in [('RL','FL'),('RR','FR')])<1e-5
out={};pose={}
for f in [1,25,49,74,96]:
 sc.frame_set(f);dg=bpy.context.evaluated_depsgraph_get();bpy.context.view_layer.update()
 nonstr=[];datum={};count=Counter();lo=np.full(3,np.inf);hi=np.full(3,-np.inf);dlo=lo.copy();dhi=hi.copy();records=[];filtered=0;worst=float('inf')
 centers=[]
 for o in objects:
  e=o.evaluated_get(dg);m=e.to_mesh(preserve_all_data_layers=True,depsgraph=dg);m.calc_loop_triangles()
  p=np.array([tuple(e.matrix_world@v.co)for v in m.vertices]);lo=np.minimum(lo,p.min(axis=0));hi=np.maximum(hi,p.max(axis=0))
  if not o.name.startswith('Mirror'):nonstr += [float(p[:,1].min()),float(p[:,1].max())]
  if o.name in ['Crowned cab roof','Driver platform','Passenger platform','Low entry step top at 495mm']:datum[o.name]=float(p[:,2].max())
  if o.name.startswith('OL10N smooth'):dlo=p.min(axis=0);dhi=p.max(axis=0)
  if o.name.startswith('Two lip carrier'):centers.append(p.mean(axis=0).tolist())
  if f not in [1,25,74]: e.to_mesh_clear();continue
  tris=np.array([list(t.vertices)for t in m.loop_triangles]);q=p[tris];norm=np.cross(q[:,1]-q[:,0],q[:,2]-q[:,0]);ar=np.linalg.norm(norm,axis=1);keep=ar>1.e-10;filtered+=int((~keep).sum());q=q[keep];norm=norm[keep];ar=ar[keep];worst=min(worst,ar.min());norm/=ar[:,None]
  axis=np.argmax(abs(norm),axis=1);uv=np.empty((len(q),3,2));# consistent metric planar coordinates, regenerated on evaluated bevels (no UV singularities)
  for k,axes in enumerate([(1,2),(0,2),(0,1)]):uv[axis==k]=q[axis==k][:,:,axes]
  assert np.all(np.isfinite(q))and np.all(np.abs((uv[:,1,0]-uv[:,0,0])*(uv[:,2,1]-uv[:,0,1])-(uv[:,2,0]-uv[:,0,0])*(uv[:,1,1]-uv[:,0,1]))>1e-12)
  mat=o.data.materials[0];role=mat['texmat_page'];rgb=list(mat['base_srgb255']);assert 66<=role<=77
  T=np.zeros(len(q),dtype=[('role','<u4'),('v','<f4',(3,11))]);assert T.dtype.itemsize==136;T['role']=role;v=T['v'];v[:,:,:3]=q[:,:,[0,2,1]];v[:,:,2]*=-1;v[:,:,3:5]=uv;v[:,:,5:8]=norm[:,None,[0,2,1]];v[:,:,7]*=-1;v[:,:,8:11]=rgb;records.append(T.tobytes());count[role]+=len(q)
  e.to_mesh_clear()
 pose[str(f)]=dict(width_without_mirror_proxies=max(nonstr)-min(nonstr),datum_heights_m=datum,bounds_min=lo.tolist(),bounds_max=hi.tolist(),body_bounds=[dlo.tolist(),dhi.tolist()],lift_centre=centers[0],gate_angle_deg=math.degrees(gate.rotation_euler.y),lift_angle_deg=math.degrees(lift.rotation_euler.y))
 if f in [1,25,74]:
  assert len(count)==12
  n=sum(count.values());raw=b'FXTRI02\0'+struct.pack('<I',n)+b''.join(records);blob=gzip.compress(raw,compresslevel=3,mtime=0)
  fd=os.getenv('TRI_'+str(f))
  if fd:
   with os.fdopen(int(fd),'wb',closefd=False)as outfd:outfd.write(blob)
  else:(P/f'pose-{f}.tri.gz').write_bytes(blob)
  out[str(f)]=dict(triangles=n,filtered_degenerate=filtered,geometric_area2_min=worst,role_triangles=dict(count),sha256=hashlib.sha256(raw).hexdigest())
assert abs(pose['1']['width_without_mirror_proxies']-2.250)<.001,pose['1']['width_without_mirror_proxies']
for key,n in [('Crowned cab roof',3.146),('Driver platform',.794),('Passenger platform',.849),('Low entry step top at 495mm',.495)]:
 assert abs(pose['1']['datum_heights_m'][key]-n)<.001,(key,pose['1']['datum_heights_m'][key],n)
assert len(set(v['triangles'] for v in out.values()))==1
at=lambda f,prop:np.array(pose[str(f)][prop])
assert max(abs(at(1,'bounds_min')-at(96,'bounds_min')))<1e-6 and max(abs(at(1,'lift_centre')-at(96,'lift_centre')))<1e-6
assert np.linalg.norm(at(1,'lift_centre')-at(25,'lift_centre'))>.35 and np.linalg.norm(at(1,'lift_centre')-at(74,'lift_centre'))>1.
assert abs(at(1,'bounds_min')[0])<.002 and abs(at(1,'bounds_max')[0]-7.842)<.002 and abs(at(1,'bounds_max')[2]-3.501)<.002
assert abs(at(1,'body_bounds')[1,1]-1.125)<.002 and abs(at(1,'body_bounds')[0,1]+1.125)<.002 and abs(at(1,'bounds_min')[2])<.001
json.dump(dict(blend_sha256=hashlib.sha256((P/'ElitePlus-18t-OL10N-Beta2.blend').read_bytes()).hexdigest(),mesh_objects=len(objects),mesh_groups=len(set(o.users_collection[0].name for o in objects)),source_primary='St Helier 2025 guide v6 page 17 only',native_streams=out,poses=pose,datum_notes='overall width includes unverified mirrors. Body width 2.250, length 7.842; bare-body page19 raised envelope is not a test target.'),open(P/'audit.json','w'),indent=2)
print('FRESH-OPEN ASSET TESTS PASSED',len(objects),{f:r['triangles']for f,r in out.items()})
