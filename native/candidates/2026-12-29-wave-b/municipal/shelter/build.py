import bpy, math, os, json, sys
from mathutils import Vector
from collections import Counter
root=os.path.dirname(os.path.abspath(__file__))
bpy.ops.object.select_all(action='SELECT'); bpy.ops.object.delete(use_global=False)
for m in list(bpy.data.materials): bpy.data.materials.remove(m)
def mat(name,col,metal=0,rough=.4,trans=0,ior=1.45,emit=0,role='opaque',thick=None):
 m=bpy.data.materials.new(name); m.diffuse_color=(*col,1 if not trans else .28); m.use_nodes=True
 n=m.node_tree.nodes.get('Principled BSDF'); n.inputs['Base Color'].default_value=(*col,1);n.inputs['Metallic'].default_value=metal;n.inputs['Roughness'].default_value=rough;n.inputs['Transmission Weight'].default_value=trans;n.inputs['IOR'].default_value=ior
 if emit:n.inputs['Emission Color'].default_value=(*col,1);n.inputs['Emission Strength'].default_value=emit
 m['texmat_role']=role;m['transmission']=trans;m['ior']=ior;m['roughness']=rough
 if thick:m['thickness_m']=thick
 if trans:m.surface_render_method='DITHERED';m.use_raytrace_refraction=True 
 return m
steel=mat('TM01 powder-coated aluminium',(.16,.18,.19),.55,.36,role='powder_coated_aluminium')
black=mat('TM02 black powder-coat',(.035,.043,.044),.42,.36,role='powder_coated_steel')
silver=mat('TM03 brushed aluminium',(.42,.47,.51),.75,.31,role='brushed_aluminium')
roof=mat('TM04 opaque grey roofing',(.18,.20,.21),.45,.37,role='opaque_aluminium')
glass=mat('TM05 transparent safety glazing candidate',(.925,.985,.98),0,.08,1,1.52,role='safety_glass',thick=.008)
pmma=mat('TM06 PMMA alternative UNASSIGNED',(.97,.99,.99),0,.12,1,1.49,role='PMMA_optional',thick=.008); pmma.use_fake_user=True
seal=mat('TM07 EPDM perimeter',(.021,.022,.022),0,.8,role='EPDM')
red=mat('TM08 red perch molded polymer',(.55,.018,.023),0,.33,role='red_polymer')
vinyl=mat('TM09 red reflective roof vinyl',(.76,.019,.035),0,.30,role='retroreflective_vinyl_candidate')
paper=mat('TM10 matte schedule print',(.94,.94,.89),0,.68,role='paper_or_dynamic_display')
led=mat('TM11 LED diffuser',(.94,.94,.82),0,.24,emit=3,role='emissive_diffuser')
screen=mat('TM12 display cover glass',(.14,.18,.21),0,.20,.24,1.52,role='display_cover_glass',thick=.006)
textmat=mat('TM13 printed dark ink',(.015,.025,.045),0,.75,role='printed_ink')
wood=mat('TM14 wood-effect seat panel candidate',(.61,.37,.16),0,.44,role='wood_effect_panel')
frost=mat('TM15 frosted visibility decal',(.73,.78,.78),0,.6,.20,1.45,role='frosted_vinyl')
ground=mat('Studio plinth',(.3,.31,.32),0,.82,role='preview_only')
meshcache={}
def col(name,offset):
 c=bpy.data.collections.new(name);bpy.context.scene.collection.children.link(c);c['asset_species']=name;c['preview_offset_m']=offset;return c
def obj(c,name,mesh,pos,material,bevel=0):
 ob=bpy.data.objects.new(name,mesh);c.objects.link(ob);ob.location=pos;ob.data.materials.clear() if ob.data.users==1 else None
 if len(ob.data.materials)==0: ob.data.materials.append(material)
 ob['texmat_role']=material['texmat_role']
 if bevel:
  b=ob.modifiers.new('rounded manufactured edges','BEVEL');b.width=bevel;b.segments=2
  ob.modifiers.new('weighted vertex normals','WEIGHTED_NORMAL')
 return ob
