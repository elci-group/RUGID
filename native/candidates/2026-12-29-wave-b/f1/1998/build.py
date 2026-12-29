import bpy, math, json, os, hashlib
from mathutils import Vector, Matrix, Quaternion
from math import sin,cos,pi,sqrt
P='/tmp/teef-f1-1998'
bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False)
for c in list(bpy.data.collections):
 if c.name!='Collection':bpy.data.collections.remove(c)
scene=bpy.context.scene
scene.unit_settings.system='METRIC'
scene.unit_settings.scale_length=1.0
def col(n):
 c=bpy.data.collections.new(n);scene.collection.children.link(c);return c
C={n:col(n) for n in ['01 survival cell / chassis','02 aerodynamic bodywork','03 front fixed wing','04 rear fixed wing','05 wheel assemblies','06 suspension and braking','07 cockpit / safety','08 powertrain and cooling','09 livery / hardware','10 audit stage']}
def material(n,c,metal,rough,role,thick,physics):
 m=bpy.data.materials.new(n);m.diffuse_color=(*c,1);m.use_nodes=True
 p=m.node_tree.nodes.get('Principled BSDF');p.inputs['Base Color'].default_value=(*c,1);p.inputs['Metallic'].default_value=metal;p.inputs['Roughness'].default_value=rough
 m['texmat_role']=role;m['tm_shell_thickness_m']=thick;m['tm_qualification']='candidate material mapping; native cook/physical calibration HOLD';m['tm_physics_candidate']=physics
 return m
M={}
for n,c,metal,rough,role,t,ph in [
 ('olive',(.184,.296,.078),.23,.26,'paint.lacquer_stack',.00015,'base/clear on carbon'),
 ('cream',(.846,.791,.672),.25,.24,'paint.lacquer_stack',.00015,'base/clear on carbon'),
 ('slate',(.014,.023,.025),.20,.25,'paint.lacquer_stack',.00015,'base/clear on carbon'),
 ('ivory',(.92,.96,.97),.16,.26,'paint.logo',.00012,'transfer print'),
 ('carbon',(.025,.029,.035),.26,.34,'composite.carbon_epoxy',.004,'anisotropic laminate proxy'),
 ('rubber',(.013,.015,.019),.0,.73,'rubber.tyre_grooved',.014,'thermal/slip candidate'),
 ('rim',(.24,.29,.35),.78,.28,'alloy.magnesium',.004,'unqualified alloy shell'),
 ('steel',(.31,.34,.39),.82,.23,'steel.machined',.008,'bulk metal candidate'),
 ('titanium',(.31,.26,.22),.72,.31,'titanium.exhaust',.002,'hot alloy candidate'),
 ('carbon_brake',(.08,.08,.075),.12,.59,'carbon_carbon.brake_disc',.027,'thermal/friction candidate'),
 ('ceramic',(.63,.57,.44),.12,.42,'ceramic.insulator',.003,'thermal candidate'),
 ('copper',(.50,.17,.05),.76,.28,'copper.conductor',.004,'electrical candidate'),
 ('battery',(.09,.12,.18),.35,.27,'hybrid.energy_storage_enclosure',.006,'unqualified enclosure'),
 ('leather',(.045,.05,.06),0,.69,'polymer.seat_foam',.035,'deformable padding proxy'),
 ('glass',(.055,.24,.30),.14,.14,'glass.display_cover',.003,'separate display lens'),
 ('lamp',(.74,.02,.016),.22,.23,'optical.led_lens',.003,'emitter proxy'),
 ('mark',(.92,.74,.08),.1,.45,'rubber.sidewall_marking',.0002,'decorative film'),
 ('fuel_bladd',(.013,.015,.019),0,.73,'rubber.fuel_bladd',.003,'fuel-compatible bladder proxy; qualification HOLD'),
 ('switch',(.92,.74,.08),.1,.45,'polymer.control_switch',.004,'electrical mechanical candidate'),
 ('mirror',(.055,.24,.30),.14,.14,'glass.mirror_reflector',.003,'separate reflective mirror class; optical calibration HOLD'),
 ('plank',(.26,.118,.043),0,.59,'composite.skid_block',.010,'density proxy 1.38; wear unqualified'),
 ('caliper',(.31,.34,.36),.72,.32,'alloy.aluminium_brake_caliper',.008,'geometry proxy; modulus unverified'),
 ('stage',(.09,.105,.12),.02,.65,'tarmac.reference',.1,'visual stage, not a friction proof')]:
 M[n]=material(n,c,metal,rough,role,t,ph)

# mesh primitives. All custom object coordinates are in world metres until put under a rigid pivot.
def mesh(n,verts,faces,mat,section,smooth=False):
 me=bpy.data.meshes.new(n+' geometry');me.from_pydata(verts,[],faces);me.update()
 o=bpy.data.objects.new(n,me);C[section].objects.link(o);o.data.materials.append(M[mat]);o['texmat_role']=M[mat]['texmat_role'];o['assembly_section']=section
 # explicit area UV projection for native texturing (dominant normal of each polygon).
 uv=me.uv_layers.new(name='TexMatMetricUV')
 for p in me.polygons:
  ax=max(range(3),key=lambda a:abs(p.normal[a]))
  axes=[a for a in range(3) if a!=ax]
  for li in p.loop_indices:
   v=me.vertices[me.loops[li].vertex_index].co
   uv.data[li].uv=(v[axes[0]],v[axes[1]])
  p.use_smooth=smooth
 return o
def move_to(o,section):
 for c in list(o.users_collection):c.objects.unlink(o)
 C[section].objects.link(o)
def box(n,ctr,sz,mat,section,bevel=.0):
 x,y,z=ctr;a,b,c=[s/2 for s in sz];v=[(x+i*a,y+j*b,z+k*c) for i,j,k in [(-1,-1,-1),(-1,-1,1),(-1,1,1),(-1,1,-1),(1,-1,-1),(1,-1,1),(1,1,1),(1,1,-1)]]
 o=mesh(n,v,[(0,3,2,1),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)],mat,section)
 if bevel:
  mo=o.modifiers.new('edge relief','BEVEL');mo.width=bevel;mo.segments=2
  bpy.context.view_layer.objects.active=o;o.select_set(True);bpy.ops.object.modifier_apply(modifier=mo.name);o.select_set(False)
 return o
