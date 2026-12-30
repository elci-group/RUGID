import os,gzip,bpy,bmesh,numpy as np,struct,hashlib,json,math
from pathlib import Path
from collections import Counter
D=Path(__file__).resolve().parent;bpy.ops.wm.open_mainfile(filepath=str(D/'ELBIO-T009-V01.blend'))
root=bpy.data.collections['ELBIO-T009-V01 | fruiting hawthorn shoot'];obs=sorted(root.all_objects,key=lambda x:x.name)
assert len(obs)==7 and all(o.type=='MESH' for o in obs)
records=[];count=Counter();bounds=[];pieces=0;worstA=1;worstUV=1; total=0
for o in obs:
 m=o.data;bm=bmesh.new();bm.from_mesh(m);assert all(e.is_manifold and e.is_contiguous for e in bm.edges),(o.name,[(e.index,e.is_manifold,e.is_contiguous) for e in bm.edges if not e.is_manifold or not e.is_contiguous][:8]);assert bm.calc_volume(signed=True)>0,o.name
 unvisited=set(bm.verts);cc=0
 while unvisited:
  todo=[unvisited.pop()];cc+=1
  while todo:
   v=todo.pop()
   for e in v.link_edges:
    q=e.other_vert(v)
    if q in unvisited:unvisited.remove(q);todo.append(q)
 pieces+=cc;bm.free();m.calc_loop_triangles();c=np.array([tuple(o.matrix_world@v.co) for v in m.vertices],np.float32);bounds.extend((c.min(0),c.max(0)))
 assert c.size and np.isfinite(c).all();uv=np.array([tuple(x.uv) for x in m.uv_layers['MetricUV'].data],np.float32)
 ntri=len(m.loop_triangles)
 vids=np.array([t.vertices[:] for t in m.loop_triangles],np.int32); lids=np.array([t.loops[:] for t in m.loop_triangles],np.int32); mids=np.array([t.material_index for t in m.loop_triangles],np.int32)
 p=c[vids];U=uv[lids];nn=np.cross(p[:,1]-p[:,0],p[:,2]-p[:,0]);A=np.linalg.norm(nn,axis=1)
 dx=U[:,1]-U[:,0];dy=U[:,2]-U[:,0];UA=np.abs(dx[:,0]*dy[:,1]-dx[:,1]*dy[:,0])
 assert np.all(A>1e-14) and np.all(UA>1e-15) and np.isfinite(U).all(),(o.name,float(A.min()),float(UA.min()))
 worstA=min(worstA,float(A.min()));worstUV=min(worstUV,float(UA.min()))
 mids0=np.array([int(q['TexMat_role']) for q in m.materials]);roles=mids0[mids];assert np.all((roles>=71)&(roles<=77))
 for k,v in Counter(roles.tolist()).items():count[k]+=v
 palette=np.array([q.diffuse_color[:3] for q in m.materials]);linear=palette[mids];rgb=np.where(linear<.0031308,12.92*linear,1.055*linear**(1/2.4)-.055)*255
 norm=nn/A[:,None]
 buf=np.empty(ntri,dtype=[('role','<u4'),('pts','<f4',(3,11))]);buf['role']=roles
 w=buf['pts'];w[:,:,:3]=p[:,:,[0,2,1]];w[:,:,2]*=-1
 w[:,:,3:5]=U*100 # normalized period 1 cm, original MetricUV remains authored in metres
 w[:,:,5:8]=norm[:,None,[0,2,1]];w[:,:,7]*=-1;w[:,:,8:]=rgb[:,None,:]
 records.append(buf.tobytes())
 total+=len(m.loop_triangles)
raw=b'FXTRI02\0'+struct.pack('<I',total)+b''.join(records);packed=gzip.compress(raw,compresslevel=6,mtime=0)
if os.getenv('ELBIO_STREAM_FD'):
 with os.fdopen(int(os.getenv('ELBIO_STREAM_FD')),'wb',closefd=False) as f:f.write(packed)
else:(D/'fog.tri.gz').write_bytes(packed)
B=np.array(bounds);q={'asset_id':root['asset_id'],'mesh_objects':len(obs),'closed_consistent_manifold_components':pieces,'triangles':total,'roles':dict(count),'min_double_triangle_area_m2':worstA,'min_double_UV_area':worstUV,'aabb_min_m':B.min(0).tolist(),'aabb_max_m':B.max(0).tolist(),'native_stream_sha256':hashlib.sha256(raw).hexdigest(),'native_gzip_bytes':len(packed),'native_gzip_sha256':hashlib.sha256(packed).hexdigest(),'blend_sha256':hashlib.sha256((D/'ELBIO-T009-V01.blend').read_bytes()).hexdigest(),'native_uv_period_m':0.01,'declared_source':'fresh independent read of .blend, not build memory','note':'Closed individual external geometric organ volumes; no measured internal histology/cross sections.'}
print(json.dumps(q,indent=2));json.dump(q,open(D/'audit.json','w'),indent=2)
