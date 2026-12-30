import bpy,math,os,json
from mathutils import Vector,Matrix
from math import sin,cos,pi
from pathlib import Path
D=Path(__file__).resolve().parent
bpy.ops.wm.read_factory_settings(use_empty=True)
S=bpy.context.scene;S.unit_settings.system='METRIC';S.render.engine='CYCLES';S.cycles.samples=12
S.world=bpy.data.worlds.new('Studio atmosphere');S.world.use_nodes=True
S.world.node_tree.nodes['Background'].inputs[0].default_value=(.48,.57,.68,1);S.world.node_tree.nodes['Background'].inputs[1].default_value=.65
mats={}
def material(key,srgb,rough,metal,page,layers):
 m=bpy.data.materials.new(key);c=tuple((x/255/12.92 if x/255<.04045 else ((x/255+.055)/1.055)**2.4) for x in srgb);m.diffuse_color=(*c,1);m.use_nodes=True
 n=m.node_tree.nodes.get('Principled BSDF');n.inputs['Base Color'].default_value=(*c,1);n.inputs['Roughness'].default_value=rough;n.inputs['Metallic'].default_value=metal
 if key in ['Porcelain fleet white','Jet-black enamel','Safety yellow enamel']:n.inputs['Coat Weight'].default_value=.65;n.inputs['Coat Roughness'].default_value=.2
 if key=='Blue-grey cabin glazing':n.inputs['Transmission Weight'].default_value=.90;n.inputs['IOR'].default_value=1.52
 if key=='Clear headlamp cover':n.inputs['Transmission Weight'].default_value=.82;n.inputs['IOR'].default_value=1.51
 m['texmat_role']=page;m['layers']=json.dumps(layers);m['sRGB']=list(srgb);mats[key]=m;return key
W=material('Porcelain fleet white',(222,226,226),.24,.38,71,['steel','zinc','primer','white base','clearcoat'])
B=material('Jet-black enamel',(39,47,53),.27,.55,72,['structural steel','primer','black enamel'])
CH=material('Chassis graphite',(51,55,60),.48,.72,72,['steel','e-coat','wear'])
GA=material('Galvanised wire',(158,171,171),.39,.82,74,['steel','zinc spangle','oxide'])
AL=material('Lift aluminium',(172,182,183),.34,.75,74,['aluminium extrusion','brushed oxide'])
R=material('Tyre compound',(35,38,41),.84,.02,73,['rubber tread','sidewall'])
TR=material('Bumper polymer',(82,87,91),.51,.06,75,['moulded polymer','finish grain'])
SE=material('Cabin fabric',(65,77,81),.88,0,75,['foam','woven upholstery'])
GL=material('Blue-grey cabin glazing',(110,145,153),.08,.04,76,['air','outer glass','laminate','inner glass','air'])
HL=material('Clear headlamp cover',(212,225,226),.09,.16,76,['lens','clearcoat'])
AM=material('Amber lens',(244,139,29),.22,.12,77,['pigmented lens','diffuser'])
RD=material('Red lens',(174,34,39),.18,.17,77,['pigmented lens','diffuser'])
Y=material('Safety yellow enamel',(244,190,37),.32,.38,77,['steel','zinc','yellow enamel'])
RF=material('Reflector alloy',(211,216,211),.15,.91,74,['metal','silver finish'])
FLOOR=material('Bed steel floor',(91,98,99),.64,.64,72,['structural plate','abrasion oxide'])
def empty(name,at,parent=None):
 o=bpy.data.objects.new(name,None);S.collection.objects.link(o);o.empty_display_size=.15;o.empty_display_type='ARROWS';o.location=at
 if parent:o.parent=parent;o.matrix_parent_inverse=Matrix.Translation(-Vector(parent['origin']))
 o['origin']=list(at);return o
def geom(name,verts,faces,mat,par=None,bevel=0,smooth=False):
 me=bpy.data.meshes.new(name);me.from_pydata(verts,[],faces);me.update();o=bpy.data.objects.new(name,me);S.collection.objects.link(o);me.materials.append(mats[mat]);o['texmat_role']=mats[mat]['texmat_role']
 if par:o.parent=par;o.matrix_parent_inverse=Matrix.Translation(-Vector(par['origin']))
 if bevel:
  m=o.modifiers.new('Pressed corner radii','BEVEL');m.width=bevel;m.segments=2
  m=o.modifiers.new('Panel normals','WEIGHTED_NORMAL')
 if smooth:
  for f in me.polygons:f.use_smooth=True
 return o