def tube(n,points,r,mat,section,N=12):
 pts=[Vector(p) for p in points];vs=[];fs=[]
 for j,p in enumerate(pts):
  t=(pts[min(j+1,len(pts)-1)]-pts[max(0,j-1)]).normalized()
  q=Vector((0,0,1)) if abs(t.z)<.93 else Vector((1,0,0))
  u=t.cross(q).normalized();v=t.cross(u).normalized()
  for i in range(N):
   a=2*pi*i/N;vs.append(tuple(p+r*(cos(a)*u+sin(a)*v)))
 for j in range(len(pts)-1):
  for i in range(N):fs.append((j*N+i,j*N+(i+1)%N,(j+1)*N+(i+1)%N,(j+1)*N+i))
 fs.append(tuple(reversed(range(N))));fs.append(tuple((len(pts)-1)*N+i for i in range(N)))
 return mesh(n,vs,fs,mat,section,True)
def lathe_axis(n,origin,axis,profile,mat,sec,N=32):
 a=Vector(axis).normalized();q=Vector((1,0,0)) if abs(a.x)<.93 else Vector((0,0,1));u=a.cross(q).normalized();v=a.cross(u).normalized()
 vs=[tuple(Vector(origin)+height*a+rad*(cos(2*pi*i/N)*u+sin(2*pi*i/N)*v)) for height,rad in profile for i in range(N)]
 fs=[]
 for j in range(len(profile)):
  jj=(j+1)%len(profile)
  for i in range(N):fs.append((j*N+i,jj*N+i,jj*N+(i+1)%N,j*N+(i+1)%N))
 return mesh(n,vs,fs,mat,sec,True)
def lathe_y(n,ctr,profile,mat,section,N=80):
 # ring profile in local axial y / radial plane, explicit toroidal cross-section
 cx,cy,cz=ctr;v=[(cx+r*cos(i*2*pi/N),cy+a,cz+r*sin(i*2*pi/N)) for a,r in profile for i in range(N)]
 f=[]
 for j in range(len(profile)):
  jj=(j+1)%len(profile)
  for i in range(N):f.append((j*N+i,jj*N+i,jj*N+(i+1)%N,j*N+(i+1)%N))
 return mesh(n,v,f,mat,section,True)
def ell_loft(n,rings,mat,section,N=40,power=1.0):
 # x, lateral center, lateral radius, vertical center, vertical radius
 v=[];f=[]
 for x,y,w,z,h in rings:
  for i in range(N):
   a=2*pi*i/N;cc=cos(a);ss=sin(a)
   v.append((x,y+w*math.copysign(abs(cc)**power,cc),z+h*math.copysign(abs(ss)**power,ss)))
 for j in range(len(rings)-1):
  f.extend((j*N+i,j*N+(i+1)%N,(j+1)*N+(i+1)%N,(j+1)*N+i) for i in range(N))
 f.append(tuple(reversed(range(N))));f.append(tuple((len(rings)-1)*N+i for i in range(N)))
 return mesh(n,v,f,mat,section,True)
def parent_at(o,root):
 w=o.matrix_world.copy();o.parent=root;o.matrix_world=w
def pivot(n,ctr,section,parent=None):
 o=bpy.data.objects.new(n,None);C[section].objects.link(o);o.empty_display_type='PLAIN_AXES';o.empty_display_size=.09;o.location=ctr
 bpy.context.view_layer.update()
 if parent:parent_at(o,parent)
 return o
root=pivot('F1 1998 / PISTACHIO INK | native X forward Y left Z up',(0,0,0),'01 survival cell / chassis')
root['model_year']=1998;root['qualification']='REGULATION INFORMED ART CANDIDATE / NO FIA HOMOLOGATION'
root['FIA_technical']='FIA Historic Database 1998 original scan; amendments completeness HOLD';root['native_mapping']='FIA X rearward, Y driver-right: Xfia=-Xnative, Yfia=-Ynative, Zfia=Znative-floor'
# X forward. Authored 3.05m wheelbase; neutral reference plane Z=.060m.
ch='01 survival cell / chassis';body='02 aerodynamic bodywork';fw='03 front fixed wing';rw='04 rear fixed wing';susp='06 suspension and braking';wh='05 wheel assemblies';cock='07 cockpit / safety';eng='08 powertrain and cooling';liv='09 livery / hardware'
objects=[]
def own(o,p=root):parent_at(o,p);return o

front_x=1.54;rear_x=-1.51;front_track=1.465;rear_track=1.405;rf=.322;rr=.327;wf=.312;wr=.372
ref=.060;step=ref+.050;fr=front_x-rf;rrf=rear_x+rr
# 1998 high nose, high cockpit shoulders, sculpted airbox and stepped floor.
own(ell_loft('1998 survival cell lower tub',[(1.64,0,.11,.245,.105),(1.25,0,.18,.285,.155),(.95,0,.23,.306,.169),(.66,0,.285,.342,.218),(.42,0,.30,.260,.132),(-.11,0,.31,.252,.135),(-.40,0,.285,.285,.17),(-.55,0,.25,.32,.18)],'carbon',ch,N=48,power=.55))
nose=own(ell_loft('1998 elevated nose coachwork',[(2.59,0,.045,.324,.047),(2.46,0,.071,.353,.080),(2.23,0,.095,.392,.10),(1.85,0,.133,.432,.115),(1.54,0,.159,.457,.127),(1.18,0,.194,.461,.154),(.89,0,.241,.451,.190),(.63,0,.29,.439,.231)],'slate',body,N=48,power=.66))
# Sculpted sidepod shells with genuine open radiator mouth (outer and inner loft surfaces).
def duct_shell(n,rs,mat,sec,N=48):
 v=[]
 for ri,(x,y,w,z,h) in enumerate(rs):
  for layer in (0,1):
   for i in range(N):
    a=2*pi*i/N;cw=math.copysign(abs(cos(a))**.55,cos(a));sh=math.copysign(abs(sin(a))**.55,sin(a))
    q=.020 if layer else 0
    v.append((x,y+(w-q)*cw,z+(h-q)*sh))
 f=[]
 for ri in range(len(rs)-1):
  for layer in (0,1):
   for i in range(N):
    a=ri*2*N+layer*N+i;b=ri*2*N+layer*N+(i+1)%N;c=b+2*N;d=a+2*N
    f.append((a,b,c,d)if layer==0 else (d,c,b,a))
 for ri in (0,len(rs)-1):
  for i in range(N):
   a=ri*2*N+i;b=ri*2*N+(i+1)%N;c=b+N;d=a+N;f.append((a,b,c,d)if ri==0 else (d,c,b,a))
 return own(mesh(n,v,f,mat,sec,True))
