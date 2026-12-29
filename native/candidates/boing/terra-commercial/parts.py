import bpy,re
from mathutils import Vector
for n in ('Hackney-26t-split-RCV.blend','VEH-081.blend'):
 bpy.ops.wm.open_mainfile(filepath='/tmp/picc-cycle/input/'+n)
 print('FILE',n)
 for o in bpy.context.scene.objects:
  if o.type=='EMPTY' and re.search('Wheel spin|rolling_hub|knuckle',o.name):print('OWNER',o.name,tuple(o.matrix_world.translation),o.parent.name if o.parent else '')
  if o.type=='MESH' and re.search('headlamp|headlight|front cab|cab shell|radiator|windshield|windscreen|steering wheel|^front|^rear|^driver|^brake disc|^tyre casing|radial pneumatic tyre|^axle beam',o.name,re.I):
   v=[o.matrix_world@Vector(q) for q in o.bound_box];print(o.name,'parent',o.parent.name if o.parent else '-', 'mid',[round((min(q[i] for q in v)+max(q[i] for q in v))/2,4) for i in range(3)])