def box(n,at,sz,mat,par=None,b=.0):
 x,y,z=at;w,l,h=[s*.5 for s in sz];vs=[(x+i*w,y+j*l,z+k*h) for k in [-1,1] for j in [-1,1] for i in [-1,1]]
 return geom(n,vs,[(0,2,3,1),(4,5,7,6),(0,1,5,4),(1,3,7,5),(2,6,7,3),(0,4,6,2)],mat,par,b)
def cyl(n,a,b,r,mat,par=None,segs=12,r2=None):
 a,b=Vector(a),Vector(b);t=(b-a).normalized();u=t.cross(Vector((0,0,1)) if abs(t.z)<.91 else Vector((1,0,0))).normalized();v=t.cross(u)
 return geom(n,[p+rad*(u*cos(i*2*pi/segs)+v*sin(i*2*pi/segs)) for p,rad in [(a,r),(b,r if r2 is None else r2)] for i in range(segs)], [tuple(range(segs-1,-1,-1)),tuple(range(segs,segs*2))]+[(i,(i+1)%segs,(i+1)%segs+segs,i+segs) for i in range(segs)],mat,par,smooth=False)
def profile(n,x1,x2,pts,mat,par=None,b=.0):
 N=len(pts);return geom(n,[(x,y,z) for x in [x1,x2] for y,z in pts],[tuple(range(N-1,-1,-1)),tuple(range(N,2*N))]+[(i,(i+1)%N,(i+1)%N+N,i+N)for i in range(N)],mat,par,b)
def front(n,pts,y0,y1,mat,b=0):
 N=len(pts);return geom(n,[(x,y,z) for y in [y0,y1] for x,z in pts],[tuple(range(N)),tuple(range(2*N-1,N-1,-1))]+[(i,i+N,(i+1)%N+N,(i+1)%N) for i in range(N)],mat,None,b)
def wheel(s,y,dual):
 x=s*(.859 if y==0 else .80);z=.395;root=empty(('Front' if y==0 else 'Rear')+(' L.' if s<0 else ' R.')+'hub',(x,y,z));root['axis']='X'; tt=[(x-.12*s,.097),(x-.125*s,.27),(x-.124*s,.334),(x-.101*s,.375),(x-.075*s,.395),(x+.070*s,.395),(x+.101*s,.383),(x+.117*s,.354),(x+.118*s,.28),(x+.110*s,.26),(x+.105*s,.242),(x-.105*s,.242)]
 def lathe(name,profile,ma):
  N=48;v=[(a,y+r*cos(i*2*pi/N),z+r*sin(i*2*pi/N)) for a,r in profile for i in range(N)]
  return geom(name,v,[(h*N+i,h*N+(i+1)%N,((h+1)%len(profile))*N+(i+1)%N,((h+1)%len(profile))*N+i) for h in range(len(profile)) for i in range(N)],ma,root,smooth=True)
 # Dedicated hollow toroidal tyre section; detailed external rim/hub is independent.
 lathe('Rounded sidewall and tread',tt[1:-2]+[(x+.092*s,.235),(x-.09*s,.235)],R)
 if dual:lathe('Inner twin tyre',[(a-s*.245,r)for a,r in tt[1:-2]+[(x+.092*s,.235),(x-.09*s,.235)]],R)
 lathe('Rolled wheel rim',[(x+s*t,r) for t,r in [(-.10,.245),(.111,.248),(.137,.246),(.145,.229),(.123,.215),(.103,.211),(.080,.164),(.097,.134),(.098,.072),(.074,.069),(.066,.139),(.065,.176),(.085,.219),(-.10,.222)]],AL)
 cyl('Centre hub cap',(x+.085*s,y,z),(x+.123*s,y,z),.092,TR,root,24)
 for i in range(6):
  a=i*pi/3;cy=y+.113*cos(a);cz=z+.113*sin(a)
  cyl('Wheel hex lug',(x+.095*s,cy,cz),(x+.117*s,cy,cz),.014,RF,root,6)
  cy=y+.193*cos(a+pi/6);cz=z+.193*sin(a+pi/6)
  cyl('Wheel vent recess',(x+.094*s,cy,cz),(x+.099*s,cy,cz),.029,CH,root,16)
