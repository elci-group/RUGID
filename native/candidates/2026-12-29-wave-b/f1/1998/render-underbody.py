import bpy,math
from mathutils import Vector
from pathlib import Path
D=Path(__file__).parent;f=D/'TEEF-F1-1998-Pistachio-Ink.blend'
bpy.ops.wm.open_mainfile(filepath=str(f));s=bpy.context.scene;s.frame_set(1)
bpy.data.objects['Stage ground'].hide_render=True
d=bpy.data.cameras.new('Underbody inspection camera');o=bpy.data.objects.new('Underbody inspection camera',d);s.collection.objects.link(o);o.location=(.25,0,-7);o.rotation_euler=(Vector((.25,0,.20))-o.location).to_track_quat('-Z','Y').to_euler();d.type='ORTHO';d.ortho_scale=5.1;s.camera=o
for j,pos in enumerate([(0,-1.9,-3.1),(0,1.9,-3.1)]):
 l=bpy.data.lights.new('Underbody area '+str(j),'AREA');l.energy=1050;l.size=4;o=bpy.data.objects.new(l.name,l);s.collection.objects.link(o);o.location=pos;o.rotation_euler=(Vector((0,0,.15))-o.location).to_track_quat('-Z','Y').to_euler()
s.render.resolution_x=1000;s.render.resolution_y=430;s.cycles.samples=36;s.render.filepath=str(D/'F1-1998-underbody.jpg');bpy.ops.render.render(write_still=True)
