import bpy,sys,pathlib,math
from mathutils import Vector
s=bpy.context.scene;r=pathlib.Path(__file__).resolve().parents[1];c=s.camera;s.render.resolution_x=960;s.render.resolution_y=570;s.render.threads_mode='FIXED';s.render.threads=4;s.cycles.samples=56;s.cycles.use_denoising=False;s.cycles.sample_clamp_indirect=2.5;s.cycles.caustics_refractive=False;s.cycles.caustics_reflective=False
for name,loc,tar,lens in [('exterior',(5.8,4.3,2.65),(0,0,1.0),45),('rear',(-6.5,-4.3,2.6),(0,0,1.0),48),('cabin',(0.30,-0.23,1.62),(1.72,0.17,1.29),23)]:
 c.location=loc;c.rotation_euler=(Vector(tar)-c.location).to_track_quat('-Z','Y').to_euler();c.data.lens=lens;c.data.clip_start=.02
 if name=='cabin':
  lamp=bpy.data.lights.new('Interior review fill (not T2 hardware)','POINT');lamp.energy=45;lamp.shadow_soft_size=.22;o=bpy.data.objects.new('Review fill',lamp);s.collection.objects.link(o);o.location=(.59,0,1.78)
 s.render.filepath=str(r/'proof'/(name+'.jpg'));s.render.image_settings.file_format='JPEG';s.render.image_settings.quality=87;bpy.ops.render.render(write_still=True)