for s in [-1,1]:
 for y in [0,3.15]:wheel(s,y,y>0)
 box('Longitudinal C frame',(s*.41,1.55,.702),(.087,5.15,.19),CH,b=.014)
 box('Under-run side guard',(s*.929,1.59,.53),(.07,1.89,.096),AL,b=.014);box('Guard bottom rail',(s*.929,1.59,.333),(.07,1.89,.071),AL,b=.011)
 for y in [1.0,2.26]:box('Guard hanger',(s*.929,y,.553),(.05,.07,.475),CH,b=.008)
for y in [-.6,.44,1.4,2.4,3.15,3.88]:box('Frame crossmember',(0,y,.715),(.86,.085,.14),CH,b=.012)
for y in [0,3.15]:
 cyl('Axle casing',(-.86,y,.395),(.86,y,.395),.070,CH,segs=16)
 for s in [-1,1]:
  for i in range(3):box('Leaf stack',(s*.53,y,.533+i*.017),(.085,.60+.10*i,.017),CH,b=.004)
box('Tank lobe',(.61,1.31,.674),(.35,.78,.29),TR,b=.051);box('Battery and power pack',(-.62,1.22,.68),(.34,.66,.28),CH,b=.043)
# LF cab: open window volumes, raked windshield, glazed doors + lower vision panels.
box('Cab interior floor',(0,-.26,.96),(1.99,1.46,.15),TR,b=.045)
back=box('Back wall lower',(0,.54,1.43),(2.02,.085,.92),W,b=.035)
for s in [-1,1]:
 box('Rear wall pillar',(s*.77,.54,2.12),(.52,.085,.61),W,b=.035)
box('Rear glass header',(0,.54,2.55),(2.03,.09,.28),W,b=.047)
box('Rear window',(0,.54,2.12),(1.02,.035,.57),GL,b=.016)
# Nose base tapers, neutral brandless grille and lamp wells.
front('Fascia cab pressed white', [(-1.00,1.12),(-1.045,1.28),(-1.01,1.73),(-.91,1.805),(.91,1.805),(1.01,1.73),(1.045,1.28),(1,1.12)],-1.045,-1.21,W,.034)
front('Lower moulded bumper',[(-1.025,.59),(-1.09,.66),(-1.09,.96),(-1.02,1.16),(1.02,1.16),(1.09,.96),(1.09,.66),(1.025,.59)],-1.235,-.92,TR,.035)
front('Trapezoidal grille surround',[(-.73,1.54),(-.65,1.18),(-.48,.755),(.48,.755),(.65,1.18),(.73,1.54)],-1.255,-1.238,CH,.010)
front('Pressed unbranded alloy nose plaque',[(-.584,1.481),(-.539,1.312),(.539,1.312),(.584,1.481)],-1.272,-1.254,AL,.009)
for j,(h,w) in enumerate([(1.22,1.15),(1.057,1.0),(.91,.895),(.779,.775)]):
 pts=[(-w*.5,h+.025),(-w*.46,h-.045),(-w*.36,h-.065),(w*.36,h-.065),(w*.46,h-.045),(w*.5,h+.025),(w*.45,h+.014),(w*.36,h-.020),(-w*.36,h-.020),(-w*.45,h+.014)]
 front('Graduated grille vane',pts,-1.281,-1.258,TR,.004)
# windscreen front shifted seam at .77 height
def windshield(name,xw,bottom,top,mat,scale=1):
 y1,z1=bottom;y2,z2=top;pts=[(-xw*.953,y1,z1),(-xw,y1+.013,z1+.075),(-xw*.96,y2,z2-.045),(-xw*.89,y2,z2), (xw*.89,y2,z2),(xw*.96,y2,z2-.045),(xw,y1+.013,z1+.075),(xw*.953,y1,z1)]
 N=len(pts);return geom(name,pts+[(x,y+.022,z)for x,y,z in pts],[tuple(range(N)),tuple(range(2*N-1,N-1,-1))]+[(i,N+i,N+(i+1)%N,(i+1)%N)for i in range(N)],mat)
windshield('Windscreen EPDM perimeter',1.025,(-1.183,1.76),(-.973,2.55),CH)
windshield('Raked laminated windscreen',.979,(-1.190,1.793),(-.990,2.525),GL)
for sx in [-.51,.47]:
 cyl('Wiper arm',(sx-.19,-1.224,1.77),(sx+.17,-1.173,1.86),.012,CH,segs=8)
 cyl('Wiper blade',(sx-.23,-1.183,1.835),(sx+.36,-1.171,1.88),.011,TR,segs=8)
