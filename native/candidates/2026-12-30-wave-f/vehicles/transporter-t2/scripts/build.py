import bpy,sys,pathlib,math,json
from mathutils import Vector,Matrix
R=pathlib.Path(__file__).resolve().parents[1];sys.path.insert(0,str(R/'scripts'));from owners import *
bpy.ops.wm.read_factory_settings(use_empty=True);s=bpy.context.scene
D,G=load();bpy.ops.import_scene.gltf(filepath=str(R/'work/vehicle.volkswagen.t2.gltf'))
materials={m['name']:bpy.data.materials.get(m['name']) for m in D['materials']}
for o in list(bpy.data.objects):bpy.data.objects.remove(o,do_unlink=True)
for mesh in list(bpy.data.meshes):
 if not mesh.users:bpy.data.meshes.remove(mesh)
def coll(name):
 c=bpy.data.collections.new(name);s.collection.children.link(c);return c
car=coll('01 | C0271 T2 • editable');ref=coll('02 | source optical references • not simultaneously rendered');ref.hide_render=True;ref.hide_viewport=True;opt=coll('03 | designed internal optical interfaces');studio=coll('90 | studio • excluded from runtime')
def empty(name,loc):
 o=bpy.data.objects.new(name,None);car.objects.link(o);o.location=loc;o.empty_display_size=.07;return o
roots={'Body':empty('Body',(0,0,0))}
for n in D['nodes']:
 if n['name'].startswith(('Wheel_','Door_')):
  name=n['name'].replace('_','.').replace('Door.L','Door.Left').replace('Door.R','Door.Right');o=empty(name,bxyz(n['translation']));o['pivot_source']=n['name'];roots[name]=o
root=roots['Body'];root['blueprint']='vehicle.volkswagen.t2';root['provenance']='CARLA Team/Computer Vision Center, ThreeMojo glTF port, CC BY 4.0';root['scope']='Four source wheel pivots, left-hand-drive Volkswagen T2 family. No exact trim/market, mechanical door or safety certification. Studio excluded.'
def matnew(n):
 m=bpy.data.materials.new(n);m.use_nodes=True;ns=m.node_tree.nodes;ns.clear();out=ns.new('ShaderNodeOutputMaterial');out.location=(640,70);return m,ns,m.node_tree.links,out
def principled(ns,loc,label,color,rough,metal=0):
 p=ns.new('ShaderNodeBsdfPrincipled');p.label=label;p.location=loc;p.inputs['Base Color'].default_value=(*color,1);p.inputs['Roughness'].default_value=rough;p.inputs['Metallic'].default_value=metal;return p
def plain(n,c,r,m=0):
 mat,ns,links,o=matnew(n);p=principled(ns,(0,60),n,c,r,m);links.new(p.outputs[0],o.inputs[0]);return mat,p
paint,ns,links,out=matnew('TM | Tidepool teal · substrate / primer / metallic base / clearcoat');paint['stack_um']='substrate:illustrative metal sheet, exact material not verified; primer:30; base:18; clearcoat:45 (design values, not VW data)';paint['binding']='CARLA TransporterT2 source MI_Exterior_VolkswagenT2 only'
base=principled(ns,(-120,230),'02 | metallic pigment + 03 | clearcoat',(.043,.335,.325),.29,.60);base.inputs['Coat Weight'].default_value=1;base.inputs['Coat Roughness'].default_value=.095;base.inputs['Coat IOR'].default_value=1.51
pr=principled(ns,(-120,-60),'01 | exposed primer',(.17,.18,.18),.66)
steel=principled(ns,(-120,-330),'00 | exposed sheet',(.66,.69,.71),.28,.93)
wear=ns.new('ShaderNodeValue');wear.name='Wear through primer';wear.label='Substrate exposure • 0 intact';wear.location=(-600,-220)
chip=ns.new('ShaderNodeValue');chip.name='Coating loss';chip.label='Coating loss • 0 intact';chip.location=(-600,170);wear.outputs[0].default_value=chip.outputs[0].default_value=0
mix=ns.new('ShaderNodeMixShader');mix.location=(110,-90);links.new(wear.outputs[0],mix.inputs[0]);links.new(pr.outputs[0],mix.inputs[1]);links.new(steel.outputs[0],mix.inputs[2]);mix2=ns.new('ShaderNodeMixShader');mix2.location=(390,140);links.new(chip.outputs[0],mix2.inputs[0]);links.new(base.outputs[0],mix2.inputs[1]);links.new(mix.outputs[0],mix2.inputs[2]);links.new(mix2.outputs[0],out.inputs[0])
glass,pg=plain('TM | automotive glass · air interfaces + bulk tint',(.955,.988,.974),.023);pg.inputs['Transmission Weight'].default_value=1;pg.inputs['IOR'].default_value=1.52;glass.diffuse_color=(.12,.25,.26,.19)
vg=glass.node_tree.nodes.new('ShaderNodeVolumeAbsorption');vg.label='Beer–Lambert • game tint';vg.location=(10,-170);vg.inputs['Color'].default_value=(.54,.85,.74,1);vg.inputs['Density'].default_value=8;glass.node_tree.links.new(vg.outputs[0],next(n for n in glass.node_tree.nodes if n.type=='OUTPUT_MATERIAL').inputs['Volume'])
def inter(label,eta):
 m,ns,l,o=matnew(label);b=ns.new('ShaderNodeBsdfGlass');b.inputs['IOR'].default_value=eta;b.inputs['Roughness'].default_value=.002;l.new(b.outputs[0],o.inputs[0]);m['interface_ratio']=eta;return m
