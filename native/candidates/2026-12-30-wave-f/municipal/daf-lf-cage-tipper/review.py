import bpy,sys,os
from pathlib import Path
from mathutils import Vector
D=Path(__file__).resolve().parent;sys.path.insert(0,str(D));from pose import setpose
S=bpy.context.scene;cam=S.camera
bpy.ops.mesh.primitive_plane_add(size=200,location=(0,0,-.006));o=bpy.context.object;o.name='Studio floor not part of exported asset'
mat=bpy.data.materials.new('Stage charcoal');mat.diffuse_color=(.089,.104,.12,1);o.data.materials.append(mat)
S.cycles.samples=32;S.cycles.use_denoising=False;S.render.resolution_x=960;S.render.resolution_y=615
for name,coords,target,size,pose in [('front',(6.1,-6.9,3.46),(0,1.42,1.45),7.05,(0,0,0,0)),('tipping',(-6.8,-5.8,3.62),(0,1.5,2.09),8.50,(29,0,0,0)),('rear',(-5.85,8.45,3.8),(0,1.7,1.51),7.15,(0,0,0,0)),('unloading',(5.98,8.8,4.38),(0,2.0,1.4),7.45,(0,95,77,90))]:
 setpose(*pose);cam.location=coords;cam.rotation_euler=(Vector(target)-cam.location).to_track_quat('-Z','Y').to_euler();cam.data.ortho_scale=size;S.render.filepath=str(D/(name+'.jpg'));bpy.ops.render.render(write_still=True)