box('Crowned cab roof',(0,-.193,2.612),(2.09,1.588,.167),W,b=.078)
front('Dark overglass sun visor',[(-1.017,2.57),(-.97,2.665),(.97,2.665),(1.017,2.57),(.91,2.518),(-.91,2.518)],-1.015,-.928,TR,.025)
for x in [-.86,-.67,.67,.86]:box('Amber clearance marker',(x,-.991,2.652),(.084,.04,.039),AM,b=.013)
for s in [-1,1]:
 # Side lower body outline explicitly clips out wheel volume instead of a square overlapping the tyre.
 profile('Lower door and wheel aperture',s*.97,s*1.034,[(-1.135,.98),(-1.10,1.76),(.51,1.83),(.53,1.08),(.40,.948),(.285,.858),(.18,.842),(-.22,.847),(-.35,.821),(-.49,.717),(-.60,.644),(-.96,.687)],W,b=.017)
 profile('Door B pillar',s*.97,s*1.030,[(.21,1.79),(.50,1.80),(.50,2.54),(.25,2.54)],W,b=.024)
 profile('Door front A post',s*.98,s*1.036,[(-1.12,1.76),(-.916,2.53),(-.83,2.53),(-1.005,1.73)],W,b=.017)
 profile('Side window rubber surround',s*1.038,s*1.052,[(-.995,1.742),(.25,1.78),(.25,2.528),(-.823,2.529)],CH,b=.011)
 profile('Side window pane',s*1.052,s*1.058,[(-.948,1.788),(.210,1.821),(.210,2.485),(-.792,2.487)],GL,b=.014)
 profile('Lower side visibility glass',s*1.035,s*1.045,[(-.927,1.66),(-.412,1.66),(-.438,1.37),(-.55,1.245),(-.84,1.22),(-.907,1.29)],GL,b=.012)
 box('Door black inset handle',(s*1.04,.213,1.63),(.035,.12,.071),CH,b=.015)
 for h in [.61,.79]:
  box('Treaded access step',(s*.948,-.682,h),(.26,.46,.065),TR,b=.012)
  for i in range(5):box('Step tread rib',(s*.964,-.842+i*.073,h+.035),(.18,.012,.008),AL)
 for h,fw in [(2.20,.73),(2.038,.70)]:
  cyl('Mirror brace',(s*1.032,-.710,h+.10),(s*1.221,-fw,h+.04),.020,CH,segs=10)
 box('Split door mirror housing',(s*1.23,-.705,2.17),(.138,.175,.344),TR,b=.045)
 box('Lower spot mirror',(s*1.23,-.70,1.925),(.137,.158,.145),TR,b=.034)
 box('Mirror face',(s*1.23,-.613,2.17),(.103,.012,.306),RF,b=.012)
 # Lens with dual optical bowls behind a lid.
 box('Headlamp black bezel',(s*.823,-1.245,.941),(.375,.112,.177),CH,b=.045)
 for xoff in [-.074,.063]:
  cyl('Pressed lamp optical bowl',(s*.823+xoff,-1.311,.941),(s*.823+xoff,-1.267,.941),.065,RF,segs=20,r2=.033)
 box('Front clear optical cover',(s*.823,-1.318,.941),(.324,.014,.137),HL,b=.024);box('Front indicator',(s*1.00,-1.251,.958),(.050,.055,.101),AM,b=.012)
 box('Seat cushion',(s*.48,-.03,1.41),(.48,.47,.11),SE,b=.048);box('Seat back',(s*.48,.19,1.69),(.46,.12,.51),SE,b=.048);box('Seat restraint',(s*.48,.21,1.997),(.28,.104,.19),SE,b=.035)
box('Cab dash',(0,-.828,1.723),(1.86,.39,.16),TR,b=.046)
# RHD reference for this UK comparator, assumed; not a surveyed cabin.
for i in range(24):
 a,b=2*pi*i/24,2*pi*(i+1)/24
 cyl('Handwheel rim',(.48+.178*cos(a),-.50+.084*sin(a),1.74+.10*sin(a)),(.48+.178*cos(b),-.50+.084*sin(b),1.74+.10*sin(b)),.014,TR,segs=6)