for side in [-1,1]:
 # A high, padded cockpit shoulder, not 1987 exposed low edge.
 own(ell_loft(f'Raised cockpit survival shoulder {side}',[(.64,side*.265,.060,.489,.200),(.48,side*.296,.047,.528,.185),(.17,side*.306,.046,.546,.175),(-.16,side*.302,.045,.575,.171),(-.39,side*.278,.048,.593,.158)],'olive',body,N=36,power=.65))
 own(ell_loft(f'Removable cockpit side headrest pad {side}',[(.39,side*.254,.027,.636,.044),(.13,side*.255,.029,.659,.047),(-.17,side*.250,.032,.679,.053),(-.35,side*.225,.038,.654,.050)],'leather',cock,N=24,power=.72))
 pod=duct_shell(f'Sidepod outer skin {side}',[(.63,side*.457,.145,.373,.172),(.48,side*.463,.182,.373,.222),(.13,side*.461,.198,.377,.250),(-.25,side*.435,.177,.369,.230),(-.62,side*.359,.143,.322,.168),(-.93,side*.299,.109,.259,.113),(-1.15,side*.237,.074,.223,.074)],'olive',body)
 # Real radiator face inset into a separately hollow intake; visibly louvred fins.
 own(box(f'Radiator dark backing {side}',(.39,side*.457,.379),(.025,.244,.278),'carbon',body,.004))
 for k in range(13):own(box(f'Radiator inlet fin {side}/{k}',(.418,side*.457+(k-6)*.017,.379),(.035,.009,.262),'rim',body,.001))
 # Late 90s bargeboard behind front tyres, outside the exclusion zone; free edges rounded proxy.
 own(ell_loft(f'Bargeboard vane {side}',[(.66,side*.362,.012,.305,.150),(.54,side*.387,.015,.285,.158),(.39,side*.432,.016,.263,.136),(.24,side*.449,.013,.232,.093)],'slate',body,N=20,power=.67))
 # Internal radiator is distinct, but not shown on external visual.
 rad=own(ell_loft(f'Cooling radiator package {side}',[(.30,side*.43,.10,.36,.12),(-.03,side*.42,.115,.32,.12)],'rim',eng,N=24,power=.55));rad.hide_render=True;rad.hide_set(True)
 # Compact mirror and stalk; rear-view mirror lens is separate role.
 own(ell_loft(f'Mirror housing {side}',[(.39,side*.372,.056,.699,.043),(.32,side*.373,.065,.699,.046),(.26,side*.372,.048,.693,.037)],'olive',body,N=24,power=.70))
 own(box(f'Rear-view mirror glass {side}',(.255,side*.372,.694),(.007,.092,.060),'mirror',body,.003))
 own(tube(f'Mirror stalk {side}',[(.33,side*.30,.633),(.34,side*.372,.681)],.010,'steel',body,12))
# One geometric connected stepped underfloor; longitudinal sections contain two horizontal lower planes and vertical step transition.
# Polygon station cross section repeated along X. Top and underside closure creates manifold shell.
stations=[(fr,.202),(.82,.30),(.74,.36),(.63,.647),(.20,.679),(-.36,.650),(-.78,.555),(rrf,.445),(-1.38,.345),(rear_x,.245)]
v=[];f=[]
for x,w in stations:
 v += [(x,-w,step),(x,-.20,step),(x,-.20,ref),(x,.20,ref),(x,.20,step),(x,w,step),(x,w,step+.025),(x,-w,step+.025)]
N=8
for j in range(len(stations)-1):
 f.extend((j*N+i,j*N+(i+1)%N,(j+1)*N+(i+1)%N,(j+1)*N+i)for i in range(N))
f += [tuple(reversed(range(N))),tuple((len(stations)-1)*N+i for i in range(N))]
floor=own(mesh('1998 single connected stepped underfloor',v,f,'carbon',body))
floor['reference_plane_world_z_m']=ref;floor['step_plane_world_z_m']=step;floor['reference_strip_width_m']=.400
# Figure 1 six real 50mm holes: positions measured from rear of front wheels and front of rear wheels.
plank=own(box('1998 300mm skid plank with six inspection holes',((fr+rear_x)/2,0,ref-.005),(fr-rear_x,.30,.010),'plank',body))
plank['specific_gravity_scenario']=1.38
holes=[(fr-.050,0),(fr-.750,-.100),(fr-.750,.100),(fr-1.500,-.100),(fr-1.500,.100),(rrf,0)]
for h,(x,y) in enumerate(holes):
 cutter=tube('temporary plank hole cutter',[(x,y,ref-.028),(x,y,ref+.018)],.025,'plank',body,N=48);bpy.context.view_layer.update()
 mo=plank.modifiers.new('Fig1 inspection hole '+str(h+1),'BOOLEAN');mo.operation='DIFFERENCE';mo.solver='EXACT';mo.object=cutter
 bpy.ops.object.select_all(action='DESELECT');plank.select_set(True);bpy.context.view_layer.objects.active=plank;bpy.ops.object.modifier_apply(modifier=mo.name);plank.select_set(False);bpy.data.objects.remove(cutter,do_unlink=True)
plank['inspection_hole_centres_m']=[list(x)for x in holes];plank['hole_diameter_m']=.05
# Natural-aspirated high ram-air intake: open forward oval into upper cover. Detachable central engine cover.
cowl=own(ell_loft('Sculpted high 1998 removable engine cover',[(-.35,0,.206,.577,.194),(-.50,0,.219,.642,.243),(-.62,0,.193,.704,.255),(-.76,0,.176,.679,.247),(-.92,0,.153,.596,.184),(-1.13,0,.118,.473,.138),(-1.36,0,.095,.337,.088),(-1.59,0,.065,.268,.054)],'cream',body,N=48,power=.68))
cowl['exploded_view_part']=True
intake=duct_shell('1998 hollow oval ram-air inlet',[(-.40,0,.103,.900,.061),(-.48,0,.103,.900,.077),(-.60,0,.101,.862,.079),(-.67,0,.087,.805,.055)],'olive',body,N=44)
own(box('Recessed airbox dark intake throat',(-.635,0,.842),(.016,.139,.079),'carbon',body,.006))
# Separate roll hoop (visible as part of airbox surround), with side braces. Not crash qualified.
own(tube('1998 fixed roll hoop safety structure',[(-.50,-.11,.62),(-.51,-.10,.89),(-.51,-.071,.976),(-.51,0,1.001),(-.51,.071,.976),(-.51,.10,.89),(-.50,.11,.62)],.022,'carbon',cock,16))
for side in [-1,1]:own(tube(f'Roll hoop rear brace {side}',[(-.51,side*.085,.935),(-.93,side*.12,.580)],.016,'steel',cock,14))
own(ell_loft('Driver seat deep sculpted pan',[(.48,0,.11,.277,.040),(.27,0,.148,.272,.060),(.03,0,.165,.287,.077),(-.20,0,.151,.350,.092),(-.38,0,.110,.455,.085)],'leather',cock,N=36,power=.62))
own(tube('Steering shaft',[(.70,0,.401),(.37,0,.563)],.014,'steel',cock,N=16))
# Late-90s smaller dashboard wheel / paddle architecture, no modern large screen.
own(lathe_axis('1998 compact oval steering rim',(.37,0,.563),(1,0,0),[(-.012,.118),(-.012,.139),(.012,.139),(.012,.118)],'leather',cock,64))
own(box('Steering wheel electronic fascia',(.37,0,.563),(.035,.18,.105),'carbon',cock,.012))
own(box('Compact era LCD fascia',(.344,0,.585),(.008,.078,.031),'glass',cock,.004))
for s in [-1,1]:
 own(box(f'Paddle shift lever {s}',(.402,s*.102,.559),(.018,.039,.110),'rim',cock,.005))
 for k in range(3):own(tube(f'Wheel button {s}/{k}',[(.344,s*(.054+k*.010),.55),(.338,s*(.054+k*.010),.55)],.005,'switch',cock,N=12))
 own(tube(f'Seat harness {s}',[(-.34,s*.095,.53),(-.13,s*.11,.386),(.12,s*.10,.344)],.014,'slate',cock,N=10))
