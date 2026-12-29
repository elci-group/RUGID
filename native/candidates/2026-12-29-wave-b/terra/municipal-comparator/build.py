"""Source-led St Helier spec 36066 comparator. All artwork and datums generated here, no source artwork imported."""
import bpy, math, os
from pathlib import Path
from mathutils import Vector
from math import sin,cos,pi
P=Path(__file__).resolve().parent
bpy.ops.wm.read_factory_settings(use_empty=True); sc=bpy.context.scene
sc.unit_settings.system='METRIC'; sc.render.fps=24; sc.frame_end=96
def collection(n):
 global C
 C=bpy.data.collections.new(n);sc.collection.children.link(C)
def mat(n,hexcol,rough,metal,role):
 m=bpy.data.materials.new(n); rgb=[int(hexcol[i:i+2],16)/255 for i in [0,2,4]]; l=tuple((c/12.92 if c<.04045 else ((c+.055)/1.055)**2.4) for c in rgb)
 m.diffuse_color=(*l,1);m.use_nodes=True;pr=m.node_tree.nodes.get('Principled BSDF');pr.inputs['Base Color'].default_value=(*l,1);pr.inputs['Roughness'].default_value=rough;pr.inputs['Metallic'].default_value=metal
 m['texmat_page']=role;m['base_srgb255']=tuple(round(c*255) for c in rgb);return m
white=mat('01 • Fleet ivory clearcoat','e3e7e4',.34,.16,66);br=mat('02 • Weathered steel','65727b',.5,.78,67);frame=mat('03 • Black subframe','343c41',.67,.56,68);tyre=mat('04 • Sidewall NR-SBR','252a2f',.88,.02,69);g=mat('05 • Opaque laminated vehicle glazing','273f4f',.13,.34,70);plastic=mat('06 • Moulded charcoal','384249',.72,.03,71);rim=mat('07 • Disc wheel zinc','b2bcc0',.32,.84,72);silver=mat('08 • Chrome rod','c7cecf',.19,.91,73);red=mat('09 • Red rear marking','d54937',.38,.09,74);amber=mat('10 • Amber lens','f8ad44',.24,.04,75);clear=mat('11 • Headlamp lens','e2e9e7',.19,.06,76);blue=mat('12 • Lift linkage','465867',.61,.49,77)
# Local geometry converted directly to dimensions; separate editable shell, joints, glazing, wheels.
def obj(n,verts,faces,m,loc=(0,0,0),par=None,bev=0):
 me=bpy.data.meshes.new(n);me.from_pydata(verts,[],faces);me.update();o=bpy.data.objects.new(n,me);C.objects.link(o);o.location=loc;me.materials.append(m)
 if par:o.parent=par;o.matrix_parent_inverse=par.matrix_world.inverted()
 if bev:
  mod=o.modifiers.new('Rolled or pressed edge','BEVEL');mod.width=bev;mod.segments=2
 return o
def empty(n,loc,par=None):
 o=bpy.data.objects.new(n,None);C.objects.link(o);o.location=loc;o.empty_display_size=.1
 if par:o.parent=par;o.matrix_parent_inverse=par.matrix_world.inverted()
 bpy.context.view_layer.update();return o
def cub(n,loc,dim,m,par=None,b=0):
 a,h,d=(q/2 for q in dim)
 return obj(n,[(x,y,z)for z in(-d,d)for y in(-h,h)for x in(-a,a)],[(0,2,3,1),(4,5,7,6),(0,1,5,4),(1,3,7,5),(3,2,6,7),(2,0,4,6)],m,loc,par,b)
def profile(n,xz,ya,yb,m,par=None,b=0):
 l=len(xz)
 return obj(n,[(x,y,z)for y in (ya,yb)for x,z in xz],[tuple(range(l)),tuple(range(2*l-1,l-1,-1))]+[(i,i+l,(i+1)%l+l,(i+1)%l)for i in range(l)],m,par=par,bev=b)