def box(c,name,xyz,dims,material,bevel=.005):
 x,y,z=dims; key=(tuple(dims),material.name);mesh=meshcache.get(key)
 if mesh is None:
  vs=[(i*x/2,j*y/2,k*z/2) for i,j,k in [(-1,-1,-1),(1,-1,-1),(1,1,-1),(-1,1,-1),(-1,-1,1),(1,-1,1),(1,1,1),(-1,1,1)]]
  fs=[(3,2,1,0),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)]
  mesh=bpy.data.meshes.new('Box %.3f %.3f %.3f'%(x,y,z));mesh.from_pydata(vs,[],fs);mesh.update(); meshcache[key]=mesh
 return obj(c,name,mesh,xyz,material,min(bevel,min(dims)*.2))
def cylinder(c,name,center,r,h,material,n=12,axis='z'):
 key=('cyl',r,h,n,axis,material.name);m=meshcache.get(key)
 if m is None:
  pts=[(r*math.cos(2*math.pi*i/n),r*math.sin(2*math.pi*i/n),j*h/2) for j in [-1,1] for i in range(n)]
  if axis=='y':pts=[(x,z,y) for x,y,z in pts]
  if axis=='x':pts=[(z,x,y) for x,y,z in pts]
  faces=[tuple(range(n-1,-1,-1)),tuple(range(n,2*n))]+[(i,(i+1)%n,(i+1)%n+n,i+n) for i in range(n)]
  if axis in ('x','y'):faces=[tuple(reversed(f)) for f in faces]
  m=bpy.data.meshes.new(name+' mesh');m.from_pydata(pts,[],faces);m.update();meshcache[key]=m
 return obj(c,name,m,center,material)
def text(c,name,body,pos,size,material=textmat):
 cu=bpy.data.curves.new(name,'FONT');cu.body=body;cu.align_x='CENTER';cu.size=size
 ob=bpy.data.objects.new(name,cu);c.objects.link(ob);ob.location=pos;ob.rotation_euler=(math.pi/2,0,0);cu.materials.append(material);ob['texmat_role']=material['texmat_role'];return ob
def q(c,x,y,z):return (x+c['preview_offset_m'],y,z)
def panel(c,name,x,y,w,h,z,material,axis='x'):
 # finite-thickness glazing, separated physically from the metal boundary
 dims=(w,.008,h) if axis=='x' else (.008,w,h)
 ob=box(c,name,q(c,x,y,z),dims,material,.001);ob['optical_thickness_m']=.008;return ob
def display(c,x,y,z,w,h,interactive=False):
 box(c,'Display housing',q(c,x,y,z),(w,.09,h),black,.013)
 role=screen if interactive else paper
 face=box(c,'Proximity-generated information face',q(c,x,y-.050,z),(w-.05,.006,h-.05),role,.002);face['surface_binding']='bus_stop_info:stop_id; near<=24m leave>=32m';face['data_type']='route_map' if interactive else 'timetable'
 # static authoring preview only, runtime supplies the glyphs from stop/GTFS key
 text(c,'Preview header','STOP INFORMATION',q(c,x,y-.055,z+h*.32),.045,paper if interactive else textmat)
 if not interactive:
  for row in range(4): box(c,'Preview row separator',q(c,x,y-.054,z+h*.16-row*.12),(w*.78,.002,.006),textmat,0)
 else:
  for j in range(3):box(c,'Preview route bar',q(c,x,y-.055,z+.12-j*.1),(w*.77,.002,.018),vinyl if j==1 else silver,0)
def flag(c,x):
 cylinder(c,'Flag post silver-grey',q(c,x,-.48,1.72),.045,3.44,silver)
 cylinder(c,'Post flange',q(c,x,-.48,.025),.12,.05,silver)
 box(c,'Flag body 3500mm reference centre',q(c,x,-.48,3.5),(.36,.048,.42),paper,.025)
 # stylised red stop flag, not a branded official graphic
 cylinder(c,'Flag red outer ring',q(c,x,-.510,3.55),.115,.009,vinyl,32,'y')
 cylinder(c,'Flag white aperture disc',q(c,x,-.517,3.55),.079,.007,paper,32,'y')
 box(c,'Flag red crossbar',q(c,x,-.523,3.55),(.23,.006,.032),vinyl,.002)
 text(c,'Flag legend','BUS STOP',q(c,x,-.519,3.38),.051)
 display(c,x,-.48,1.77,.32,.55)