# Pit refuel cover, visible externally within body envelope; no refuel animation or hazard simulation.
own(box('Flush refuelling connector cover',(-.37,.265,.685),(.112,.018,.082),'slate',body,.009))
def foil(n,sections,mat,sec,parent=root):
 # spanwise stations (y,x_le,z,chord,inc_deg,thickness_ratio). X le is front.
 # invert cslate for downforce geometry; physics coefficients not derived from mesh.
 v=[];N=18
 for y,leading,z,chord,inc,t in sections:
  a=math.radians(inc)
  for side in [1,-1]:
   vals=[i/(N-1) for i in range(N)] if side==1 else [1-i/(N-1) for i in range(N)]
   for u in vals:
    # nonzero minimum thickness at nose and closed physical trailing edge skin
    thick=max(.001,5*t*chord*(.2969*sqrt(max(u,0))-.126*u-.3516*u*u+.2843*u**3-.1015*u**4))
    cam=-.048*chord*4*u*(1-u)
    dx=-chord*u;dz=cam+side*thick
    v.append((leading+dx*cos(a)-dz*sin(a),y,z+dx*sin(a)+dz*cos(a)))
 n2=2*N;f=[]
 for j in range(len(sections)-1):
  f.extend((j*n2+i,j*n2+(i+1)%n2,(j+1)*n2+(i+1)%n2,(j+1)*n2+i) for i in range(n2))
 f += [tuple(reversed(range(n2))),tuple((len(sections)-1)*n2+i for i in range(n2))]
 return own(mesh(n,v,f,mat,sec,True),parent)
def plate(n,outline,y,thickness,mat,sec,parent=root):
 v=[(x,y+d,z) for d in [-thickness*.5,thickness*.5] for x,z in outline];L=len(outline)
 f=[tuple(reversed(range(L))),tuple(range(L,2*L))]+[(i,(i+1)%L,(i+1)%L+L,i+L) for i in range(L)]
 return own(mesh(n,v,f,mat,sec),parent)

# Fixed dual low front wings, swept span and curved endplates distinct from 1987. All surfaces ahead of wheel exclusion.
for side in [-1,1]:
 for name,x,z,c,inc,mat in [('Front wing fixed mainplane',2.40,.147,.37,-5,'slate'),('Front wing fixed upper flap',2.22,.212,.185,-15,'olive')]:
  st=[(side*y,x+(y-.10)*.027,z+(y-.10)*.012,c*(1.-.07*y),inc,.085)for y in [.09,.28,.50,.67]]
  if side<0:st.reverse()
  foil(name+f' {side}',st,mat,fw)
 # Edge manufactured thickness is 14mm proxy; full 5mm radiused forward edge held.
 plate(f'Front fixed endplate {side}',[(2.421,.123),(2.243,.119),(1.999,.146),(1.997,.258),(2.240,.277),(2.421,.236)],side*.679,.014,'olive',fw)
 own(ell_loft(f'Twin nose pylon {side}',[(2.24,side*.068,.030,.299,.116),(2.16,side*.093,.034,.260,.100),(2.08,side*.110,.028,.211,.068)],'carbon',fw,N=20,power=.7))
# Compact fixed rear wing: two closely packed lifting profiles plus lower beam, not modern DRS.
for name,x,z,c,inc,mat in [('Rear wing fixed lower profile',-1.675,.746,.270,-12,'slate'),('Rear wing fixed upper flap',-1.806,.778,.179,-23,'olive'),('Rear wing fixed supporting beam',-1.59,.40,.235,-8,'carbon')]:
 foil(name,[(y,x,z,c,inc,.085)for y in [-.475,-.23,0,.23,.475]],mat,rw)
for side in [-1,1]:
 plate(f'Rear fixed endplate {side}',[(-1.555,.38),(-1.96,.37),(-1.996,.828),(-1.91,.850),(-1.679,.815),(-1.679,.645)],side*.483,.016,'olive',rw)
 own(tube(f'Rear fixed pylon {side}',[(-1.43,side*.070,.30),(-1.63,side*.11,.53),(-1.73,side*.14,.73)],.023,'carbon',rw,N=16))