cyl('Column',(.48,-.72,1.60),(.48,-.50,1.74),.034,CH)
for s in [-1,1]:
 for y in [0,3.15]:
  vs=[];fac=[];N=27
  for w in [-.15,.15]:
   for r in [.446,.468]:
    for i in range(N): 
     a=(.00+math.pi*i/(N-1));vs.append((s*(.846+w), y+r*cos(a),.394+r*sin(a)))
  for i in range(N-1):
   for j,k in [(0,1),(1,3),(3,2),(2,0)]:fac.append((j*N+i,j*N+i+1,k*N+i+1,k*N+i))
  fac+= [(0,N,3*N,2*N),(N-1,2*N-1,4*N-1,3*N-1)]
  geom('Arched wheel mudguard',vs,fac,TR)
  if y>0:box('Rear mudflap',(s*.82,y+.46,.331),(.35,.037,.24),R)
# Bed and cage: true welded wire members (50.8 mm nominal grid pitch); not a flat opacity map.
bed=empty('01 Tipper body X hinge',(0,4.19,1.04));bed['axis']='minus X raises front'
box('Steel bed pan',(0,2.45,1.078),(2.18,3.67,.083),FLOOR,bed,.014)
for s in [-1,1]:
 box('Bed bearer',(s*.402,2.44,.98),(.097,3.56,.115),B,bed,.008)
 for z,sz in [(1.187,.18),(1.394,.153),(1.51,.057)]:
  box('Rolled side lower section',(s*1.065,2.45,z),(.045,3.62,sz),B,bed,.008)
 # photo five longitudinal cells; 4 intermediate posts + ends
 for y in [.644,1.384,2.116,2.850,3.582,4.260]:box('Cage box-section pillar',(s*1.058,y,2.19),(.049,.047,1.42),B,bed,.005)
 box('Cage upper side rail',(s*1.058,2.452,2.904),(.056,3.665,.061),B,bed,.007)
 for y in [.88,2.27,3.95]:
  box('Body latch tab',(s*1.095,y,1.384),(.032,.046,.11),CH,bed,.003)
for y in [.65,4.245]:box('Cage top transverse',(0,y,2.904),(2.17,.052,.061),B,bed,.006)
box('Solid headboard lower',(0,.65,1.441),(2.11,.056,.65),B,bed,.012)
for x in [-.55,0,.55]:box('Headboard rib',(x,.642,2.22),(.037,.069,1.37),B,bed,.004)
def wiregrid(name,axis,constant,lr,hr,zb,zt,par):
 # One editable mesh of rectangular-section rods, crossing layers offset for woven/welded construction.
 V=[];F=[]
 def addbar(t,z,dt,dz,dep,off):
  cx,cy=(constant+off,t) if axis=='x' else (t,constant+off)
  w,l=(dep,dt) if axis=='x' else (dt,dep)
  k=len(V);V.extend([(cx+i*w/2,cy+j*l/2,z+h*dz/2)for h in [-1,1]for j in[-1,1]for i in[-1,1]])
  F.extend([tuple(k+j for j in face) for face in [(0,2,3,1),(4,5,7,6),(0,1,5,4),(1,3,7,5),(2,6,7,3),(0,4,6,2)]])
 pitch=.0508;dia=.0035 # rectangular low-cost optical proxy; illustrative wire diameter
 # centre field at declared pitch, outer wires meet rails
 nt=math.floor((hr-lr)/pitch);nz=math.floor((zt-zb)/pitch)
 for i in range(nt+1):addbar((lr+hr)/2+(i-nt/2)*pitch,(zb+zt)/2,dia,zt-zb,dia,0)
 for j in range(nz+1):addbar((lr+hr)/2,(zb+zt)/2+(j-nz/2)*pitch,hr-lr,dia,dia,dia*.88)
 o=geom(name,V,F,GA,par);o['nominal_grid_m']=pitch;o['rods']=nt+nz+2;return o
for s in [-1,1]:wiregrid('Galvanised cage '+str(s),'x',s*1.040,.653,4.251,1.517,2.895,bed)
wiregrid('Galvanised headboard','y',.667,-1.04,1.04,1.759,2.89,bed)
for s in [-1,1]:
 x=s*1.061;door=empty('02 Barn '+('L'if s<0 else'R')+' Z hinge',(x,4.275,1.57),bed)
 cen=s*.531
 for z in [1.59,2.872]:box('Barn horizontal frame',(cen,4.280,z),(1.035,.048,.047),B,door,.004)
 for xx in [s*.036,s*1.023]:box('Barn upright frame',(xx,4.28,2.232),(.04,.048,1.303),B,door,.004)
 wiregrid('Galvanised barn panel '+str(s),'y',4.278,min(s*.05,s*1.015),max(s*.05,s*1.015),1.611,2.85,door)
 for z in [1.73,2.62]:cyl('Barn hinge knuckle',(x,4.275,z-.067),(x,4.275,z+.067),.027,AL,door)
 for xx in [s*.34,s*.77]:cyl('Yellow safety handle rails',(xx,4.329,1.68),(xx,4.329,2.67),.016,Y,door)
 cyl('Yellow handle return',(s*.34,4.329,2.67),(s*.77,4.329,2.67),.016,Y,door)
 cyl('Latch locking cam',(s*.14,4.327,1.63),(s*.14,4.327,2.81),.011,AL,door)
 box('Barn door latch plate',(s*.14,4.34,1.71),(.094,.031,.066),AL,door,.008)
