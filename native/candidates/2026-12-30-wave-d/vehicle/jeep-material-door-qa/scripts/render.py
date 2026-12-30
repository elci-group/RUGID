import bpy,math,pathlib,sys
from mathutils import Vector
R=pathlib.Path(__file__).resolve().parents[1];s=bpy.context.scene;c=s.camera;s.cycles.use_denoising=False;s.cycles.samples=26;s.cycles.sample_clamp_indirect=1.3;s.cycles.sample_clamp_direct=2.5;s.cycles.caustics_reflective=False;s.cycles.caustics_refractive=False;s.cycles.blur_glossy=1.0;s.render.resolution_x=768;s.render.resolution_y=480;s.render.threads_mode='FIXED';s.render.threads=6
mode=sys.argv[-1]
for ob in s.objects:
 if ob.type=='LIGHT': ob.data.size*=1.6;ob.data.size_y*=1.75;ob.data.energy*=.85
s.world.node_tree.nodes['Background'].inputs[1].default_value=.55
def view(loc,target,lens):
 c.location=loc;c.rotation_euler=(Vector(target)-c.location).to_track_quat('-Z','Y').to_euler();c.data.lens=lens
if mode=='beauty':view((4.5,3.47,1.83),(.04,.00,.92),36)
if mode=='opened':
 for n in ('FL','FR'):
  p=bpy.data.objects['Door.'+n];p.rotation_euler.z=math.radians(p['preview_open_deg'])
 if mode=='opened':view((4.75,4.12,2.8),(-.02,0,.85),41)
 else:view((-.98,2.36,1.65),(.35,.00,.86),43)
if mode=='cabin':
 for o in s.objects:
  if o.type=='MESH' and ('source_primitive' in o or 'depth_m' in o):
   o.hide_render=not(o.get('part_role','').startswith('Cabin.') or o.get('part_role','').startswith('Chassis.Sill'))
 view((2.75,2.50,2.12),(-.12,0,.78),40)
if mode=='cockpit':
 light=bpy.data.lights.new('Review only • cabin fill','POINT');light.energy=14;light.shadow_soft_size=.22;obj=bpy.data.objects.new('Review only • cabin fill',light);s.collection.objects.link(obj);obj.location=(.21,.05,1.33)
 view((.05,.29,1.30),(.81,.13,.93),19)
 c.data.clip_start=.025
if mode=='optic':view((2.7,1.18,1.3),(1.60,.47,1.0),66)
if mode=='rear':view((-4.25,-3.05,1.75),(-.17,0,.92),36)
if mode=='under':
 bpy.data.objects['Studio floor'].hide_render=True
 view((-.6,-1.0,-4.8),(0,0,.35),39)
if mode in ('optic-before','optic-after'):
 view((2.24,0.633,1.15),(1.620,.4066,.968),62)
 if mode=='optic-before':
  for o in s.objects:
   if o.get('authored_lamp_role'):o.hide_render=True
if mode=='cabin':
 for o in s.objects:
  if o.get('authored_lamp_role'):o.hide_render=True
s.cycles.samples=64 if mode in ('beauty','optic-after','optic-before') else 24;s.cycles.use_denoising=False;s.render.filepath=str(R/'proof'/('studio-'+mode+'.png'));bpy.ops.render.render(write_still=True)