def wheel(name,x,y,r,w,front):
 ctr=(x,y,r);sgn=1 if y>0 else -1
 tread=.275 if front else .338; mounting_width=.286 if front else .345; rim_width=.300 if front else .359; rimR=.330/2; yy=y-sgn*w*.55; yyinner=sgn*(.14 if front else .20); dy0=yy-yyinner; dz0=-.045
 travel=pivot(f'{name} suspension upright | bump travel',ctr,susp,root)
 steer=pivot(f'{name} steer kingpin',(x,yy,r),susp,travel)
 spin=pivot(f'{name} wheel spin axle +Y',ctr,wh,steer)
 travel['suspension_travel_m']=.04;steer['steering_limit_deg']=16 if front else 0;spin['wheel_radius_m']=r
 # All tire section surfaces generated from closed axial/radial profile with true widest rubber sidewall
 grooves=3 if front else 4;centres=[tread*((k+1)/(grooves+1)-.5)for k in range(grooves)]
 # Genuine 360-degree circumferential recessed channels; authoring dimensions (not physical tyre specs).
 profile=[(-w*.50,r*.955),(-w*.48,r*.978),(-tread*.5,r*.998),(-tread*.48,r)]
 for g in centres:profile += [(g-.0075,r),(g-.0052,r-.004),(g+.0052,r-.004),(g+.0075,r)]
 profile += [(.48*tread,r),(.5*tread,r*.998),(.48*w,r*.978),(.5*w,r*.955),(rim_width*.5,rimR+.016),(mounting_width*.5,rimR+.002),(-mounting_width*.5,rimR+.002),(-rim_width*.5,rimR+.016)]
 tire=own(lathe_y(f'{name} grooved dry tyre',ctr,profile,'rubber',wh,92),spin)
 tire['groove_count']=grooves;tire['groove_centres_m']=centres;tire['groove_nominal_depth_m']=.004;tire['groove_nominal_open_width_m']=.015;tire['tread_width_m_nominal']=tread;tire['complete_casing_width_m_proxy']=w;tire['rim_mounting_diameter_m']=2*rimR;tire['rim_nominal_marketing_in']=13;tire['geometry_proxy']='1998 Art.12 casing envelope and period three-front/four-rear groove geometry; actual compound/loaded tyre HOLD'
 for s in [-1,1]:
  outer_y=s*(w*.5+.001)
  # embossed fine compound sidewall band: no real tyre supplier graphics
  own(lathe_y(f'{name} compound identification stripe {s}',ctr,[(outer_y,.247),(outer_y+.001*s,.247),(outer_y+.001*s,.254),(outer_y,.254)],'mark',wh,92),spin)
 # One actual magnesium rim barrel and seven exposed spokes, no rotating cover.
 barrel=[(-rim_width*.5,rimR-.011),(-rim_width*.5,rimR+.011),(-mounting_width*.5,rimR+.011),(-mounting_width*.5,rimR),(mounting_width*.5,rimR),(mounting_width*.5,rimR+.011),(rim_width*.5,rimR+.011),(rim_width*.5,rimR-.011)]
 own(lathe_y(f'{name} forged rim barrel | 13in nominal',ctr,barrel,'rim',wh,72),spin)
 for i in range(7):
  angle=2*pi*i/7;d=Vector((cos(angle),0,sin(angle)));c=Vector((x,y+sgn*rim_width*.385,r))
  own(tube(f'{name} exposed magnesium spoke {i}',[c+d*.045,c+d*.099,c+d*.156] ,.018,'rim',wh,12),spin)
 # hub and five inner drive pegs, stationary central axis with moving rotor
 own(lathe_y(f'{name} centre lock nut',ctr,[(sgn*w*.44,.02),(sgn*w*.48,.02),(sgn*w*.48,.051),(sgn*w*.44,.056)],'rim',wh,12),spin)
 own(lathe_y(f'{name} hub axle',ctr,[(-w*.36,.024),(-w*.36,.062),(w*.36,.062),(w*.36,.024)],'steel',wh,36),spin)
 for j in range(6):
  a=2*pi*j/6;dx=.085*cos(a);dz=.085*sin(a)
  own(tube(f'{name} hub drive peg {j}',[(x+dx,y-sgn*w*.35,r+dz),(x+dx,y+sgn*w*.31,r+dz)],.009,'steel',wh,N=10),spin)
 discY=-sgn*w*.24
 own(lathe_y(f'{name} carbon brake rotor',ctr,[(discY-.014,.079),(discY-.014,.137),(discY+.014,.137),(discY+.014,.079)],'carbon_brake',wh,72),spin)
 # stationary caliper, separate relationship to actual rotor plane
 own(box(f'{name} brake caliper body',(x-.124,y+discY,r+.015),(.068,.07,.095),'caliper',susp,.008),steer)
 own(tube(f'{name} upright outer stub',[(x,y-sgn*w*.54,r),(x,y-sgn*w*.25,r)],.033,'steel',susp,N=20),steer)
 own(box(f'{name} upright bearing casing',(x,y-sgn*w*.48,r),(.094,.058,.145),'rim',susp,.018),steer)
 for level,zoff in [('upper',.072),('lower',-.080)]:
  oz=r+zoff
  arm=pivot(f'{name} {level} fixed chassis hinge axis X',(x,yyinner,oz+.045),susp,root)
  arm['bump_rigid_link_check']=True
  for j,dx in enumerate([-.23,.23]):
   own(tube(f'{name} {level} wishbone {j}',[(x+dx,yyinner,oz+.045),(x,yy,oz)],.014 if level=='upper' else .017,'carbon',susp,N=12),arm)
  own(tube(f'{name} upright {level} pickup',[(x,yy,oz),(x,yy,r)],.027,'steel',susp,N=12),travel)
  fc=arm.driver_add('rotation_euler',0);dr=fc.driver;var=dr.variables.new();var.name='a';var.targets[0].id=travel;var.targets[0].data_path='["bump_rad"]';dr.expression='a'
 # inboard push/pull rods, spring and damper models
 yyinner=sgn*(.13 if front else .20);yy=y-sgn*w*.55
 own(tube(f'{name} pushrod',[(x-.055,yy,r-.06),(x+.01,yyinner,r+.14)],.012,'steel',susp))
 own(tube(f'{name} damper body',[(x-.17,yyinner,r+.10),(x+.08,yyinner,r+.10)],.019,'rim',susp))
 pts=[(x-.15+.20*t/144,yyinner+.025*cos(2*pi*6*t/144),r+.1+.025*sin(2*pi*6*t/144)) for t in range(145)]
 own(tube(f'{name} inboard helical spring',pts,.0035,'titanium',susp,N=6))
 # tie rods (front) or toe links (rear)
 own(tube(f'{name} '+('steering tie rod' if front else 'rear toe link'),[(x-.08,yy,r+.021),(x-.20,yyinner,r+.036)],.008,'steel',susp))
 if not front:own(tube(f'{name} driveshaft',[(x,0,r),(x,y-sgn*w*.48,r)],.021,'steel',eng,N=16))
 spin.rotation_mode='XYZ';spin.rotation_euler.y=0;spin.keyframe_insert('rotation_euler',frame=1);spin.rotation_euler.y=2*pi;spin.keyframe_insert('rotation_euler',frame=25)
 if front:
  steer.rotation_euler.z=0;steer.keyframe_insert('rotation_euler',frame=1);steer.rotation_euler.z=math.radians(12);steer.keyframe_insert('rotation_euler',frame=13);steer.rotation_euler.z=0;steer.keyframe_insert('rotation_euler',frame=25)
 travel.rotation_mode='XYZ';base=travel.location.copy();travel['bump_rad']=0.;travel.keyframe_insert('["bump_rad"]',frame=1);travel['bump_rad']=sgn*.06;travel.keyframe_insert('["bump_rad"]',frame=13);travel['bump_rad']=0.;travel.keyframe_insert('["bump_rad"]',frame=25)
 for i,expr in [(1,f'{base.y:.9f}+({dy0:.9f})*(cos(a)-1)-({dz0:.9f})*sin(a)'),(2,f'{base.z:.9f}+({dy0:.9f})*sin(a)+({dz0:.9f})*(cos(a)-1)')]:
  fc=travel.driver_add('location',i);dr=fc.driver;var=dr.variables.new();var.name='a';var.targets[0].id=travel;var.targets[0].data_path='["bump_rad"]';dr.expression=expr
 travel['original_outer_ball_xyz_m']=[x,yy,r];travel['inner_hinge_xyz_m']=[x,yyinner,r+.045]
 scene.frame_set(1)
 for o in [travel,steer,spin]:o['qualification']='rigid parallelogram upper and lower wishbone analytic bump linkage and wheel steering/spin; damper/pushrod/steering rod & CV dynamics and collision sweep HOLD'
 return {'name':name,'centre_m':ctr,'radius_m':r,'inflated_casing_width_m_proxy':w,'tread_width_m_nominal':tread,'rim_nominal_mounting_diameter_m':rimR*2,'rim_nominal_mounting_width_m':mounting_width,'rim_nominal_lip_external_diameter_m':.3522,'rim_nominal_overall_width_m':rim_width,'actual_inboard_rim_plane_abs_y_m':abs(y)-rim_width*.5,'source_tire_obj':tire.name}