interfaces=[inter('TM | windscreen · glass to interlayer (relative IOR)',1.48/1.52),inter('TM | windscreen · interlayer to glass (relative IOR)',1.52/1.48)]
film_bond=inter('TM | traffic tint-film bond · glass to carrier',1.49/1.52)
film_exit=inter('TM | traffic tint-film carrier · cabin-side exit',1.49)
film_exit['stack_thickness_m']=.000025;film_exit['nominal_absorption_per_m_rgb']=[750.,220.,390.];film_exit['note']='Fictional game finish, not a factory film or measured optical stack. Blender branch uses normal-path tint; CPU probe resolves Snell path.'
for n in film_exit.node_tree.nodes:
 if n.type=='BSDF_GLASS':n.inputs['Color'].default_value=tuple(math.exp(-v*.000025) for v in (750.,220.,390.))+(1.,)
poly,pp=plain('TM | headlamp · clear moulded lens',(.975,.987,1),.035);pp.inputs['Transmission Weight'].default_value=1;pp.inputs['IOR'].default_value=1.58
seat,pp=plain('TM | cabin · anthracite woven cloth',(.068,.080,.087),.77);pp.inputs['Sheen Weight'].default_value=.28
ns=seat.node_tree.nodes;nt=ns.new('ShaderNodeTexNoise');nt.inputs['Scale'].default_value=320;nt.inputs['Detail'].default_value=1.5;b=ns.new('ShaderNodeBump');b.inputs['Strength'].default_value=.12;b.inputs['Distance'].default_value=.00065;seat.node_tree.links.new(nt.outputs['Fac'],b.inputs['Height']);seat.node_tree.links.new(b.outputs[0],pp.inputs['Normal'])
dark,p=plain('TM | cabin · grained graphite',(.038,.045,.049),.61)

def setmat(o,m):
 if len(o.data.materials):o.data.materials[0]=m
 else:o.data.materials.append(m)
def shell(o,th):
 mod=o.modifiers.new('Inside face and perimeter · design depth','SOLIDIFY');mod.thickness=th;mod.offset=-1;mod.use_even_offset=True;mod.use_rim=True
def interface(o,depth,mat,nr):
 mm=o.data.copy();q=bpy.data.objects.new('Optic.Interface.'+str(nr),mm);opt.objects.link(q);q.matrix_world=o.matrix_world.copy();q.parent=o.parent;q.matrix_parent_inverse=o.matrix_parent_inverse.copy();q.matrix_basis=o.matrix_basis.copy();norm=[v.normal.copy() for v in mm.vertices]
 for v,no in zip(mm.vertices,norm):v.co-=no*depth
 mm.update();setmat(q,mat);q['role']='internal optical transition; decorative/physics parameter candidate';q['depth_m']=depth;q['derived_from']=o.name
