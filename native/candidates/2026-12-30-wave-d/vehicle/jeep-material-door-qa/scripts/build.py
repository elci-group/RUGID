import bpy,sys,json,math,pathlib,collections,hashlib
from mathutils import Vector
R=pathlib.Path(__file__).resolve().parents[1]; bpy.ops.wm.read_factory_settings(use_empty=True);bpy.ops.import_scene.gltf(filepath=str(R/'work/split.gltf'),merge_vertices=False);s=bpy.context.scene;s.render.engine='CYCLES'
own=json.loads((R/'QA/ownership.json').read_text());source_node=json.loads((R/'work/vehicle.jeep.wrangler_rubicon.gltf').read_text())['nodes']
exec((R/'scripts/door_source_restore.py').read_text())
def coll(n):
 c=bpy.data.collections.new(n);s.collection.children.link(c);return c
car=coll('01 | C0389 JEEP WRANGLER RUBICON');opt=coll('02 | windshield internal optical interfaces');studio=coll('90 | studio · not vehicle')
def relocate(o,c):
 for cl in list(o.users_collection):cl.objects.unlink(o)
 c.objects.link(o)
def empty(n,loc=(0,0,0),parent=None):
 o=bpy.data.objects.new(n,None);car.objects.link(o);o.empty_display_size=.09;o.location=loc
 if parent:o.parent=parent
 return o
roots={'Body':empty('Body')};root=roots['Body'];root['blueprint']='vehicle.jeep.wrangler_rubicon';root['source']='CARLA Team / Computer Vision Center, CC BY 4.0; glTF conversion ThreeMojo';root['stage']='Model-family donor, not OEM; no certified trim, hinges, underbody, native RUGID or PS4.'
for w in source_node:
 if not w['name'].startswith('Wheel_'):continue
 _,a,side=w['name'].split('_');x,y,z=w['translation'];key='Wheel.'+a[0]+side[0];e=empty(key,(x,-z,y),root);e['pivot_source']=w['name'];roots[key]=e
for ax,x in [('F',.399)]:
 for sd,sign in [('L',1),('R',-1)]:
  name='Door.'+ax+sd;e=empty(name,(x,sign*.735,.770),root);e['pivot_source']='artist fit to visible front hinge hardware; lower panel cut at donor seam; no OEM/jamb clearance';e['preview_open_deg']=(-42. if sd=='L' else 42.);roots[name]=e
def matnew(n):
 m=bpy.data.materials.new(n);m.use_nodes=True;ns=m.node_tree.nodes;ns.clear();out=ns.new('ShaderNodeOutputMaterial');out.location=(640,70);return m,ns,m.node_tree.links,out
def principled(ns,loc,label,color,rough,metal=0):
 p=ns.new('ShaderNodeBsdfPrincipled');p.label=label;p.location=loc;p.inputs['Base Color'].default_value=(*color,1);p.inputs['Roughness'].default_value=rough;p.inputs['Metallic'].default_value=metal;return p
def plain(n,c,r,m=0):
 mat,ns,links,o=matnew(n);p=principled(ns,(0,60),n,c,r,m);links.new(p.outputs[0],o.inputs[0]);return mat,p
paint,ns,links,out=matnew('TM | Bramble green · substrate / primer / metallic base / clearcoat');paint['stack_um']='substrate:generic coated sheet (exact alloy and thickness unspecified); primer:30; base:18; clearcoat:45 (design values, not Jeep data)';paint['binding']='Wrangler source primitive 12'
base=principled(ns,(-120,230),'02 | metallic pigment + 03 | clearcoat',(.109,.22,.156),.29,.60);base.inputs['Coat Weight'].default_value=1;base.inputs['Coat Roughness'].default_value=.095;base.inputs['Coat IOR'].default_value=1.51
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
def tex(n,normal=False):
 p=next((R/'work/textures').glob('*'+n));im=bpy.data.images.load(str(p),check_existing=True)
 if normal:im.colorspace_settings.name='Non-Color'
 return im
def opticmat(label,tag):
 m,ns,l,o=matnew(label);p=principled(ns,(80,20),'Atlas-backed reflector',(.75,.75,.75),.20,.33);t=ns.new('ShaderNodeTexImage');t.image=tex(tag+'_BaseColor.jpg');t.location=(-550,120);l.new(t.outputs[0],p.inputs['Base Color']);nm=ns.new('ShaderNodeTexImage');nm.image=tex(tag+'_Normal.png',True);nm.location=(-550,-160);nn=ns.new('ShaderNodeNormalMap');nn.inputs['Strength'].default_value=.65;nn.location=(-170,-120);l.new(nm.outputs[0],nn.inputs['Color']);l.new(nn.outputs[0],p.inputs['Normal']);l.new(p.outputs[0],o.inputs[0]);p.inputs['Coat Weight'].default_value=.65;p.inputs['Coat Roughness'].default_value=.11;return m

def setmat(o,m):
 if len(o.data.materials):o.data.materials[0]=m
 else:o.data.materials.append(m)
def shell(o,th):
 mod=o.modifiers.new('Inside face and perimeter · design depth','SOLIDIFY');mod.thickness=th;mod.offset=-1;mod.use_even_offset=True;mod.use_rim=True