wheel_info=[wheel(('FL' if s>0 else 'FR'),front_x,s*front_track/2,rf,wf,True) for s in [1,-1]]+[wheel(('RL' if s>0 else 'RR'),rear_x,s*rear_track/2,rr,wr,False) for s in [1,-1]]

# Period naturally aspirated 3.0L V10 mechanical packaging, not OEM measured.
powertrain=[]
def ep(o):own(o);powertrain.append(o);o['exploded_view_part']=True;return o
ep(box('NA V10 aluminium crankcase / envelope',(-.88,0,.294),(.66,.25,.16),'rim',eng,.025))
B=.094;S=(.002998/10)/(pi*(B/2)**2)
crankshaft=pivot('V10 crankshaft rigid spin',(-.85,0,.243),eng,root)
crankshaft['engine_bore_m']=B;crankshaft['engine_stroke_m']=S;crankshaft['engine_bank_angle_deg']=72
for j in range(5):
 x=-.57-j*.115
 own(tube(f'V10 Crank journal {j}',[(x-.023,0,.243),(x+.023,0,.243)],.024,'steel',eng,N=16),crankshaft).hide_render=True
 for side in [-1,1]:
  axis=Vector((0,side*sin(math.radians(36)),cos(math.radians(36))))
  c0=Vector((x+side*.012,0,.255));p2=c0+axis*.236
  ep(lathe_axis(f'NA V10 hollow cylinder liner {j}/{side}',c0,axis,[(.125,B/2),(.125,B/2+.006),(.224,B/2+.006),(.224,B/2)],'rim',eng,28))
  ep(tube(f'NA V10 piston design proxy {j}/{side}',[c0+axis*.142,c0+axis*.167],B/2-.001,'steel',eng,N=24))
  ep(tube(f'NA V10 conrod {j}/{side}',[c0,c0+axis*.142],.0095,'titanium',eng,N=12))
  ep(box(f'NA V10 cylinder head {j}/{side}',tuple(p2),(.098,.086,.056),'rim',eng,.012))
  for k in range(4):ep(tube(f'NA V10 valve stem {j}/{side}/{k}',[p2+Vector(((k-1.5)*.016,0,0)),p2+axis*.031+Vector(((k-1.5)*.016,0,0))],.0045,'steel',eng,N=8))
  ep(tube(f'NA fixed exhaust runner {j}/{side}',[p2,p2+Vector((-.035,side*.054,.013)),Vector((-1.18,side*(.21+.012*(j-2)),.35)),Vector((-1.35,side*.16,.36))],.014,'titanium',eng,N=12))
for side in [-1,1]:
 ep(tube(f'Fixed exhaust collector {side}',[(-1.25,side*.16,.36),(-1.42,side*.22,.34)],.037,'titanium',eng,N=20))
 out=own(lathe_axis(f'Exhaust tip open bore {side}',(-1.22,side*.23,.39),(1,0,0),[(-.085,.024),(-.085,.035),(.045,.035),(.045,.024)],'titanium',eng,N=32))
ep(box('Single fuel bladder packaging envelope',(-.38,0,.389),(.30,.45,.38),'fuel_bladd',eng,.018))
ep(tube('Clutch bellhousing axis',[(-1.13,0,.252),(-1.23,0,.252)],.067,'rim',eng,N=32))
ep(ell_loft('Six-speed semi-automatic gearbox casing',[(-1.15,0,.12,.253,.109),(-1.31,0,.13,.255,.106),(-1.48,0,.10,.251,.095),(-1.62,0,.08,.249,.077)],'rim',eng,N=36,power=.66))
for j in range(6):
 xx=-1.20-j*.052;rad=.044+j*.002;n=18+j;N=n*4;vv=[]
 for dx in [0,-.012]:vv += [(xx+dx,(rad+(.003 if i%4 in (1,2)else 0))*cos(i*2*pi/N),.25+(rad+(.003 if i%4 in (1,2)else 0))*sin(i*2*pi/N))for i in range(N)]
 ff=[tuple(reversed(range(N))),tuple(range(N,N*2))]+[(i,(i+1)%N,(i+1)%N+N,i+N)for i in range(N)]
 ep(mesh(f'Sequential forward gear {j+1} tooth-form proxy',vv,ff,'steel',eng))
ep(tube('Differential case at rear drive axle',[(rear_x,-.12,rr),(rear_x,.12,rr)],.069,'rim',eng,N=24))
# Modelled rear crush envelope to at least 480mm behind axle, separate and unqualified.
impact=own(box('Rear impact absorbing structure',(-1.765,0,.272),(.46,.145,.125),'carbon',ch,.012))
own(box('Rearward rain light support bracket',(-1.945,0,.366),(.050,.054,.174),'carbon',liv,.008))
own(box('Rearward rain light cluster',(-1.974,0,.444),(.035,.068,.080),'lamp',liv,.008))
def textmesh(n,s,loc,size,mat,rot,align='CENTER',parent=root,sec=liv):
 cu=bpy.data.curves.new(n,'FONT');cu.body=s;cu.align_x=align;cu.size=size;cu.extrude=0;cu.resolution_u=5
 o=bpy.data.objects.new(n,cu);C[sec].objects.link(o);o.location=loc;o.rotation_euler=rot;logo='logo_'+mat;
 if logo not in M:
  mm=M[mat].copy();mm.name='period transfer paint '+mat;mm['texmat_role']='paint.logo';mm['tm_shell_thickness_m']=.00012;mm['tm_physics_candidate']='transfer print';M[logo]=mm
 o.data.materials.append(M[logo])
 bpy.ops.object.select_all(action='DESELECT');o.select_set(True);bpy.context.view_layer.objects.active=o;bpy.ops.object.convert(target='MESH');o=bpy.context.object;o.select_set(False);o['texmat_role']='paint.logo';o['decal_candidate']='artistic marking; native texture bake HOLD';parent_at(o,parent);return o

