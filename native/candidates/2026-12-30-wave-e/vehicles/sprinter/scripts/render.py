import bpy,sys,pathlib,math
from mathutils import Vector
R=pathlib.Path(__file__).resolve().parents[1];s=bpy.context.scene;c=s.camera;s.render.resolution_x=860;s.render.resolution_y=500;s.render.threads_mode='FIXED';s.render.threads=4;s.cycles.samples=40;s.cycles.use_denoising=False;s.cycles.sample_clamp_indirect=2.5;s.cycles.caustics_refractive=False;s.cycles.caustics_reflective=False
def view(loc,t,lens):
 c.location=loc;c.rotation_euler=(Vector(t)-c.location).to_track_quat('-Z','Y').to_euler();c.data.lens=lens
for mode in (('driver',) if '--driver-only' in sys.argv else ('exterior','doors','driver')):
 if mode=='exterior':view((7.2,5.4,3.6),(0,0,1.2),35)
 if mode=='doors':
  for side,angle in [('Left',-40),('Right',40)]:bpy.data.objects['Door.'+side].rotation_euler.z=math.radians(angle)
  view((6.6,5.9,2.6),(.03,0,1.18),36)
 if mode=='driver':
  view((.96,.59,1.68),(1.64,-.04,1.25),20);c.data.clip_start=.02;lamp=bpy.data.lights.new('Unbound studio cabin fill','POINT');lamp.energy=22;lamp.shadow_soft_size=.18;obj=bpy.data.objects.new('Studio fill (not model)',lamp);s.collection.objects.link(obj);obj.location=(1.18,.03,1.81)
 s.render.filepath=str(R/'proof'/(mode+'.jpg'));s.render.image_settings.file_format='JPEG';s.render.image_settings.quality=90;bpy.ops.render.render(write_still=True)