from collections import Counter
def mesh_obj(k,g,tt,att,fs,mi):
 owner,role,wheel,gl,painted,seatflag,active=classify(k,g);shift=off(D,k);ids=sorted({i for t in tt for i in fs[t]});idx={i:j for j,i in enumerate(ids)}; vs=[bxyz(att['POSITION'][i]) for i in ids];tris=[tuple(idx[i] for i in fs[t]) for t in tt]
 name='%03d.%03d '%(k,g)+role;me=bpy.data.meshes.new(name);me.from_pydata(vs,[],tris);me.update();o=bpy.data.objects.new(name,me);(car if active else ref).objects.link(o);o.parent=roots[owner]
 if o.parent:o.matrix_parent_inverse=Matrix.Translation(-o.parent.location)
 o['source_primitive']=k;o['source_component']=g;o['shade_role']=role;o['source_owner']=owner;o['display_surface']=active;o['true_source_material']=D['materials'][mi]['name'];o['source_face_count']=len(tt);o['source_mesh']=D['meshes'][k//100]['name'];uv=me.uv_layers.new(name='Source UV0');uv.data.foreach_set('uv',[v for t in tt for i in fs[t] for v in (att['TEXCOORD_0'][i][0],1.-att['TEXCOORD_0'][i][1])])
 for j in (1,2):
  key='TEXCOORD_'+str(j)
  if key in att:
   layer=me.uv_layers.new(name='Source UV'+str(j));layer.data.foreach_set('uv',[v for t in tt for i in fs[t] for v in (att[key][i][0],1.-att[key][i][1])])
 me.uv_layers.active_index=0
 for p in me.polygons:p.use_smooth=True
 me.normals_split_custom_set_from_vertices([bxyz(att['NORMAL'][i]) for i in ids]);mat=materials[D['materials'][mi]['name']];me.materials.append(mat)
 if painted:setmat(o,paint)
 if seatflag:setmat(o,seat)
 if role=='Lamp.Cover':setmat(o,poly);shell(o,.001)
 if gl:
  o['glass_build']='2 mm + .75 mm binder + 2mm windscreen' if gl==1 else '3.775 mm + .025 mm tint carrier';o['optical_thickness_m']=th=.00475 if gl==1 else .0038;setmat(o,glass);shell(o,th)
  if gl==1:interface(o,.002,interfaces[0],1);interface(o,.00275,interfaces[1],2)
  else:o.data.materials.append(film_exit);o.modifiers[0].material_offset=1;interface(o,.003775,film_bond,3)
 return o
for k,g,t,l,h,att,fs,mi in G:mesh_obj(k,g,t,att,fs,mi)
bpy.context.view_layer.update()
def relocate(o,c):
 for cl in list(o.users_collection):cl.objects.unlink(o)
 c.objects.link(o)
# Studio collection isolated from the editable asset. Neutral floor is below the untouched donor tread.
bpy.ops.mesh.primitive_plane_add(size=200,location=(0,0,-.006));o=bpy.context.object;o.name='Studio floor';relocate(o,studio);floor,_=plain('Studio | slate',(.084,.097,.111),.46);setmat(o,floor)
def track(o,target):o.rotation_euler=(Vector(target)-o.location).to_track_quat('-Z','Y').to_euler()
def Area(n,loc,power,size,color,sy):
 l=bpy.data.lights.new(n,'AREA');l.energy=power;l.shape='RECTANGLE';l.size=size;l.size_y=sy;l.color=color;o=bpy.data.objects.new(n,l);studio.objects.link(o);o.location=loc;track(o,(0,0,.7))
Area('Studio • long key', (1.4,3.1,4.5),560,5.1,(.83,.91,1),2.0);Area('Studio • rake',(-2.2,-3.1,3.2),680,4.1,(1,.83,.67),1.2);Area('Studio • front',(4.8,-1.8,2.6),370,3.2,(1,.97,.92),2.0);Area('Studio • roof',(-.7,.2,5.8),360,2.4,(.85,.94,1),3.9)
cd=bpy.data.cameras.new('Review Camera');cam=bpy.data.objects.new('Review Camera',cd);studio.objects.link(cam);cam.location=(7.6,5.95,3.32);track(cam,(0,0,1.25));cd.lens=51;s.camera=cam
w=bpy.data.worlds.new('Studio sky');s.world=w;w.use_nodes=True;w.node_tree.nodes['Background'].inputs[0].default_value=(.42,.48,.57,1);w.node_tree.nodes['Background'].inputs[1].default_value=.48;s.cycles.samples=16;s.cycles.use_denoising=False;s.cycles.max_bounces=14;s.cycles.transmission_bounces=12;s.cycles.transparent_max_bounces=12;s.render.resolution_x=960;s.render.resolution_y=600;s.render.resolution_percentage=100;s.render.image_settings.file_format='PNG'

s.render.engine='CYCLES';s.unit_settings.system='METRIC';s['qualification']='Historic T2 family, source four wheel pivots; no exact year, factory trim, verified door rig or cabin collider. No implied fit to the modern register trim.'
s['glazing']='Class-specific fictional layered glass with eight actual source outer surfaces. All optics are game designs, not measured OEM glass.'
bpy.ops.file.pack_all();bpy.context.preferences.filepaths.save_version=0;bpy.ops.wm.save_as_mainfile(filepath=str(R/'C0271-Transporter-T2-W08.blend'),compress=True)