# Original livery directive Pistachio Ink; no real team graphics. Top number and nose secondary.
def top_decal(o,target):
 bpy.context.view_layer.update();mw=o.matrix_world.copy();imw=mw.inverted();inv=target.matrix_world.inverted();miss=0
 for v in o.data.vertices:
  w=mw@v.co;hit,q,n,ix=target.ray_cast(inv@Vector((w.x,w.y,1.3)),(inv.to_3x3()@Vector((0,0,-1))).normalized(),distance=2)
  if hit:q=target.matrix_world@q;v.co=imw@(q+Vector((0,0,.0016)))
  else:miss+=1
 o['decal_ray_misses']=miss
 return miss
num=textmesh('Nose competition number','84',(1.52,0,.68),.132,'cream',(0,0,-pi/2));top_decal(num,nose)
loose=textmesh('Nose sponsor','LOOSE CHANGE',(1.78,0,.65),.027,'cream',(0,0,-pi/2));top_decal(loose,nose)
def surface_decal(o,target,side):
 bpy.context.view_layer.update()
 mw=o.matrix_world.copy();imw=mw.inverted();inv=target.matrix_world.inverted();M3=target.matrix_world.to_3x3()
 # curve text object placed with local +Z normal facing side, x axis fore-aft.
 misses=0
 for v in o.data.vertices:
  world=mw@v.co
  a=Vector((world.x,side*1.02,world.z));d=Vector((0,-side,0))
  hit,q,n,idx=target.ray_cast(inv@a,(inv.to_3x3()@d).normalized(),distance=2)
  if hit:
   q=target.matrix_world@q;world=q+Vector((0,side*.0011,0));v.co=imw@world
  else:misses+=1
 o['decal_ray_misses']=misses
 return misses

for s in [-1,1]:
 target=bpy.data.objects[f'Sidepod outer skin {s}']
 rot=(pi/2,0,pi) if s>0 else (pi/2,0,0)
 o=textmesh(f'Sidepod sponsor {s}','TOOLIGAN',(-.025,s*.69,.415),.092,'cream',rot);surface_decal(o,target,s)
 # Lower compact team mark, contrast on olive surface.
 o=textmesh(f'Sidepod team {s}','CINDER',(-.04,s*.69,.325),.052,'slate',rot);surface_decal(o,target,s)
 o=textmesh(f'Cowl sponsor {s}','DENTLEY',(-.736,s*.26,.625),.068,'slate',rot);surface_decal(o,cowl,s)
 # Endplate text is placed just outside the rigid plate face.
 textmesh(f'Rear endplate sponsor {s}','FEEFIFO',(-1.78,s*.492,.680),.039,'cream',rot)
 textmesh(f'Front plate number {s}','84',(2.23,s*.688,.193),.057,'cream',rot)
root['sponsors']='Tooligan | Dentley | FeeFiFo | Loose Change'
root['livery']='1998 Pistachio Ink: olive sculpted bodywork, ink black nose, cream engine cover, original fictional TEEF art'
# Set source-defined fabrication metadata on all relevant objects
scene.frame_start=1;scene.frame_end=25;scene.render.fps=24;scene.frame_set(1)
# Geometry repair on two known tiny cockpit bevel objects, preserve role ownership.
import bmesh
for o in bpy.data.objects:
 if o.type!='MESH':continue
 o.data.calc_loop_triangles()
 if any((o.data.vertices[t.vertices[1]].co-o.data.vertices[t.vertices[0]].co).cross(o.data.vertices[t.vertices[2]].co-o.data.vertices[t.vertices[0]].co).length<1e-10 for t in o.data.loop_triangles):
  bm=bmesh.new();bm.from_mesh(o.data);bmesh.ops.remove_doubles(bm,verts=list(bm.verts),dist=1e-6);bmesh.ops.dissolve_degenerate(bm,edges=list(bm.edges),dist=1e-7);bm.to_mesh(o.data);bm.free();o.data.update()
# Triangulate curve decals, remove zero-area faces only; no closed-mesh modification.
for o in bpy.data.objects:
 if o.type!='MESH' or not o.get('decal_candidate'):continue
 bm=bmesh.new();bm.from_mesh(o.data);bmesh.ops.triangulate(bm,faces=list(bm.faces))
 bad=[f for f in bm.faces if f.calc_area()<5e-11]
 if bad:bmesh.ops.delete(bm,geom=bad,context='FACES_ONLY')
 bm.to_mesh(o.data);bm.free();o.data.update()
# forensic model receipt: actual world mesh bounds and independent geometric projection raster
def actual_summary():
 from mathutils import Vector
 import bmesh
 tris=verts=0;bad=0;nonman=0;objs=[];bad_decal=0;bad_objects={}
 for o in bpy.data.objects:
  if o.type!='MESH' or o.name.startswith('Stage'):continue
  o.data.calc_loop_triangles()
  tris+=len(o.data.loop_triangles);verts+=len(o.data.vertices)
  for t in o.data.loop_triangles:
   v=[o.matrix_world@o.data.vertices[i].co for i in t.vertices]
   if ((v[1]-v[0]).cross(v[2]-v[0])).length<1e-10:
    bad_objects[o.name]=bad_objects.get(o.name,0)+1
    if o.get('decal_candidate'):bad_decal+=1
    else:bad+=1
  if o.get('decal_candidate'):continue
  bm=bmesh.new();bm.from_mesh(o.data)
  if any(not e.is_manifold for e in bm.edges):nonman+=1
  bm.free()
 # true projected frontal area viewed +X via raster union of every externally visible mesh triangle (orthographic)
 # Includes tires; internal mechanical meshes hidden in normal presentation, so they do not overcount.
 # efficient row scan raster via numpy if available
 import numpy as np
 pix=.004;ys=np.arange(-1.10,1.10+pix,pix);zs=np.arange(0,1.12+pix,pix);mask=np.zeros((len(zs),len(ys)),dtype=bool)
 bodymax=0.;allmax=0.;xlo=100.;xhi=-100.;zlo=100.;zhi=-100.
 for o in bpy.data.objects:
  if o.type!='MESH' or o.hide_render or o.name.startswith('Stage') or o.get('decal_candidate'):continue
  v=[o.matrix_world@q.co for q in o.data.vertices]
  for q in v:
   xlo=min(xlo,q.x);xhi=max(xhi,q.x);zlo=min(zlo,q.z);zhi=max(zhi,q.z);allmax=max(allmax,abs(q.y))
   if o.get('assembly_section')!=wh:bodymax=max(bodymax,abs(q.y))
  o.data.calc_loop_triangles()
  for t in o.data.loop_triangles:
   a,b,c=[v[k] for k in t.vertices];den=(b.y-a.y)*(c.z-a.z)-(b.z-a.z)*(c.y-a.y)
   if abs(den)<1e-10:continue
   lo=max(0,int(math.floor((min(a.y,b.y,c.y)+1.10)/pix)));hi=min(len(ys),int(math.ceil((max(a.y,b.y,c.y)+1.10)/pix))+1)
   lz=max(0,int(math.floor(min(a.z,b.z,c.z)/pix)));hz=min(len(zs),int(math.ceil(max(a.z,b.z,c.z)/pix))+1)
   if lo>=hi or lz>=hz:continue
   Y=ys[lo:hi][None,:]-a.y;Z=zs[lz:hz][:,None]-a.z
   U=(Y*(c.z-a.z)-Z*(c.y-a.y))/den;V=((b.y-a.y)*Z-(b.z-a.z)*Y)/den
   mask[lz:hz,lo:hi]|=(U>=0)&(V>=0)&(U+V<=1)
 return dict(meshes=sum(o.type=='MESH' and not o.name.startswith('Stage') for o in bpy.data.objects),triangles=tris,verts=verts,degenerate_closed_triangles=bad,degenerate_decal_triangles=bad_decal,degenerate_objects=bad_objects,nonmanifold_closed_meshes=nonman,projected_frontal_area_m2=float(mask.sum()*pix*pix),projection_pixel_pitch_m=pix,body_max_abs_y_m=bodymax,all_max_abs_y_m=allmax,visible_bbox_m=[[xlo,-allmax,zlo],[xhi,allmax,zhi]])
