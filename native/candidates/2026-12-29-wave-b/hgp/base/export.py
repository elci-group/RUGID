import bpy,gzip,struct,math
from mathutils import Vector
p='/tmp/hackney-gp/LUMEN26.bin.gz'
dg=bpy.context.evaluated_depsgraph_get()
n=0
with gzip.open(p,'wb',compresslevel=6) as f:
 for ob in bpy.data.objects:
  if ob.type not in ('MESH','FONT','CURVE') or ob.name.startswith('Stage') or any('audit stage' in c.name for c in ob.users_collection):continue
  ev=ob.evaluated_get(dg);me=ev.to_mesh();me.calc_loop_triangles()
  for tri in me.loop_triangles:
   mat=me.materials[tri.material_index] if len(me.materials) else None
   color=mat.diffuse_color[:3] if mat else (.2,.2,.2)
   rgb=[round(max(0,min(1,v))**(1/2.2)*255) for v in color];role=255
   for i in tri.vertices:
    v=ev.matrix_world@me.vertices[i].co
    f.write(struct.pack('<fffBBBB',-v.y,v.z,v.x,*rgb,role))
   n+=1
  ev.to_mesh_clear()
print('EXPORTED TRIANGLES',n)
