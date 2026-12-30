"""Visual A/B of actual Blender model in the unchanged recorded 42° development pose.
The lower shell is isolated from the donor for clear review; transferred surfaces show source-owned change.
"""
import bpy,pathlib,sys,math,os
from mathutils import Vector
R=pathlib.Path(__file__).resolve().parent
mode=sys.argv[-1];s=bpy.context.scene
for o in s.objects:
 if o.type=='MESH':
  o.hide_render=not(o.name in ('Door.LowerSkin__12.0L','Door.Handle__02.4'))
 if o.type=='LIGHT':o.data.energy*=1.15
p=bpy.data.objects['Door.FL'];p.rotation_euler.z=math.radians(p['preview_open_deg']);bpy.context.view_layer.update()
target=(.015,1.0,.90);c=s.camera;c.location=(2.3,3.0,1.90);c.rotation_euler=(Vector(target)-c.location).to_track_quat('-Z','Y').to_euler();c.data.type='ORTHO';c.data.ortho_scale=1.31
s.cycles.samples=36;s.cycles.use_denoising=False;s.cycles.sample_clamp_indirect=.9;s.render.resolution_x=650;s.render.resolution_y=480;s.render.resolution_percentage=100;s.render.threads_mode='FIXED';s.render.threads=5;s.render.image_settings.file_format='PNG';s.render.filepath=str(R/('actual-'+mode+'.png'));bpy.ops.render.render(write_still=True)