# Render mode excludes internal engine objects: do not conceal geometry in saved Blender; outliner + visibility toggles.
for o in powertrain:
 o.hide_render=True;o.hide_set(True)
gearbox=bpy.data.objects['Six-speed semi-automatic gearbox casing'];gearbox.hide_render=False;gearbox.hide_set(False)
scene.frame_set(1);bpy.context.view_layer.update()
q=actual_summary()

receipt={'model_id':'TEEF-F1-1998-Pistachio-Ink-candidate','year':1998,'status':'GEOMETRY_AND_AUTHORING_KINEMATICS_CANDIDATE_HOLD','FIA_primary':'https://historicdb.fia.com/sites/default/files/regulations/1728484315/formula_one_techical_regulations_1998.pdf','wheelbase_m':front_x-rear_x,'front_track_m':front_track,'rear_track_m':rear_track,'front_tyre_radius_m':rf,'rear_tyre_radius_m':rr,'front_tyre_width_m':wf,'rear_tyre_width_m':wr,'front_tread_width_m':.275,'rear_tread_width_m':.338,'rim_nominal_diameter_in':13,'front_rim_mounting_width_m':.286,'rear_rim_mounting_width_m':.345,'powertrain':{'V10_angle_deg':72,'cylinders':10,'bore_m':B,'stroke_m':S,'computed_displacement_m3':10*pi*(B/2)**2*S,'naturally_aspirated':True,'gear_count':6,'gearbox':'semi-automatic sequential schematic','hybrid':False},'coordinate_system':'Blender +X forward +Y left +Z up; RUGID native (x,z,-y)','front_wing':'two fixed front profiles per side; three rear fixed profiles incl lower beam','underfloor':'connected two-plane floor at ref .060, step .110; six geometrically cut 50mm Fig1 inspection holes in 0.300m x 10mm skid plank','wheels':wheel_info,'mesh_measurement':q,'holds':['Full physical compliance, cockpit egress, structural crash/rollover, full loaded geometry/tyre mechanical properties, exact safety templates, aero, fuel-system/thermal, native title and PS4 remain HOLD','Source-informed fictional exterior; shared generic primitives/rigid linkage, separate period-specific geometry not OEM CAD']}
with open(P+'/geometry-receipt.json','w') as f:json.dump(receipt,f,indent=2)
print('RECEIPT',json.dumps(q),flush=True)
# scene prepare minimal dark studio stage
box('Stage ground',(0,0,-.055),(200,200,.1),'stage','10 audit stage',0)
def camera(n,pos,look,ortho=False,scale=5.9):
 d=bpy.data.cameras.new(n);o=bpy.data.objects.new(n,d);C['10 audit stage'].objects.link(o);o.location=pos;o.rotation_euler=(Vector(look)-o.location).to_track_quat('-Z','Y').to_euler()
 d.lens=54
 if ortho:d.type='ORTHO';d.ortho_scale=scale
 return o
cam=camera('Three quarter hero',(6.2,-6.35,4.15),(.05,0,.2),True,5.45)
sidecam=camera('Side engineering view',(0,-8.5,2.15),(0,0,.40),True,4.65)
topcam=camera('Mechanical view',(3.3,-4.3,5.7),(-.15,0,.32),True,4.8)
def light(n,pos,power,size,color):
 d=bpy.data.lights.new(n,'AREA');d.energy=power;d.shape='DISK';d.size=size;d.color=color
 o=bpy.data.objects.new(n,d);C['10 audit stage'].objects.link(o);o.location=pos;o.rotation_euler=(Vector((0,0,.3))-o.location).to_track_quat('-Z','Y').to_euler()
light('Key large silk',(2.5,-3.2,5.5),1150,4.3,(.87,.94,1))
light('Warm shoulder',(0,3.6,4.2),1250,3.5,(1,.78,.58))
light('Back studio strip',(-4,-1.6,2.7),700,2.8,(.67,.83,1))
world=bpy.data.worlds.new('Slate studio');world.use_nodes=True;world.node_tree.nodes.get('Background').inputs[0].default_value=(.095,.11,.14,1);world.node_tree.nodes.get('Background').inputs[1].default_value=.22;scene.world=world
scene.render.engine='CYCLES';scene.cycles.samples=72;scene.cycles.use_denoising=False;scene.render.resolution_x=1000;scene.render.resolution_y=562;scene.render.resolution_percentage=100;scene.render.image_settings.file_format='JPEG';scene.render.image_settings.quality=90
scene.view_settings.view_transform='AgX';scene.view_settings.look='AgX - Medium High Contrast';scene.camera=cam
# ensure stage is separate from physical bbox, mechanical view uses temporary visibility toggles not saved.
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=P+'/TEEF-F1-1998-Pistachio-Ink.blend',compress=True)
with open(P+'/geometry-receipt.json') as f:r=json.load(f)
r['blend_sha256']=hashlib.sha256(open(P+'/TEEF-F1-1998-Pistachio-Ink.blend','rb').read()).hexdigest()
with open(P+'/geometry-receipt.json','w') as f:json.dump(r,f,indent=2)
print('MODEL saved',r['blend_sha256'],flush=True)
if os.environ.get('NO_RENDER')!='1':
 scene.render.filepath=P+'/F1-1998-hero.jpg';bpy.ops.render.render(write_still=True)
