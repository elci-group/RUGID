import bpy,math,json,hashlib,numpy as np,bmesh
from pathlib import Path
from mathutils import Vector as V,Quaternion
from mathutils.bvhtree import BVHTree
P=Path(__file__).parent;source=Path('/tmp/teef-character-rebuild-v02/qa_and_render.py').read_text()
exec(source[source.index('def apply_pose'):source.index('def coord')])
def digest(obj):
 m=obj.data;bits=np.array([v.co[:] for v in m.vertices],np.float32).tobytes()
 for uv in m.uv_layers:bits+=np.array([v.uv[:] for v in uv.data],np.float32).tobytes()
 bits+=str([p.vertices[:] for p in m.polygons]).encode();bits+=str([[(g.group,g.weight) for g in v.groups] for v in m.vertices]).encode();bits+=str([m.name for m in obj.data.materials]).encode()
 for a in m.attributes:
  if a.name in ('source_face','source_vertex'):bits+=str([x.value for x in a.data]).encode()
 return hashlib.sha256(bits).hexdigest()
def images():return {i.name:hashlib.sha256(i.packed_file.data).hexdigest() for i in bpy.data.images if i.packed_file}
bpy.ops.wm.open_mainfile(filepath=str(P/'TEEF-H03-Leon-Collar-Fit.blend'))
old_images=images()
old={o.name:digest(o) for o in bpy.data.objects if o.type=='MESH' and o.get('lod') is not None}
bpy.ops.wm.open_mainfile(filepath=str(P/'TEEF-H03-Leon-Collar-Band.blend'))
rig=bpy.data.objects['Runtime Rig · 43 exact transforms'];obs=[o for o in bpy.data.objects if o.type=='MESH' and o.get('lod') is not None]
assert all(digest(bpy.data.objects[n])==v for n,v in old.items())
assert images()==old_images
new=[o for o in obs if o.name not in old];assert all(o.get('authored_fit') for o in new)
for o in new:
 bm=bmesh.new();bm.from_mesh(o.data);assert all(e.is_manifold and e.is_contiguous for e in bm.edges);assert bm.calc_volume()>0;bm.free()
 m=o.data;m.calc_loop_triangles();assert all(t.area>1e-12 for t in m.loop_triangles)
 for t in m.loop_triangles:
  for uv in m.uv_layers:
   a,b,c=(uv.data[i].uv for i in t.loops);u=b-a;v=c-a;assert abs(u.x*v.y-u.y*v.x)>1e-12
 for v in m.vertices:assert abs(sum(g.weight for g in v.groups)-1)<1e-6
qa={}
for p in ['idle','walk','run','sit','reach','reach_left','shoulder_twist']:
 apply_pose(rig,'idle' if p in ('reach_left','shoulder_twist') else p)
 if p in ('reach_left','shoulder_twist'):
  for side,s in [('L',1),('R',-1)]:
   b=rig.pose.bones['upperarm01.'+side];axis=V((1,0,0)) if p=='reach_left' else V((0,0,1))
   local=(b.bone.matrix_local.to_3x3().inverted()@axis).normalized();b.rotation_quaternion=Quaternion(local,math.radians(-50 if p=='reach_left' and side=='L' else (12*s if p=='shoulder_twist' else -8)))
  bpy.context.view_layer.update()
 def tr(o):
  ev=o.evaluated_get(bpy.context.evaluated_depsgraph_get());m=ev.to_mesh();m.calc_loop_triangles();c=[v.co[:] for v in m.vertices];assert np.isfinite(c).all();b=BVHTree.FromPolygons(c,[t.vertices[:] for t in m.loop_triangles],all_triangles=True);ev.to_mesh_clear();return b
 for o in new:
  s=next(x for x in obs if x.get('lod')==o['lod'] and x.get('semantic_role')=='skin')
  qa.setdefault(p,{})[o['lod']]=len(tr(s).overlap(tr(o)))
print(qa)
(P/'band-qa.json').write_text(json.dumps(dict(old_meshes_exact=len(old),packed_images_exact=len(old_images),new_objects=len(new),pose_band_skin_intersection_candidates=qa,scope='Added band only; all prior fit mesh signatures exact. Ordinary pose fixture only. No independent neck rig.'),indent=1))