def cyl(n,a,b,r,m,par=None,N=16,r2=None):
 a,b=Vector(a),Vector(b); u=(b-a).normalized();t=u.cross(Vector((0,0,1)) if abs(u.z)<.9 else Vector((0,1,0))).normalized();v=u.cross(t)
 vs=[tuple(p+rr*(cos(j*2*pi/N)*t+sin(j*2*pi/N)*v))for p,rr in [(a,r),(b,r if r2==None else r2)]for j in range(N)]
 o=obj(n,vs,[tuple(range(N-1,-1,-1)),tuple(range(N,2*N))]+[(i,(i+1)%N,(i+1)%N+N,i+N)for i in range(N)],m,par=par)
 for q in list(o.data.polygons)[2:]:q.use_smooth=True
 return o
def pipe(n,points,r,m,par=None):
 for i,(a,b)in enumerate(zip(points,points[1:])):cyl(n+' '+str(i),a,b,r,m,par,10)
def xsect(n,sects,m,b=0,par=None):
 # Each station x, half-width, floor and crown; bevel top shoulders and sill.
 vs=[];N=8
 for x,w,z,h in sects:
  vs.extend([(x,y,t) for y,t in[(-w+.09,z),(-w,z+min(.10,.21*(h-z))),(-w,h-min(.12,.26*(h-z))),(-w+.11,h),(w-.11,h),(w,h-min(.12,.26*(h-z))),(w,z+min(.10,.21*(h-z))),(w-.09,z)]])
 k=len(sects)-1;return obj(n,vs,[tuple(range(N)),tuple(range((k+1)*N-1,k*N-1,-1))]+[(s*N+j,(s+1)*N+j,(s+1)*N+(j+1)%N,s*N+(j+1)%N)for s in range(k)for j in range(N)],m,par=par,bev=b)
def anim(o,axis,angles):
 o.rotation_mode='XYZ'
 for f,a in angles:o.rotation_euler[axis]=math.radians(a);o.keyframe_insert(data_path='rotation_euler',frame=f)
 sc.frame_set(1);bpy.context.view_layer.update()
collection('01 | Frame and running gear')
for s in (-1,1):
 cub('Box longitudinal', (3.65,.505*s,.725),(5.6,.14,.225),frame,b=.018)
for x in [1,2.42,3.3,4.3,5.55,6.45]:cub('Bolted crossmember',(x,0,.72),(.12,1.14,.12),br)
for x in [1.685,4.935]:
 cyl('Axle beam',(x,-.96,.522),(x,.96,.522),.083,frame)
 for s in (-1,1):cub('Suspension mounting block',(x,s*.5,.636),(.39,.16,.13),plastic,b=.04)
for s in [-1,1]:
 for x0 in [2.79,3.7,4.15]:
  cub('Side guard stays',(x0,.94*s,.79),(.05,.044,.48),br)
 for z in [.495,.728]:cub('Side guard extrusions',(3.41,1.031*s,z),(1.86,.064,.10),rim,b=.017)
cub('Nearside tank',(3.25,-.68,.74),(1.0,.48,.50),br,b=.065)
for x in [2.85,3.62]:cub('Tank retaining band',(x,-.68,.74),(.053,.49,.515),frame,b=.03)
collection('02 | Wheels • six tyres, four hubs')
R=(22.5*.0254+2*.295*.8)/2
def tyreform(n,x,y,m,par):
 # stepped toroidal section, nominal tyre dimensions 295/80R22.5
 sec=[(-.1475,.319),(-.1475,.38),(-.136,.464),(-.107,R),(.107,R),(.136,.464),(.1475,.38),(.1475,.319),(.111,.286),(-.111,.286)]
 N=48;vs=[(x+r*cos(2*pi*j/N),y+d,R+r*sin(2*pi*j/N))for d,r in sec for j in range(N)]
 o=obj(n,vs,[(k*N+j,k*N+(j+1)%N,((k+1)%len(sec))*N+(j+1)%N,((k+1)%len(sec))*N+j)for k in range(len(sec))for j in range(N)],m,par=par)
 for p in o.data.polygons:p.use_smooth=True
