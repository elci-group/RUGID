"""Author a separate 1998 rules-informed car, reusing prior generic mesh/suspension routines only."""
from pathlib import Path
D=Path(__file__).parent
old=Path('/tmp/teef-f1-1987/build.py').read_text()
head=old[:old.index('# Separate low, needle-to-wedge')]
head=head.replace('/tmp/teef-f1-1987','/tmp/teef-f1-1998').replace('F1 1987 / SIGNAL ORANGE','F1 1998 / PISTACHIO INK').replace("root['model_year']=1987","root['model_year']=1998").replace('FIA Historic Database 1987','FIA Historic Database 1998')
head=head.replace("('signal_orange',(.42,.032,.004),.28,.28","('olive',(.184,.296,.078),.23,.26").replace("('cream',(.93,.80,.58),.36,.24","('cream',(.846,.791,.672),.25,.24").replace("('slate',(.025,.044,.062),.33,.24","('slate',(.014,.023,.025),.20,.25").replace("'rubber.tyre_slick'","'rubber.tyre_grooved'").replace("'alloy.magnesium',.004","'alloy.magnesium',.004")
head=head.replace(" ('stage',"," ('fuel_bladd',(.013,.015,.019),0,.73,'rubber.fuel_bladd',.003,'fuel-compatible bladder proxy; qualification HOLD'),\n ('switch',(.92,.74,.08),.1,.45,'polymer.control_switch',.004,'electrical mechanical candidate'),\n ('mirror',(.055,.24,.30),.14,.14,'glass.mirror_reflector',.003,'separate reflective mirror class; optical calibration HOLD'),\n ('plank',(.26,.118,.043),0,.59,'composite.skid_block',.010,'density proxy 1.38; wear unqualified'),\n ('caliper',(.31,.34,.36),.72,.32,'alloy.aluminium_brake_caliper',.008,'geometry proxy; modulus unverified'),\n ('stage',")
head=head.replace("# x forward design, 3380mm nominal WB; 2026 limits based on Issue21. Plane choices:\n# XA front cell x=1.77; XF x=1.69 (80 mm rear); XC x=-.16 (1930 mm from XA); XPU=-.59 (430mm after XC)","# X forward. Authored 3.05m wheelbase; neutral reference plane Z=.060m.")
custom=r'''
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
'''
foil=old[old.index('def foil('):old.index('# Two fixed front foils')];foil=foil[:foil.index('def wing_config')]
wings=r'''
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
'''
wheel=old[old.index('def wheel('):old.index('# 1500cc turbo V6')]
wheel=wheel.replace("tread=.247 if front else .395; mounting_width=.268 if front else .424; rim_width=.282 if front else .435; rimR=.3302/2","tread=.275 if front else .338; mounting_width=.286 if front else .345; rim_width=.300 if front else .359; rimR=.330/2")
wheel=wheel.replace("profile=[(-w*.50,r*.955),(-w*.48,r*.978),(-tread*.5,r*.998),(-tread*.48,r),(.48*tread,r),(.5*tread,r*.998),(.48*w,r*.978),(.5*w,r*.955),(rim_width*.5,rimR+.016),(mounting_width*.5,rimR+.002),(-mounting_width*.5,rimR+.002),(-rim_width*.5,rimR+.016)]","""grooves=3 if front else 4;centres=[tread*((k+1)/(grooves+1)-.5)for k in range(grooves)]
 # Genuine 360-degree circumferential recessed channels; authoring dimensions (not physical tyre specs).
 profile=[(-w*.50,r*.955),(-w*.48,r*.978),(-tread*.5,r*.998),(-tread*.48,r)]
 for g in centres:profile += [(g-.0075,r),(g-.0052,r-.004),(g+.0052,r-.004),(g+.0075,r)]
 profile += [(.48*tread,r),(.5*tread,r*.998),(.48*w,r*.978),(.5*w,r*.955),(rim_width*.5,rimR+.016),(mounting_width*.5,rimR+.002),(-mounting_width*.5,rimR+.002),(-rim_width*.5,rimR+.016)]""")
