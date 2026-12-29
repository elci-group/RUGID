import bpy,math
from pathlib import Path
from mathutils import Vector as V
D=Path('/tmp/elbio-wave22-brome')
# Reconstruct deterministic editable source in RAM without writing a second .blend.
s=(D/'build.py').read_text().split("(D/'organ-manifest.json').write_text")[0]
exec(compile(s,str(D/'build.py'),'exec'))
assert root['asset_id']=='ELBIO-T017-V01'
nt=0
for o in root.all_objects:o.data.calc_loop_triangles();nt+=len(o.data.loop_triangles)
assert nt==50192
def obj(name,data,pos,target):
 o=bpy.data.objects.new(name,data);review.objects.link(o);o.location=pos;o.rotation_euler=(V(target)-o.location).to_track_quat('-Z','Y').to_euler();return o
def light(pos,target,w,size):
 d=bpy.data.lights.new('Area','AREA');d.energy=w;d.size=size;obj('Area',d,pos,target)
def camera(pos,target,scale):
 d=bpy.data.cameras.new('Review camera');d.type='ORTHO';d.ortho_scale=scale;scene.camera=obj('Review camera',d,pos,target)
world=bpy.data.worlds.new('Neutral backdrop');world.use_nodes=True;world.node_tree.nodes['Background'].inputs[0].default_value=(.23,.28,.30,1);world.node_tree.nodes['Background'].inputs[1].default_value=.45;scene.world=world
light((1.2,-1.1,1.7),(0,0,.34),220,1.0);light((-1.0,1.2,1.3),(0,0,.40),140,.8);light((1.1,.4,1.1),(0,0,.40),90,.7)
camera((1.1,-1.5,.66),(0,0,.27),.76)
scene.render.engine='CYCLES';scene.cycles.samples=18;scene.cycles.use_denoising=False;scene.cycles.max_bounces=4
scene.render.resolution_x=640;scene.render.resolution_y=850;scene.render.resolution_percentage=100;scene.render.image_settings.file_format='JPEG';scene.render.image_settings.quality=85
scene.render.filepath=str(D/'blender-whole.jpg');bpy.ops.render.render(write_still=True)
q=V((-.058,.03,.529));camera(q+V((.09,-.12,.045)),q,.15)
scene.render.resolution_x=800;scene.render.resolution_y=660;scene.render.filepath=str(D/'blender-macro.jpg');bpy.ops.render.render(write_still=True)