def interface(o,depth,mat,nr):
 mm=o.data.copy();q=bpy.data.objects.new('Optic.Interface.'+str(nr),mm);opt.objects.link(q);q.matrix_world=o.matrix_world.copy();q.parent=o.parent;q.matrix_parent_inverse=o.matrix_parent_inverse.copy();q.matrix_basis=o.matrix_basis.copy();norm=[v.normal.copy() for v in mm.vertices]
 for v,no in zip(mm.vertices,norm):v.co-=no*depth
 mm.update();setmat(q,mat);q['role']='internal optical transition; decorative/physics parameter candidate';q['depth_m']=depth;q['derived_from']=o.name
for m in own:
 o=bpy.data.objects[m['name']];relocate(o,car);o['source_primitive']=m['source_primitive'];o['source_group']=m['source_group'];o['part_role']=role=m['role'];o['owner']=m['owner'];o['source_face_count']=m['tri_count']
 p=roots[m['owner']];o.parent=p;o.matrix_parent_inverse=p.matrix_basis.inverted()
 if m['source_primitive']==12:setmat(o,paint)
 if role.startswith('Glass.'):
  th=.00475 if 'Laminated' in role else .0038;setmat(o,glass);o['glass_build']=('2mm glass / .75mm PVB / 2mm glass' if 'Laminated' in role else '3.775mm glass / 25um designed inner tint film (not OEM)');o['optical_thickness_m']=th;shell(o,th)
  if 'Laminated' in role:
   interface(o,.002,interfaces[0],1);interface(o,.00275,interfaces[1],2)
  else:
   o.data.materials.append(film_exit);o.modifiers[0].material_offset=1; interface(o,.003775,film_bond,3)
  o['reflectance_scope']='Named layers with index-matched inner transitions. Earliest incident-angle / multi-bounce display approximation; not safety qualified.'
 elif role.startswith('Lamp.Marker.Cover'):setmat(o,poly);shell(o,.0012)
 
 
 elif role.startswith('Cabin.FrontSeat') or role=='Cabin.RearBench':setmat(o,seat)
 elif role.startswith('Cabin.') or role.startswith('Chassis.'):setmat(o,dark)
bpy.context.view_layer.update()
exec((R/"scripts/lamp_insert.py").read_text())
# Studio collection isolated from the editable asset. Neutral floor is below the untouched donor tread.
bpy.ops.mesh.primitive_plane_add(size=200,location=(0,0,-.008));o=bpy.context.object;o.name='Studio floor';relocate(o,studio);floor,_=plain('Studio | slate',(.084,.097,.111),.46);setmat(o,floor)
def track(o,target):o.rotation_euler=(Vector(target)-o.location).to_track_quat('-Z','Y').to_euler()
def Area(n,loc,power,size,color,sy):
 l=bpy.data.lights.new(n,'AREA');l.energy=power;l.shape='RECTANGLE';l.size=size;l.size_y=sy;l.color=color;o=bpy.data.objects.new(n,l);studio.objects.link(o);o.location=loc;track(o,(0,0,.7))
Area('Studio • long key', (1.4,3.1,4.5),560,5.1,(.83,.91,1),2.0);Area('Studio • rake',(-2.2,-3.1,3.2),680,4.1,(1,.83,.67),1.2);Area('Studio • front',(4.8,-1.8,2.6),370,3.2,(1,.97,.92),2.0);Area('Studio • roof',(-.7,.2,5.8),360,2.4,(.85,.94,1),3.9)
cd=bpy.data.cameras.new('Review Camera');cam=bpy.data.objects.new('Review Camera',cd);studio.objects.link(cam);cam.location=(4.8,3.6,2.05);track(cam,(0,0,.7));cd.lens=51;s.camera=cam
w=bpy.data.worlds.new('Studio sky');s.world=w;w.use_nodes=True;w.node_tree.nodes['Background'].inputs[0].default_value=(.42,.48,.57,1);w.node_tree.nodes['Background'].inputs[1].default_value=.48;s.cycles.samples=12;s.cycles.use_denoising=False;s.cycles.max_bounces=14;s.cycles.transmission_bounces=12;s.cycles.transparent_max_bounces=12;s.render.resolution_x=960;s.render.resolution_y=600;s.render.resolution_percentage=100;s.render.image_settings.file_format='PNG'
s['review']='Two-door, left-hand-drive Jeep Wrangler Rubicon family CARLA traffic donor. Two seam-fit preview hinges, four rigged road wheels plus independent stationary spare, two-layer film/laminate glazing, synthetic Bramble green. Not OEM, physical or qualified.';s.unit_settings.system='METRIC'
s.view_settings.view_transform='AgX'
for sc in bpy.data.screens:
 for ar in sc.areas:
  if ar.type=='VIEW_3D':
   sp=ar.spaces.active;sp.region_3d.view_perspective='CAMERA';sp.shading.color_type='MATERIAL';sp.overlay.show_extras=False
bpy.ops.file.pack_all();bpy.context.preferences.filepaths.save_version=0;bpy.ops.wm.save_as_mainfile(filepath=str(R/'C0389-Jeep-Wrangler-Rubicon.blend'),compress=True)