wheel=wheel.replace("f'{name} slick tyre'","f'{name} grooved dry tyre'").replace("tire['tread_width_m_nominal']=tread;","tire['groove_count']=grooves;tire['groove_centres_m']=centres;tire['groove_nominal_depth_m']=.004;tire['groove_nominal_open_width_m']=.015;tire['tread_width_m_nominal']=tread;")
wheel=wheel.replace("1987 Art.11 maxima, nominated values within limits; no FIA physical tyre test","1998 Art.12 casing envelope and period three-front/four-rear groove geometry; actual compound/loaded tyre HOLD")
wheel=wheel.replace("'ceramic',susp,.012","'caliper',susp,.008").replace(".128),(discY+.014,.128)",".137),(discY+.014,.137)") # 274mm O.D; 28mm thickness
wheel=wheel.replace("travel['suspension_travel_m']=.04","travel['suspension_travel_m']=.04")
# Design shape includes seven exposed spokes; independently verify count and ownership.
wheel=wheel.replace('five exposed spokes','seven exposed spokes').replace('for i in range(5):\n  angle=2*pi*i/5','for i in range(7):\n  angle=2*pi*i/7').replace(',.025,\'rim\',wh,12),spin)',' ,.018,\'rim\',wh,12),spin)')
power=r'''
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
'''
livery=old[old.index('def textmesh'):old.index('# Set source-defined fabrication metadata')]
# Use existing text mesh + conform-to-side primitive, but new placement / brand layout.
livery=livery.replace("o.data.materials.append(M[mat])","logo='logo_'+mat;\n if logo not in M:\n  mm=M[mat].copy();mm.name='period transfer paint '+mat;mm['texmat_role']='paint.logo';mm['tm_shell_thickness_m']=.00012;mm['tm_physics_candidate']='transfer print';M[logo]=mm\n o.data.materials.append(M[logo])")
livery=livery[:livery.index('# Nose numbers')]+r'''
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
'''+livery[livery.index('def surface_decal'):livery.index('for s in [-1,1]:\n target=')]
livery+=r'''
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
'''
rest=old[old.index('# Set source-defined fabrication metadata'):]
rest=rest[:rest.index("receipt={'model_id'")]+r'''
receipt={'model_id':'TEEF-F1-1998-Pistachio-Ink-candidate','year':1998,'status':'GEOMETRY_AND_AUTHORING_KINEMATICS_CANDIDATE_HOLD','FIA_primary':'https://historicdb.fia.com/sites/default/files/regulations/1728484315/formula_one_techical_regulations_1998.pdf','wheelbase_m':front_x-rear_x,'front_track_m':front_track,'rear_track_m':rear_track,'front_tyre_radius_m':rf,'rear_tyre_radius_m':rr,'front_tyre_width_m':wf,'rear_tyre_width_m':wr,'front_tread_width_m':.275,'rear_tread_width_m':.338,'rim_nominal_diameter_in':13,'front_rim_mounting_width_m':.286,'rear_rim_mounting_width_m':.345,'powertrain':{'V10_angle_deg':72,'cylinders':10,'bore_m':B,'stroke_m':S,'computed_displacement_m3':10*pi*(B/2)**2*S,'naturally_aspirated':True,'gear_count':6,'gearbox':'semi-automatic sequential schematic','hybrid':False},'coordinate_system':'Blender +X forward +Y left +Z up; RUGID native (x,z,-y)','front_wing':'two fixed front profiles per side; three rear fixed profiles incl lower beam','underfloor':'connected two-plane floor at ref .060, step .110; six geometrically cut 50mm Fig1 inspection holes in 0.300m x 10mm skid plank','wheels':wheel_info,'mesh_measurement':q,'holds':['Full physical compliance, cockpit egress, structural crash/rollover, full loaded geometry/tyre mechanical properties, exact safety templates, aero, fuel-system/thermal, native title and PS4 remain HOLD','Source-informed fictional exterior; shared generic primitives/rigid linkage, separate period-specific geometry not OEM CAD']}
'''+rest[rest.index("with open(P+'/geometry-receipt.json','w') as f:json.dump(receipt"):]
rest=rest.replace("if o.type!='MESH' or o.get('decal_candidate'):continue","if o.type!='MESH':continue")
rest=rest.replace('# forensic model receipt:', '''# Triangulate curve decals, remove zero-area faces only; no closed-mesh modification.
for o in bpy.data.objects:
 if o.type!='MESH' or not o.get('decal_candidate'):continue
 bm=bmesh.new();bm.from_mesh(o.data);bmesh.ops.triangulate(bm,faces=list(bm.faces))
 bad=[f for f in bm.faces if f.calc_area()<5e-11]
 if bad:bmesh.ops.delete(bm,geom=bad,context='FACES_ONLY')
 bm.to_mesh(o.data);bm.free();o.data.update()
# forensic model receipt:''')
rest=rest.replace("scene.frame_set(1);bpy.context.view_layer.update()\nq=actual_summary()","gearbox=bpy.data.objects['Six-speed semi-automatic gearbox casing'];gearbox.hide_render=False;gearbox.hide_set(False)\nscene.frame_set(1);bpy.context.view_layer.update()\nq=actual_summary()")
rest=rest.replace('TEEF-F1-1987-Signal-Orange.blend','TEEF-F1-1998-Pistachio-Ink.blend').replace('F1-1987-hero.jpg','F1-1998-hero.jpg').replace('True,5.22','True,5.45').replace('scene.cycles.samples=40','scene.cycles.samples=72').replace('scene.render.resolution_x=1000;scene.render.resolution_y=562','scene.render.resolution_x=1000;scene.render.resolution_y=562')
(D/'build.py').write_text(head+custom+foil+wings+wheel+power+livery+rest)