for x,tag,rear in [(1.685,'F',False),(4.935,'R',True)]:
 for side in [-1,1]:
  name=tag+('L' if side<0 else 'R');y=side*.961
  pivot=empty('Wheel pivot '+name,(x,y,R));pivot['nominal_radius_m']=R
  tyreform(name+' outer casing',x,y,tyre,pivot)
  if rear:tyreform(name+' twin casing',x,y-side*.310,tyre,pivot)
  cyl(name+' rim well',(x,y-side*.126,R),(x,y+side*.122,R),.320,rim,pivot,48)
  cyl(name+' dish recess',(x,y+side*.115,R),(x,y+side*.134,R),.247,br,pivot,48)
  cyl(name+' hub',(x,y+side*.12,R),(x,y+side*.158,R),.133,rim,pivot,24,.103)
  for j in range(10):
   a=(j+.5)*pi/5;xx=x+.182*cos(a);zz=R+.182*sin(a)
   cyl(name+' wheel stud %02d'%j,(xx,y+side*.131,zz),(xx,y+side*.152,zz),.021,silver,pivot,6)
   a=j*pi/5;xx=x+.263*cos(a);zz=R+.263*sin(a)
   cyl(name+' dark vent %02d'%j,(xx,y+side*.122,zz),(xx,y+side*.128,zz),.029,plastic,pivot,12)
collection('03 | Elite+ narrow low-entry cab')
# lower cab side wraps its actual front wheel aperture to avoid tyre/cab intersection
arch=[(1.685+.565*cos(a*pi/12),.526+.565*sin(a*pi/12))for a in range(13)]
for s in (-1,1):
 p=[(.025,.50),(.080,1.30),(.30,2.68),(.43,2.986),(.58,3.10),(1.88,3.12),(2.12,2.98),(2.13,1.28),(2.20,1.13),(2.21,1.02),(2.17,.82)]+arch[2:11]+[(1.13,.48),(.70,.48),(.69,.68),(.23,.68),(.22,.50)]
 profile('Cab side cab shell '+str(s),p,s*1.009,s*1.037,white,b=.014)
 # Door faces above/around tyre, graphically divided from apertures by black rubber seals
 profile('Door skin seam '+str(s),[(.115,1.07),(.148,1.44),(.32,2.65),(.51,2.99),(1.37,3.05),(1.47,2.85),(1.49,1.28),(1.22,1.08),(.96,.62),(.36,.68)],s*1.036,s*1.045,plastic,b=.015)
 profile('Door skin '+str(s),[(.14,1.09),(.18,1.45),(.35,2.62),(.53,2.96),(1.35,3.021),(1.44,2.83),(1.456,1.3),(1.19,1.09),(.94,.657),(.38,.704)],s*1.045,s*1.054,white,b=.015)
 profile('Wide door window seal '+str(s),[(.193,1.64),(.354,2.71),(.53,2.966),(1.33,2.978),(1.39,2.825),(1.395,1.86),(.62,1.72)],s*1.053,s*1.062,plastic,b=.018)
 profile('Dark door window '+str(s),[(.225,1.68),(.38,2.70),(.548,2.93),(1.30,2.94),(1.35,2.803),(1.36,1.89),(.63,1.76)],s*1.06,s*1.068,g,b=.012)
 cub('Window divider',(1.078,s*1.073,2.38),(.028,.015,1.06),plastic,b=.01)
 profile('Lower vision seal '+str(s),[(.19,1.48),(.25,.88),(.60,.79),(.77,1.44)],s*1.053,s*1.063,plastic,b=.008)
 profile('Lower vision pane '+str(s),[(.224,1.45),(.277,.906),(.577,.822),(.731,1.424)],s*1.062,s*1.07,g,b=.008)
 cub('Door release',(1.35,s*1.073,1.63),(.141,.026,.04),plastic,b=.009)
 cub('Low entry step top at 495mm',(.475,s*.953,.470),(.47,.262,.050),br,b=.013)
 for j in range(6):cub('Step traction',(.29+.068*j,s*.97,.494),(.017,.18,.002),plastic)
 profile('Fixed aft quarter seal',[(1.425,1.477),(2.045,1.46),(2.065,2.71),(1.42,2.78)],s*1.039,s*1.057,plastic,b=.010)
 profile('Fixed aft quarter glazing',[(1.48,1.51),(2.007,1.50),(2.025,2.675),(1.476,2.716)],s*1.056,s*1.067,g,b=.009)
 profile('Pressed fender border',[(1.12,.56),(1.155,.80),(1.28,1.025),(1.48,1.158),(1.69,1.208),(1.91,1.16),(2.095,1.025),(2.22,.82),(2.22,.69),(2.133,.85),(2.006,1.005),(1.84,1.094),(1.677,1.113),(1.485,1.08),(1.306,.96),(1.20,.812)],s*1.04,s*1.085,plastic,b=.006)
 for zz in [2.48,2.64]:pipe('Mirror stay',[(.39,s*1.06,zz),(.30,s*1.175,zz),(.22,s*1.19,zz)],.012,frame)
 cub('Mirror pod',(.215,s*1.19,2.55),(.085,.105,.35),plastic,b=.032)
 cub('Mirror face',(.261,s*1.19,2.55),(.01,.083,.31),br,b=.013)
