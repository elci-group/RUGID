import bpy,numpy as np,hashlib,json
from pathlib import Path
P=Path(__file__).resolve().parent
H=lambda x:hashlib.sha256(x).hexdigest()
def read(p):
 bpy.ops.wm.open_mainfile(filepath=str(p/'ELBIO-T009-V01.blend'))
 root=next(c for c in bpy.data.collections if c.get('asset_id')=='ELBIO-T009-V01')
 manifest=json.load(open(p/'organ-manifest.json'));leaf=None;ms={}
 for o in sorted(root.all_objects,key=lambda o:o.name):
  m=o.data;m.calc_loop_triangles();co=np.array([tuple(o.matrix_world@v.co) for v in m.vertices],np.float32)
  xyz=co[np.array([tuple(t.vertices)for t in m.loop_triangles],np.int32)]
  uv=np.array([tuple(u.uv) for u in m.uv_layers['MetricUV'].data],np.float32)[np.array([tuple(t.loops)for t in m.loop_triangles],np.int32)]
  role=np.array([m.materials[t.material_index]['TexMat_role'] for t in m.loop_triangles],np.int32)
  ms[o.name]=H(xyz.tobytes()+uv.tobytes()+role.tobytes())
  if o.name.startswith('03 '):leaf=co
 return manifest,ms,leaf
a,ma,x=read(P/'base');b,mb,y=read(P/'lod')
assert len(ma)==len(mb)==7
assert all(ma[k]==mb[k] for k in ma if not k.startswith('03 '));assert next(ma[k] for k in ma if k.startswith('03 '))!=next(mb[k] for k in mb if k.startswith('03 '))
keys=['blade_vertex_start','blade_vertex_count']
n=0;maxerr=0
for p,q in zip(a['leaves'],b['leaves']):
 s,c=p[keys[0]],p[keys[1]];t,d=q[keys[0]],q[keys[1]]
 assert c%18==0 and d%6==0 and c//18==d//6
 ref=x[s:s+c].reshape(2,c//18,9,3)[:,:,[0,4,8],:];now=y[t:t+d].reshape(2,d//6,3,3)
 maxerr=max(maxerr,float(np.abs(ref-now).max()));n+=d
 for k in keys:del p[k];del q[k]
assert a==b,'organ identity or positions changed'
assert maxerr==0
out=dict(identical_non_lamina_meshes=6,exact_retained_lamina_vertices=n,max_vertex_delta_m=maxerr,source_organ_manifest_geometry_index_excluded_exact=True,source_and_lod_non_lamina_digests={k:ma[k]for k in ma if not k.startswith('03 ')})
(P/'independent.json').write_text(json.dumps(out,indent=2));print(json.dumps(out))