# Chassis-fixed rear lift, two rotating links carry a hinged folding platform.
lift=empty('03 Tail lift linkage X hinge',(0,3.78,.64));platform=empty('04 Lift blade pitch',(0,4.381,.918),lift)
for s in [-1,1]:
 cyl('Lift steel link',(s*.71,3.78,.64),(s*.71,4.381,.918),.039,CH,lift,12)
 cyl('Lift outboard bearing',(s*.65,4.381,.918),(s*.77,4.381,.918),.055,AL,lift,18)
box('Extruded dump-over blade',(0,4.412,1.254),(2.13,.081,.678),AL,platform,.025)
for z in [.961,.995,1.47,1.541]:box('Extrusion running rib',(0,4.458,z),(2.06,.018,.021),AL,platform,.004)
for x in [-.91,.91]:box('Lift end marker',(x,4.472,1.41),(.096,.018,.047),RD,platform,.005)
for s in [-1,1]:
 box('Rear lamp cradle',(s*.79,4.082,.70),(.334,.125,.126),CH,b=.013)
 for j,mat in enumerate([AM,RD,HL]):box('Rear optical unit',(s*(.69+j*.096),4.15,.704),(.085,.022,.077),mat,b=.012)
box('Rear underrun bar',(0,3.62,.423),(2.06,.105,.096),CH,b=.015)
# Open roof like observed; rolled sheet in rest, no supplier mechanism claim.
cyl('Sheet roll',(-1,.75,2.832),(1,.75,2.832),.045,TR,bed,20)
# Fixed and moving lugs; telescoping ram endpoints solved for each pose in pose.py.
rA=(0,1.30,.733);rB=(0,2.13,.985)
rod=cyl('Ram sliding chrome rod',rA,rB,.031,RF);sleeve=cyl('Underfloor ram barrel',rA,tuple(Vector(rA).lerp(Vector(rB),.66)),.05,CH)
for o in [rod,sleeve]:o['base']=list(rA);o['neutral_target']=list(rB)
def aim(o,target):o.rotation_euler=(Vector(target)-o.location).to_track_quat('-Z','Y').to_euler()
camd=bpy.data.cameras.new('Three-quarter review');cam=bpy.data.objects.new('Three-quarter review',camd);S.collection.objects.link(cam);cam.location=(6.35,-6.43,3.88);aim(cam,(0,1.36,1.45));camd.type='ORTHO';camd.ortho_scale=7.3;S.camera=cam
for name,loc,power,size in [('Softbox port',(-4,-4,7),1150,5),('Key',(4,-5,7),1650,5),('Rear fill',(3,8,5),1800,4)]:
 l=bpy.data.lights.new(name,'AREA');l.energy=power;l.shape='DISK';l.size=size;o=bpy.data.objects.new(name,l);S.collection.objects.link(o);o.location=loc;aim(o,(0,1.2,1.2))
S.render.resolution_x=1000;S.render.resolution_y=665;S.render.resolution_percentage=100
S.render.image_settings.file_format='JPEG';S.render.image_settings.quality=89;S.render.film_transparent=False
S['identity']='Original source-led Tipmaster LF 7.5 t 3150 mm comparator, not Hackney as-built'
S['photo_basis']='Three manufacturer reference views only; each individual part original mesh; empirical appearance not surveyed CAD'
S['convention']='x transverse, y rearwards; 0 front axle, 3.15 rear axle; z up. metres.'
S['unknown']='Fleet match, precise body/tyres/wire gauge, underfloor linkage, gate hinges, body lift point, braking, driveline, optical calibration & title/console.'
S.render.engine='CYCLES';bpy.ops.wm.save_as_mainfile(filepath=str(D/'TEEF-DAF-LF-Caged-Tipper.blend'),compress=True)
print('OBJECTS',len(list(S.objects)), 'MESH',len([o for o in S.objects if o.type=='MESH']))