xsect('Crowned cab roof',[(.358,.935,2.755,2.875),(.43,1.005,2.798,2.965),(.62,1.036,2.854,3.018),(1.82,1.037,2.96,3.146),(2.085,.99,2.97,3.08)],white,.012)
cub('Cab back panel',(2.079,0,1.995),(.09,2.04,1.96),white,b=.048)
for sy,h in [(1,.794),(-1,.849)]:cub('Driver platform' if sy>0 else 'Passenger platform',(.64,sy*.46,h-.030),(.96,.88,.06),frame,b=.015)
cub('Rear cab deck',(1.58,0,1.202),(.81,1.77,.06),frame,b=.03)
# faceted panoramic screen: angled crown/back-sweep of outer glass; no source images
def front(n,z0,z1,x0,x1,w,m,gap=0):
 Y=[-1,-.88,0,.88,1]; vs=[]
 for z,x in [(z0,x0),(z1,x1)]:
  for yy in Y:vs.append((x+.079*abs(yy)**4,yy*w,z-.021*abs(yy)**3))
 return obj(n,vs,[(i,i+1,i+6,i+5) for i in range(4)],m)
front('Front outer screen gasket',1.54,2.825,.075,.252,1.002,plastic);front('Panoramic windscreen',1.59,2.793,.062,.236,.976,g)
front('Front header continuous',2.779,2.953,.222,.360,1.005,white)
for s in [-1,1]:
 pipe('Front gutter corner',[(.071,s*.96,1.59),(.202,s*.98,2.25),(.308,s*.98,2.797)],.020,plastic)
for sy in [-1,1]:
 cub('Roof amber identifier',(.352,sy*.77,2.880),(.065,.31,.049),amber,b=.009)
 cub('Marker plinth',(.37,sy*.77,2.879),(.056,.34,.066),plastic,b=.012)
xsect('Frontal mask',[(.012,.98,.47,1.53),(.11,1.03,.44,1.58),(.36,1.012,.49,1.55)],white,.019)
cub('Bumper datum',(0.063,0,.478),(.126,1.958,.207),white,b=.03)
cub('Lower grille',(-.0+.022,0,.83),(.025,1.136,.355),plastic,b=.037)
for z in [.73,.80,.87,.94]:cub('Grille blade',(.004,0,z),(.008,1.095,.025),br,b=.004)
for s in (-1,1):
 cub('Headlamp surround',(.008,.807*s,.90),(.010,.37,.253),plastic,b=.004)
 cub('Headlamp reflector',(.002,.807*s,.925),(.002,.326,.132),br,b=.0005)
 for off in [-.074,.074]:
  cyl('Round inset beam',(.0011,(.807+off)*s,.926),(.0004,(.807+off)*s,.926),.052,clear,N=20)
 cub('Front indicator',(.0015,.807*s,.824),(.002,.31,.044),amber,b=.01)
 pipe('Wiper arm',[(.058,s*.524,1.535),(.131,s*.264,1.88),(.155,s*.02,1.938)],.013,frame)
 pipe('Wiper blade',[(.111,s*.50,1.79),(.171,s*.055,2.11)],.014,plastic)
cub('Upper front grille',(.051,0,1.303),(.022,.91,.14),white,b=.014)
collection('04 | OL10N body, chassis and splash guards')
xsect('OL10N smooth compaction body',[(2.335,1.012,1.114,3.314),(2.49,1.09,1.05,3.30),(2.94,1.117,1.025,3.315),(4.22,1.125,1.01,3.34),(5.20,1.117,1.08,3.36),(5.49,1.092,1.2,3.26)],white,.015)
for s in (-1,1):
 for z in [1.28,3.14]:
  pipe('Body rolled seam',[(2.50,1.09*s,z),(3.03,1.119*s,z+.03),(4.22,1.125*s,z+.035),(5.18,1.118*s,z+.015),(5.41,1.095*s,z)],.012,br)
 profile('Rear wheel splash crown',[(4.32,.63),(4.38,1.065),(4.58,1.182),(5.31,1.18),(5.52,1.06),(5.57,.65),(5.50,.67),(5.46,1.01),(5.26,1.12),(4.63,1.12),(4.45,1.016),(4.39,.64)],s*.831,s*1.113,plastic,b=.01)
 cub('Rear mud flap',(5.546,s*.964,.525),(.04,.285,.47),tyre,b=.012)
 for x in [2.63,3.04,3.83,4.21,5.55]:cub('Side marker',(x,s*1.114,1.23),(.095,.025,.051),amber,b=.01)
