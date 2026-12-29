import bpy,sys,re
from mathutils import Vector
for n in ('Hackney-26t-split-RCV.blend','VEH-081.blend'):
 bpy.ops.wm.open_mainfile(filepath='/tmp/picc-cycle/input/'+n)
 print('FILE',n)
 for o in bpy.context.scene.objects:
  if o.type=='MESH' and re.search(r'wheel|tyre|tire|rim|hub|axle|bolt|nut|brake|mudguard|arch|steer|tread',o.name,re.I):
   v=[o.matrix_world@Vector(q) for q in o.bound_box];print(o.name,'parent',o.parent.name if o.parent else '-', 'center',[round((min(q[i] for q in v)+max(q[i] for q in v))/2,4) for i in range(3)],'size',[round(max(q[i] for q in v)-min(q[i] for q in v),4) for i in range(3)],'loc',tuple(round(x,4)for x in o.matrix_world.translation))
