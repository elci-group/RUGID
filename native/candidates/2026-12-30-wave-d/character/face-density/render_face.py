import bpy,sys,math,json
from pathlib import Path
from mathutils import Vector as V
D=Path(__file__).resolve().parent
p=next((D/'applied').glob('TEEF-H09-*.blend'));bpy.ops.wm.open_mainfile(filepath=str(p));sc=bpy.context.scene
ctrl=bpy.data.objects['H09 Facial art controls'];o=bpy.data.objects['H09 Facial collision mesh · 100000 facets'];po=bpy.data.objects['H09 Facial actuation points · 100000'];m=json.load(open(D/'H09-original.json'))
def place(n,data,pos,tgt):
 ob=bpy.data.objects.new(n,data);sc.collection.objects.link(ob);ob.location=pos;ob.rotation_euler=(V(tgt)-ob.location).to_track_quat('-Z','Y').to_euler();return ob
def light(n,p,tgt,energy,size):
 dat=bpy.data.lights.new(n,'AREA');dat.energy=energy;dat.size=size;return place(n,dat,p,tgt)
sc.world.use_nodes=True;sc.world.node_tree.nodes['Background'].inputs[0].default_value=(.18,.20,.24,1);sc.world.node_tree.nodes['Background'].inputs[1].default_value=.28
target=V((0,-.04,(m['chin'][2]+m['top'][2])*.5));cam=place('Review camera',bpy.data.cameras.new('Review camera'),target+V((0,-1.9,0)),target);cam.data.type='ORTHO';cam.data.ortho_scale=.34;sc.camera=cam
light('Key',target+V((.45,-.65,.6)),target,35,.8);light('Fill',target+V((-.5,-.55,.2)),target,14,.6);light('Rim',target+V((.3,.65,.5)),target,20,.6)
sc.render.engine='CYCLES';sc.cycles.samples=32;sc.cycles.use_denoising=False;sc.render.resolution_x=512;sc.render.resolution_y=512;sc.render.resolution_percentage=100;sc.render.image_settings.file_format='PNG'
def render(name):sc.render.filepath=str(D/name);bpy.ops.render.render(write_still=True)
render('H09-neutral.png')
for x,z in zip(['smile','brow_lift','cheek_raise'],[1.,.75,.65]):ctrl[x]=z
ctrl.update_tag();bpy.context.view_layer.update();render('H09-expression.png')
# Actual dense surface object and all 100,000 triangles, opaque technical shader.
for x in bpy.data.objects:
 if x.type=='MESH':x.hide_render=True
o.hide_render=False;o.hide_set(False)
mat=bpy.data.materials.new('Technical dense surface cyan');mat.use_nodes=True;nd=mat.node_tree.nodes;ln=mat.node_tree.links;nd.clear();out=nd.new('ShaderNodeOutputMaterial');mix=nd.new('ShaderNodeMixShader');a=nd.new('ShaderNodeBsdfPrincipled');a.inputs['Base Color'].default_value=(.02,.35,.43,1);a.inputs['Roughness'].default_value=.7;em=nd.new('ShaderNodeEmission');em.inputs['Color'].default_value=(.008,.04,.055,1);em.inputs['Strength'].default_value=.8;wire=nd.new('ShaderNodeWireframe');wire.use_pixel_size=True;wire.inputs['Size'].default_value=.35;ln.new(wire.outputs[0],mix.inputs[0]);ln.new(a.outputs[0],mix.inputs[1]);ln.new(em.outputs[0],mix.inputs[2]);ln.new(mix.outputs[0],out.inputs[0]);o.data.materials.append(mat)
cam.data.ortho_scale=.28;render('H09-collider.png')