xsect('Raised body roof pressing',[(3.74,.57,3.285,3.32),(3.94,.61,3.312,3.452),(4.84,.61,3.325,3.48),(5.14,.59,3.317,3.454)],white,.009)
for sy in [-1,1]:
 cyl('Hopper top rail',(5.12,sy*.94,3.443),(5.48,sy*.94,3.443),.036,br,N=16)
colmark=mat('13 • side conspicuity yellow','dcc054',.58,.09,74)
for sy in [-1,1]:
 for i in range(11):cub('Side conspicuity panel',(2.59+i*.258,sy*1.119,1.404),(.235,.012,.036),colmark,b=.004)
collection('05 | Tailgate and lifting equipment • illustrative rig')
gate=empty('Controller | rear tailgate',(5.18,0,3.37));gate['note']='illustrative art pivot, not verified manufacturer kinematics'
for s in (-1,1):
 p=[(5.08,3.346),(5.18,3.466),(5.41,3.469),(5.65,3.375),(6.55,3.10),(7.075,2.985),(7.119,2.90),(7.15,.682),(6.81,.395),(6.29,.359),(5.88,.64),(5.56,.928),(5.45,1.23),(5.34,2.31)]
 profile('Swept tailgate cheek '+str(s),p,s*.992,s*1.105,white,gate,.015)
 profile('Lift guard dark fascia '+str(s),[(5.40,3.12),(5.56,3.03),(6.81,.70),(6.79,.57),(6.61,.72),(5.51,2.57)],s*1.108,s*1.113,plastic,gate,.009)
 cyl('Hinge cap',(5.18,s*1.064,3.37),(5.18,s*1.125,3.37),.092,br,gate,24)
 cyl('Press cylinder',(5.45,s*1.104,3.07),(6.22,s*1.104,1.67),.052,blue,gate)
 cyl('Press rod',(6.22,s*1.104,1.67),(6.73,s*1.104,.72),.030,silver,gate)
 for j in range(4):
  x=6.99-j*.027;z=1.40+j*.13
  cub('Reflective corner marker',(x,s*1.105,z),(.097,.012,.068),red,gate,b=.007)
# Rear hopper opening remains empty between solid cheek panels; folded hopper, roof and pad
xsect('Upper tailgate hood',[(5.18,1.083,2.84,3.478),(5.47,1.074,2.88,3.501),(6.38,1.058,2.79,3.152),(7.086,1.044,2.63,2.998)],white,.015,gate)
profile('Hopper folded floor',[(6.05,.58),(6.27,.40),(6.69,.43),(7.107,.84),(7.14,1.105),(7.018,1.125),(6.99,.90),(6.63,.58),(6.33,.53),(6.15,.65)],-.996,.996,br,gate,.01)
cub('Hopper dark pack panel',(6.39,0,1.705),(.20,1.955,1.94),br,gate,b=.07)
for z in [1.145,1.36,2.536,2.68]:cub('Rear frame crossbar',(7.105,0,z),(.082,2.000,.087),rim,gate,b=.018)
for y in [-.76,-.43,.0,.43,.76]:cub('Hopper pressed stiffener',(6.504,y,1.99),(.046,.05,.81),br,gate,b=.019)
for y in [-.57,.57]:cub('Pack head dark housing',(6.89,y,2.61),(.36,.41,.19),plastic,gate,b=.064)
for s in [-1,1]:
 cub('Rear lamp spine',(7.133,s*1.028,1.872),(.051,.095,2.06),red,gate,b=.009)
 for j,z in enumerate([2.81,2.67,.836]):cub('Rear light pack',(7.167,s*1.024,z),(.024,.138,.085),[red,amber,clear][j],gate,b=.009)
 cyl('Rear beacon foot',(7.015,s*.955,2.969),(7.015,s*.955,3.052),.075,frame,gate,24)
 cyl('Rear amber warning dome',(7.015,s*.955,3.052),(7.015,s*.955,3.178),.070,amber,gate,24,.054)
 for x in [6.74,6.928]:cub('Recessed tailgate flank handle',(x,s*1.116,1.86),(.064,.020,.25),plastic,gate,b=.018)
 for j in range(3):cub('Rear safety strip',(6.57,s*(.25+j*.235),2.823),(.019,.19,.065),red,gate,b=.008)
