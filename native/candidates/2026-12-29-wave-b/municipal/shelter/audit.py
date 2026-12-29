# Fresh-open Blender verification; no screenshots asserted until reviewed.
import bpy,json,os,math
from collections import Counter
from mathutils import Vector
root=os.path.dirname(os.path.abspath(__file__))
bpy.context.view_layer.update();dg=bpy.context.evaluated_depsgraph_get()
stats={}; invalid=0
for c in bpy.context.scene.collection.children:
 if c.name.startswith('Z_') or not c.name.startswith(tuple(x+'_' for x in 'ABCDE')):continue
 n=0;tri=0;roles=Counter();glass=[];displays=0;minz=999
 for o in c.objects:
  if o.type!='MESH':continue
  n+=1; role=o['texmat_role'];roles[role]+=1; assert o.data.materials[0]['texmat_role']==role
  e=o.evaluated_get(dg);m=e.to_mesh();m.calc_loop_triangles();tri+=len(m.loop_triangles)
  for t in m.loop_triangles:
   vs=[e.matrix_world@m.vertices[i].co for i in t.vertices]
   minz=min(minz,*[p.z for p in vs])
   a=(vs[1]-vs[0]).cross(vs[2]-vs[0]).length*.5
   if a<1e-12:invalid+=1
  e.to_mesh_clear()
  if role=='safety_glass':
   dims=sorted(o.dimensions)
   assert abs(dims[0]-.008)<1e-5 and dims[1]>.2
   assert o.data.materials[0]['transmission']==1.0
   glass.append([o.name,round(dims[0],5),round(dims[1],5),round(dims[2],5)])
  if 'surface_binding' in o:displays+=1
  assert role!='PMMA_optional'
 assert minz>=-1e-5, (c.name,minz)
 stats[c.name]={'meshes':n,'evaluated_triangles':tri,'roles':dict(roles),'glazing':glass,'dynamic_surfaces':displays}
assert invalid==0,invalid
print('FRESH_AUDIT',json.dumps(stats,sort_keys=True))
with open(os.path.join(root,'audit.json'),'w') as f:json.dump({'evaluated_degenerate_triangles':invalid,'variants':stats},f,indent=2)
# Render the saved model, not new procedural geometry.
s=bpy.context.scene;s.render.engine='CYCLES';s.cycles.samples=48;s.cycles.use_denoising=False
s.render.resolution_x=1400;s.render.resolution_y=500;s.render.resolution_percentage=100
s.render.filepath=os.path.join(root,'Review.jpg')
bpy.ops.render.render(write_still=True)
# show a closer view of the trial model inside the same saved scene
s.camera.location=(10.8,-7.5,4.9);s.camera.rotation_euler=(Vector((7.2,.1,1.45))-s.camera.location).to_track_quat('-Z','Y').to_euler();s.camera.data.ortho_scale=5.9
s.render.resolution_x=900;s.render.resolution_y=680;s.render.filepath=os.path.join(root,'Trial-detail.jpg')
bpy.ops.render.render(write_still=True)