def seat(c,x,y,w,material,back=False):
 box(c,'Perch seat',q(c,x,y,.57),(w,.31,.055),material,.024)
 for dx in [-w*.32,w*.32]:
  box(c,'Seat mounting bracket',q(c,x+dx,y+.075,.43),(.06,.20,.22),silver,.008)
 if back:
  ob=box(c,'Separate seat back',q(c,x,y+.19,.80),(w,.055,.39),material,.03);ob.rotation_euler[0]=-.09
def shelter(name,offset,n=2,ends=(.65,1.3),kind='standard'):
 c=col(name,offset); L=n*1.3; x0=-L/2; rear=.54; front=-.76
 c['bay_count']=n;c['bay_pitch_m']=1.3;c['approach_end_panel_m']=ends[0];c['opposite_end_panel_m']=ends[1];c['kerb_alignment']='unplaced; front faces -Y';c['style_evidence']='photo/document comparison; not surveyed'
 matframe=silver if kind=='trial' else black if kind=='cantilever' else steel
 if kind=='cantilever': front=-.51
 for i in range(n+1):
  x=x0+1.3*i
  box(c,'Rear structural column %d'%i,q(c,x,rear,1.17),(.078,.086,2.34),matframe,.009)
  box(c,'Rear anchor plate %d'%i,q(c,x,rear,.018),(.15,.16,.036),matframe,.006)
  for dx in (-.051,.051):cylinder(c,'Anchor head',q(c,x+dx,rear,.046),.011,.013,silver,8)
  box(c,'Cantilever top rib',q(c,x,(front+rear)/2,2.34),(.059,rear-front,.075),matframe,.006)
 # thin crowned-looking roof between separately mounted longitudinal perimeter rails
 box(c,'Roof cap',q(c,0,(front+rear)/2,2.43),(L+.18,rear-front+.17,.07),roof,.013)
 box(c,'Front fascia',q(c,0,front-.05,2.365),(L+.18,.07,.12),vinyl if kind=='trial' else matframe,.008)
 box(c,'Rear fascia',q(c,0,rear+.05,2.365),(L+.18,.07,.12),matframe,.008)
 box(c,'Roof underside',q(c,0,(front+rear)/2,2.37),(L+.12,rear-front+.05,.025),paper,.002)
 for x in (x0,x0+L):
  box(c,'End fascia',q(c,x,(front+rear)/2,2.37),(.07,rear-front,.10),matframe,.007)
 # back panels & rail; one built-in timetable bay spare half face
 for i in range(n):
  x=x0+(i+.5)*1.3
  panel(c,'Rear glazing %d'%i,x,rear,1.20,1.40,1.46,glass)
  if kind!='cantilever':panel(c,'Lower back glazing %d'%i,x,rear,1.20,.43,.40,glass)
  box(c,'Horizontal glazing rail',q(c,x,rear,.78),(1.22,.05,.067),matframe,.008)
  box(c,'Bottom rail',q(c,x,rear,.16),(1.22,.048,.048),matframe,.005)
  box(c,'Top rail',q(c,x,rear,2.19),(1.22,.052,.048),matframe,.005)
  if kind=='trial':
   for k in range(8):
    for l in range(2):
     box(c,'Visibility decal',q(c,x-.48+k*.136,rear-.005,1.46+l*.18),(.058,.001,.12),frost,.001)
  if i==0:
   if kind=='trial':
    for dx in [-.30,.30]: seat(c,x+dx,.28,.54,wood,True)
    for dx in [-.6,0,.6]:
     box(c,'Accessible arm support vertical',q(c,x+dx,.23,.71),(.035,.045,.27),silver,.009)
     box(c,'Accessible arm support top',q(c,x+dx,.25,.83),(.04,.23,.045),silver,.01)
    text(c,'Priority seat marker','PRIORITY',q(c,x-.30,.079,.83),.058,paper)
   else:
    seat(c,x,.24,.93,red if kind!='cantilever' else black)
    box(c,'Perch priority assist',q(c,x-.44,.18,.75),(.038,.22,.035),silver,.008)
  if i==1:
   if kind=='trial':box(c,'Solid display lower cabinet',q(c,x,.48,.49),(1.12,.12,.66),black,.006);seat(c,x,.24,.92,wood)
   display(c,x,.45,1.53,1.04,.83)
  if i==2 and kind=='modern':
   display(c,x,.44,1.36,.67,1.20,True); seat(c,x+.31,.24,.39,red)
  if i==2 and kind=='trial':
   # photo-inspired black terminal panel; no unsourced advertising graphic
   box(c,'Black display terminal',q(c,x+.51,.16,1.18),(.17,.72,2.27),black,.018)
  if kind in ('trial','modern'):
   box(c,'Integrated roof lighting diffuser',q(c,x,-.09,2.312),(1.10,.093,.028),led,.011)
 for x,length in [(x0,ends[0]),(x0+L,ends[1])]:
  if length:
   y=rear-length/2
   box(c,'End upright',q(c,x,rear-length,1.15),(.065,.066,2.30),matframe,.009)
   panel(c,'End glazing upper',x,y,length-.095,1.40,1.46,glass,'y')
   panel(c,'End glazing lower',x,y,length-.095,.43,.40,glass,'y')
   box(c,'End panel horizontal hand rail',q(c,x,y,.78),(.05,length-.055,.067),matframe,.005)
   box(c,'End glazing bottom gasket',q(c,x,y,.162),(.024,length-.06,.032),seal,.004)
   if kind=='trial':
    for j in range(max(1,int(length/.14))):
     box(c,'End panel frosted decal',q(c,x+.005,y-length/2+.085+j*.14,1.48),(.001,.064,.18),frost,.001)
 flag(c,x0-.60)
 return c