lift=empty('Controller | Beta lifter visual only',(7.045,0,1.026),gate)
for s in [-1,1]:
 profile('Lifter link arm '+str(s),[(6.997,1.055),(7.11,1.115),(7.57,.84),(7.77,.68),(7.75,.586),(7.58,.63),(7.18,.82),(7.01,.91)],s*.72,s*.81,blue,lift,.016)
 pipe('Lifter safety rail',[(7.42,s*.80,.66),(7.42,s*.87,1.31),(7.28,s*.87,1.59)],.031,br,lift)
 for j in range(2):
  x,y,z=[(7.046,s*.77,1.026),(7.583,s*.77,.758)][j];cyl('Lift pivot pin',(x,y-.07,z),(x,y+.07,z),.062,rim,lift,20)
cyl('Lifter cross-shaft',(7.47,-.80,.742),(7.47,.80,.742),.077,frame,lift,24)
cub('Two lip carrier',(7.658,0,.768),(.19,1.344,.326),blue,lift,b=.034)
for s in [-1,1]:
 cub('Individual lift comb',(7.733,s*.332,.932),(.121,.595,.078),rim,lift,b=.01)
 for j in range(7):cub('Lifter top comb tooth',(7.795,s*.331+(j-3)*.082,.974),(.094,.047,.097),rim,lift,b=.009)
anim(lift,1,[(1,0),(25,-48),(49,0),(96,0)]);anim(gate,1,[(1,0),(49,0),(74,-36),(96,0)])
sc.frame_set(1);sc['reference']='St Helier v6 (2025) p17 build 36066; nominal only. Not Hackney exact.';sc['coordinates']='X rearward, +Y driver side, +Z up. Width quoted excludes mirror stalks; tolerances include projections.'
# Coherent shell winding and editable metre-scale UVs, including pre-modifier panels.
import bmesh
# Fitted 2.250m body envelope; the separately declared mirror stalks/pods are unmeasured.
# Recess thin side gear into its wall mounting instead of widening the body datum.
bpy.context.view_layer.update()
for o in sc.objects:
 if o.type!='MESH' or o.name.startswith('Mirror'):continue
 yy=[(o.matrix_world@v.co).y for v in o.data.vertices];wide=max(yy)-min(yy)
 if max(yy)>1.12501 and min(yy)>0:
  o.location.y-=max(yy)-1.125
 elif min(yy)<-1.12501 and max(yy)<0:
  o.location.y+=-1.125-min(yy)
bpy.context.view_layer.update()
for o in sc.objects:
 if o.type!='MESH':continue
 me=o.data;bm=bmesh.new();bm.from_mesh(me);bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces));bm.to_mesh(me);bm.free();me.update()
 uv=me.uv_layers.new(name='Metric panel map')
 for face in me.polygons:
  axis=max(range(3),key=lambda i:abs(face.normal[i]));i,j=((1,2),(0,2),(0,1))[axis]
  for li in face.loop_indices:
   q=me.vertices[me.loops[li].vertex_index].co;uv.data[li].uv=(q[i],q[j])
# Useful fresh-open composition for editing, rather than the factory origin.
for scr in bpy.data.screens:
 for ar in scr.areas:
  if ar.type=='VIEW_3D':
   sp=ar.spaces.active;sp.region_3d.view_location=(3.9,0,1.6);sp.region_3d.view_rotation=Vector((6,-8,-3)).to_track_quat('-Z','Y');sp.region_3d.view_distance=11
   sp.shading.color_type='MATERIAL';sp.shading.light='STUDIO';sp.shading.show_cavity=True;sp.shading.cavity_type='WORLD';sp.overlay.show_floor=False
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(P/'ElitePlus-18t-OL10N-Beta2.blend'),compress=True)
