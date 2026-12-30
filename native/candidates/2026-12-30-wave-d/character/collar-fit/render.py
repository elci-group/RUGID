import bpy,math
from pathlib import Path
from mathutils import Vector as V,Quaternion
P=Path(__file__).parent
src=Path('/tmp/teef-character-rebuild-v02/qa_and_render.py').read_text();exec(src[src.index('def apply_pose'):src.index('def coord')])
for label,path in [('before','/tmp/teef-character-rebuild-v02/masters/TEEF-H03-Leon-Rebuilt.blend'),('after',str(P/'TEEF-H03-Leon-Collar-Fit.blend'))]:
 bpy.ops.wm.open_mainfile(filepath=path)
 rig=bpy.data.objects['Runtime Rig · 43 exact transforms'];sc=bpy.context.scene
 sc.world.use_nodes=True;sc.world.node_tree.nodes['Background'].inputs[0].default_value=(.20,.22,.25,1);sc.world.node_tree.nodes['Background'].inputs[1].default_value=.32
 def place(n,data,pos,tgt):
  o=bpy.data.objects.new(n,data);sc.collection.objects.link(o);o.location=V(pos);o.rotation_euler=(V(tgt)-o.location).to_track_quat('-Z','Y').to_euler();return o
 def light(n,p,tgt,energy,size):
  dat=bpy.data.lights.new(n,'AREA');dat.energy=energy;dat.size=size;place(n,dat,p,tgt)
 light('Key',(2,-3,3),(0,0,1.1),240,2.6);light('Fill',(-2,-1.8,2),(0,0,1.15),105,2.5);light('Rim',(1,1.8,2.9),(0,0,1.2),230,2.3)
 cam=place('Review camera',bpy.data.cameras.new('Review camera'),(0,-3,1.5),(0,0,1.5));cam.data.type='ORTHO';sc.camera=cam
 sc.render.engine='CYCLES';sc.cycles.samples=40;sc.cycles.use_denoising=False;sc.cycles.max_bounces=4;sc.render.resolution_percentage=100;sc.render.image_settings.file_format='JPEG';sc.render.image_settings.quality=92
 for pose,tag,pos,target in [('idle','front',(.035,-2,1.51),(0,-.025,1.51)),('idle','rear',(.12,2,1.51),(0,.025,1.51)),('reach','reach',(.25,-2,1.52),(0,0,1.52))]:
  apply_pose(rig,pose);cam.location=V(pos);cam.rotation_euler=(V(target)-cam.location).to_track_quat('-Z','Y').to_euler();cam.data.ortho_scale=.36;sc.render.resolution_x=sc.render.resolution_y=460;sc.render.filepath=str(P/f'{label}-{tag}.jpg');bpy.ops.render.render(write_still=True)
