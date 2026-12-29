import bpy,sys
from pathlib import Path
for f in ['LimeBike-20inch.blend','Lime-bike-Gen4.blend','Lime-scooter-Gen4.blend','Hackney-26t-split-RCV.blend']:
 bpy.ops.wm.open_mainfile(filepath='/tmp/picc-cycle/input/'+f)
 print('MODEL',f)
 for o in bpy.context.scene.objects:
  if o.type=='MESH':print(o.name, 'PARENT',o.parent.name if o.parent else '-', 'N',len(o.data.polygons))
