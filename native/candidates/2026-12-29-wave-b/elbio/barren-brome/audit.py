import os,gzip,bpy,bmesh,numpy as np,struct,hashlib,json,math
from pathlib import Path
from collections import Counter
D=Path('/tmp/elbio-wave22-brome');bpy.ops.wm.open_mainfile(filepath=str(D/'ELBIO-T017-V01.blend'))
root=bpy.data.collections['ELBIO-T017-V01 | flowering barren brome'];obs=sorted(root.all_objects,key=lambda x:x.name)
assert len(obs)==4 and all(o.type=='MESH' for o in obs)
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
 for t in m.loop_triangles:
  p=c[list(t.vertices)];U=uv[list(t.loops)];n=np.cross(p[1]-p[0],p[2]-p[0]);a=float(np.linalg.norm(n));u=abs(float(np.cross(U[1]-U[0],U[2]-U[0])));assert a>1e-14 and u>1e-10 and np.isfinite(U).all(),(o.name,a,u)
  worstA=min(worstA,a);worstUV=min(worstUV,u)
  role=int(m.materials[t.material_index]['TexMat_role']); assert 71<=role<=77
  color=m.materials[t.material_index].diffuse_color[:3];rgb=[255*(12.92*x if x<.0031308 else 1.055*x**(1/2.4)-.055) for x in color]
  n/=a;w=np.empty((3,11),dtype='<f4');w[:,:3]=p[:,[0,2,1]];w[:,2]*=-1;w[:,3:5]=U;w[:,5:8]=n[None,[0,2,1]];w[:,7]*=-1;w[:,8:]=rgb
  records.append(struct.pack('<I',role)+w.tobytes());count[role]+=1
 total+=len(m.loop_triangles)
raw=b'FXTRI02\0'+struct.pack('<I',len(records))+b''.join(records);packed=gzip.compress(raw,compresslevel=6,mtime=0)
if os.getenv('ELBIO_STREAM_FD'):
 with os.fdopen(int(os.getenv('ELBIO_STREAM_FD')),'wb',closefd=False) as f:f.write(packed)
else:(D/'brome.tri.gz').write_bytes(packed)
B=np.array(bounds);q={'asset_id':root['asset_id'],'mesh_objects':len(obs),'closed_consistent_manifold_components':pieces,'triangles':total,'roles':dict(count),'min_double_triangle_area_m2':worstA,'min_double_UV_area':worstUV,'aabb_min_m':B.min(0).tolist(),'aabb_max_m':B.max(0).tolist(),'native_stream_sha256':hashlib.sha256(raw).hexdigest(),'native_gzip_bytes':len(packed),'native_gzip_sha256':hashlib.sha256(packed).hexdigest(),'blend_sha256':hashlib.sha256((D/'ELBIO-T017-V01.blend').read_bytes()).hexdigest(),'declared_source':'fresh independent read of .blend, not build memory','note':'Closed individual external geometric organ volumes; no measured internal histology/cross sections.'}
print(json.dumps(q,indent=2));json.dump(q,open(D/'audit.json','w'),indent=2)