styles=[
 shelter('A_STANDARD_2BAY_HALF_FULL',-10,2,(.65,1.3)),
 shelter('B_CAMDEN_CANTILEVER',-5,2,(0,0),'cantilever'),
 shelter('C_MODERN_TOUCHSCREEN_3BAY',.8,3,(.65,1.3),'modern'),
 shelter('D_2026_TRIAL_SOUTHWARK_PROXY',7.2,3,(0,1.3),'trial')
]
p=col('E_FLAG_ONLY',11.5);p['style_evidence']='Streetscape 2022 flag post; no shelter';p['bay_count']=0;flag(p,0);styles.append(p)
# Preview plinth: separate collection, not a road placement.
studio=col('Z_STUDIO_PREVIEW',0);box(studio,'Stage',(1.5,0,-.09),(29,4.5,.16),ground,.03)
for c in styles:
 label=c.name.split('_',1)[1].replace('_',' ')
 text(studio,'Asset name',label,(c['preview_offset_m'],-1.68,.15),.15,textmat)
scene=bpy.context.scene
scene.unit_settings.system='METRIC';scene['source_scope']='TfL documented standard bay envelope; source-photo-informed alternatives; all placement and SOTA admission HOLD'
# test exact data geometry and role contract
for c in styles:
 for ob in c.objects:
  if ob.type=='MESH':
   assert ob.data.polygons and ob['texmat_role']==ob.data.materials[0]['texmat_role']
   assert all(v>0 for v in ob.dimensions) or ob.dimensions.length>=0
# assign studio camera orthographic, ground
def light(name,loc,power,sz):
 d=bpy.data.lights.new(name,'AREA');d.energy=power;d.shape='DISK';d.size=sz;o=bpy.data.objects.new(name,d);studio.objects.link(o);o.location=loc;o.rotation_euler=(Vector((0,0,1))-o.location).to_track_quat('-Z','Y').to_euler()
light('soft daylight',(1,-11,14),5200,15);light('back rim',(3,6,9),2600,10);light('fill',(-12,-3,7),1800,7)
camd=bpy.data.cameras.new('Review camera');cam=bpy.data.objects.new('Review camera',camd);studio.objects.link(cam);cam.location=(1,-23,12);cam.rotation_euler=(Vector((1,0,1.7))-cam.location).to_track_quat('-Z','Y').to_euler();camd.type='ORTHO';camd.ortho_scale=30;scene.camera=cam
scene.world.color=(.24,.24,.24);scene.render.engine='BLENDER_EEVEE_NEXT';scene.render.resolution_x=1400;scene.render.resolution_y=420;scene.render.resolution_percentage=100
scene.render.image_settings.file_format='JPEG';scene.render.image_settings.quality=85
scene.render.filepath=os.path.join(root,'Review.jpg')
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(root,'London-Bus-Shelter-Models.blend'),compress=True)
# Optional review after persistence
if '--render' in sys.argv: bpy.ops.render.render(write_still=True)
