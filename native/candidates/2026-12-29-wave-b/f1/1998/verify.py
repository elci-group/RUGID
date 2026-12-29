import bpy,bmesh,json,math,hashlib,numpy as np
from mathutils import Vector
from pathlib import Path
P=Path(__file__).parent;s=bpy.context.scene;file=P/'TEEF-F1-1998-Pistachio-Ink.blend'
s.frame_set(1);bpy.context.view_layer.update()
report={'master_sha256':hashlib.sha256(file.read_bytes()).hexdigest(),'closed_degenerate_triangles':0,'decal_degenerate_triangles':0,'nonmanifold_closed_meshes':[],'mesh_count':0,'triangle_count':0,'source_roles':{},'tests':[]}
def check(name,value,tol,unit=''):
 report['tests'].append({'name':name,'error':float(value),'tolerance':float(tol),'unit':unit,'pass':bool(value<=tol)})
def center(o,ids):return sum((o.matrix_world@o.data.vertices[i].co for i in ids),Vector())/len(ids)
def vertices(o):return np.array([tuple(o.matrix_world@v.co)for v in o.data.vertices],dtype=np.float64)
allpts=[];bodytris=[];bodypts=[];section_count={}
for o in bpy.data.objects:
 if o.type!='MESH' or o.name.startswith('Stage'):continue
 report['mesh_count']+=1;o.data.calc_loop_triangles();report['triangle_count']+=len(o.data.loop_triangles);role=o.get('texmat_role','UNCLASSIFIED');report['source_roles'][role]=report['source_roles'].get(role,0)+1
 vp=vertices(o);tris=vp[np.array([tuple(t.vertices)for t in o.data.loop_triangles],dtype=int)]
 bad=int(np.sum(np.linalg.norm(np.cross(tris[:,1]-tris[:,0],tris[:,2]-tris[:,0]),axis=1)<1e-10));report['decal_degenerate_triangles' if o.get('decal_candidate') else 'closed_degenerate_triangles']+=bad
 if not o.get('decal_candidate'):
  bm=bmesh.new();bm.from_mesh(o.data)
  if any(not e.is_manifold for e in bm.edges):report['nonmanifold_closed_meshes'].append(o.name)
  bm.free()
 if o.hide_render or o.get('decal_candidate'):continue
 allpts.append(vp)
 if o.get('assembly_section') in ['02 aerodynamic bodywork','03 front fixed wing','04 rear fixed wing','01 survival cell / chassis','09 livery / hardware'] and 'skid plank' not in o.name or o.name.startswith('Exhaust tip open bore'):
  bodytris.extend(tris.tolist());bodypts.append(vp)
check('zero closed degenerate triangle',report['closed_degenerate_triangles'],0)
check('zero decal degenerate triangle',report['decal_degenerate_triangles'],0)
check('closed mesh manifold',len(report['nonmanifold_closed_meshes']),0)
check('every mesh role assigned',report['source_roles'].get('UNCLASSIFIED',0),0)
allpts=np.concatenate(allpts);bodypts=np.concatenate(bodypts);bodytris=np.array(bodytris)
report['visible_bbox_m']=[allpts.min(0).tolist(),allpts.max(0).tolist()]
# Wheel geometry, exact tread channel profiles and axle references fresh from actual geometry.
wheels=[];names=['FL','FR','RL','RR'];base={};roles=[]
for k,n in enumerate(names):
 t=bpy.data.objects[n+' grooved dry tyre'];v=vertices(t);lo=v.min(0);hi=v.max(0);c=(lo+hi)*.5;rad=np.hypot(v[:,0]-c[0],v[:,2]-c[2]);r=rad.max()
 width=hi[1]-lo[1];wheel={'name':n,'center_m':c.tolist(),'radius_m':float(r),'width_m':float(width)}
 front=k<2;w_min=.305 if front else .365;check(n+' wheel casing width range art12',max(0,w_min-width,width-.380),2e-6,'m');check(n+' diameter max art12',max(0,2*r-.66),2e-6,'m')
 # Ring profile, independently identify actual full 360-degree recessed groove vertices in central tread.
 groups={}
 for q,rv in zip(v,rad):
  y=round(float(q[1]-c[1]),6);groups.setdefault(y,[]).append(float(rv))
 tread=t['tread_width_m_nominal'];bins=sorted((y,float(np.mean(rs)),float(np.ptp(rs)),len(rs)) for y,rs in groups.items()if abs(y)<tread*.47)
 trough=[(i,y,rrad,spread,count)for i,(y,rrad,spread,count)in enumerate(bins)if r-rrad>.002]
 groups_tr=[]
 for a in trough:
  if groups_tr and a[0]==groups_tr[-1][-1][0]+1:groups_tr[-1].append(a)
  else:groups_tr.append([a])
 expected=3 if front else 4;check(n+' actual circumferential groove count',abs(len(groups_tr)-expected),0)
 depths=[];widths=[];spreads=[];rings=[]
 for pair in groups_tr:
  assert len(pair)==2
  i0,i1=pair[0][0],pair[-1][0];dep=r-min(pair[0][2],pair[-1][2]);wide=bins[i1+1][0]-bins[i0-1][0];depths.append(dep);widths.append(wide);spreads.extend(q[3]for q in pair);rings.extend(q[4]for q in pair)
 check(n+' actual groove depth vs design .004',max(abs(x-.004)for x in depths),2e-6,'m');check(n+' actual open channel width vs design .015',max(abs(x-.015)for x in widths),2e-6,'m');check(n+' groove continuous radial variation',max(spreads),2e-6,'m');check(n+' 92 angular samples each groove wall',max(abs(x-92)for x in rings),0)
 rim=bpy.data.objects[n+' forged rim barrel | 13in nominal'];rvs=vertices(rim);rimrad=np.hypot(rvs[:,0]-c[0],rvs[:,2]-c[2]);measure=min(abs(2*rad-.330)for rad in rimrad);check(n+' rim nominal 330mm bead reference vertex',measure,.0025,'m')
 rotor=bpy.data.objects[n+' carbon brake rotor'];rv=vertices(rotor);diam=2*np.hypot(rv[:,0]-c[0],rv[:,2]-c[2]).max();thick=np.ptp(rv[:,1]);check(n+' rotor <=278mm',max(0,diam-.278),2e-6,'m');check(n+' rotor <=28mm',max(0,thick-.028),2e-6,'m');assert bpy.data.objects[n+' brake caliper body']['texmat_role']=='alloy.aluminium_brake_caliper'
 wheel.update({'grooves':len(groups_tr),'actual_depths_m':depths,'actual_open_widths_m':widths,'actual_rotor_od_m':float(diam),'actual_rotor_thickness_m':float(thick)})
 wheels.append(wheel)
 for j in range(7):assert bpy.data.objects[f'{n} exposed magnesium spoke {j}'].parent.name==n+' wheel spin axle +Y'
 for l in ['upper','lower']:
  for j in [0,1]:
   o=bpy.data.objects[f'{n} {l} wishbone {j}'];base[o.name]=(center(o,range(12)),(center(o,range(12,24))-center(o,range(12))).length)
report['wheels']=wheels
front=wheels[0]['center_m'][0];rear=wheels[2]['center_m'][0];fr=front-wheels[0]['radius_m'];rrf=rear+wheels[2]['radius_m'];ref=.060
report['actual_wheelbase_m']=front-rear;report['actual_tracks_m']=[wheels[0]['center_m'][1]-wheels[1]['center_m'][1],wheels[2]['center_m'][1]-wheels[3]['center_m'][1]]
check('design wheelbase 3.05',abs(front-rear-3.05),2e-6,'m')
check('art 3.3 complete width <=1.8',max(0,np.ptp(allpts[:,1])-1.8),2e-6,'m')
check('art 3.13 front overhang <=1.2',max(0,allpts[:,0].max()-front-1.2),2e-6,'m');check('art 3.13 rear overhang <=.5',max(0,rear-allpts[:,0].min()-.5),2e-6,'m')
# Clip each actual triangle to each relevant rule region, then compute extrema; not vertex-only.
def clip_poly(poly,axis,value,sign):
 out=[]
 for a,b in zip(poly,np.roll(poly,-1,axis=0)):
  da=(a[axis]-value)*sign;db=(b[axis]-value)*sign;ia=da>=-1e-10;ib=db>=-1e-10
  if ia:out.append(a)
  if ia!=ib:out.append(a+(b-a)*(da/(da-db)))
 return np.array(out)
def clipped(bounds):
 q=bodytris
 # AABB conservative filter.
 for axis,val,sgn in bounds:
  q=q[np.max((q[:,:,axis]-val)*sgn,axis=1)>=-1e-10]
 out=[]
 for tri in q:
  p=tri
  for axis,val,sgn in bounds:
   p=clip_poly(p,axis,val,sgn)
   if len(p)==0:break
  if len(p):out.extend(p.tolist())
 return np.array(out)
def region(name,bounds,axis,lo=None,hi=None):
 p=clipped(bounds);err=0
 if len(p):
  if lo is not None:err=max(err,lo-p[:,axis].min())
  if hi is not None:err=max(err,p[:,axis].max()-hi)
 check(name,max(0,err),2e-6,'m');return len(p)
for side in [-1,1]:
 a=1 if side>0 else -1
 region(f'art3.4 body width ahead rear side{side}',[(0,rear,1)],1,lo=-.7 if side<0 else None,hi=.7 if side>0 else None)
 region(f'art3.5 width behind rear side{side}',[(0,rear,-1)],1,lo=-.50 if side<0 else None,hi=.50 if side>0 else None)
 region(f'art3.7 front wing height outside .25 side{side}',[(0,fr,1),(1,side*.25,a)],2,lo=ref+.05,hi=ref+.25)
 region(f'art3.13 lateral body front overhang outside .2 side{side}',[(1,side*.20,a)],0,hi=front+.9)
 n=clipped([(0,front-.8,1),(0,front+.35,-1),(1,side*.40,a),(1,side*1.0,-a)])
 check(f'art3.11 front wheel body exclusion side{side}',len(n),0)
 region(f'art3.10 aft body lower side{side}',[(0,rear-.00001,-1),(1,side*.15,a)],2,lo=ref+.30)
 region(f'art3.8.2 rearward side body height side{side}',[(0,rear,1),(0,rear+.8,-1),(1,side*.5,a)],2,hi=ref+.50)
 region(f'art3.8.3 last .4m wide body height side{side}',[(0,rear,1),(0,rear+.4,-1),(1,side*.5,a)],2,hi=ref+.30)
region('art3.9 between rear wheels body height',[(0,rrf,-1),(0,rear-.15,1)],2,hi=ref+.60)
region('art3.10 body aft .15m cap',[(0,rear-.15,-1)],2,hi=ref+.80)
check('art3.6 body height excluding roll structure',max(0,bodypts[:,2].max()-ref-.95),2e-6,'m')
check('body below reference except excluded plank max',max(0,ref-bodypts[:,2].min()),2e-6,'m')
# Actual closed geometry floor cross section and spindle, no false full underside qualification.
floor=bpy.data.objects['1998 single connected stepped underfloor'];fp=vertices(floor);pl=bpy.data.objects['1998 300mm skid plank with six inspection holes'];pv=vertices(pl)
check('reference plane floor lower vertices .060',abs(fp[:,2].min()-.060),2e-7,'m')
check('step height floor actual vertices .110',min(abs(fp[:,2]-.110)),2e-7,'m')
for x in sorted(set(np.round(fp[:,0],6))):
 q=fp[(abs(fp[:,0]-x)<1e-6)&(abs(fp[:,2]-ref)<1e-6)]
 assert len(q)==2;check('reference lower width at %.6f'%x,abs(np.ptp(q[:,1])-.400),2e-6,'m')
check('plank true width .300',abs(np.ptp(pv[:,1])-.300),2e-6,'m');check('plank true thickness .010',abs(np.ptp(pv[:,2])-.010),2e-6,'m');check('plank extends to exact rear edge/front edge refs',max(abs(pv[:,0].max()-fr),abs(pv[:,0].min()-rear)),2e-6,'m')
holes=[(fr-.05,0),(fr-.75,-.1),(fr-.75,.1),(fr-1.5,-.1),(fr-1.5,.1),(rrf,0)];hole_report=[]
for x,y in holes:
 dist=np.hypot(pv[:,0]-x,pv[:,1]-y);idx=abs(dist-.025)<2e-6;assert idx.sum()>=96
 err=max(abs(dist[idx]-.025));check('Fig1 hole actual 50mm boundary',float(err),2e-6,'m')
 inv=pl.matrix_world.inverted()
 for a in range(12):
  th=2*math.pi*a/12
  for r,expected in [(.023,False),(.027,True)]:
   q=Vector((x+r*math.cos(th),y+r*math.sin(th),.035));hit,*_=pl.ray_cast(inv@q,Vector((0,0,1)),distance=.040);assert hit==expected
 hole_report.append({'center':[x,y],'ring_vertices':int(idx.sum()),'max_radial_error':float(err),'void_and_solid_rays':24})
report['fig1_actual_holes']=hole_report
check('six actual inspection holes replay rays',abs(len(hole_report)-6),0)
# Distinct V10 and fixed transmission geometry, no claim dyno or real fuel mass.
crank=bpy.data.objects['V10 crankshaft rigid spin'];b=crank['engine_bore_m'];st=crank['engine_stroke_m'];disp=10*3.1416*(b/2)**2*st
check('NA V10 nominal displacement <=3L',max(0,disp-.003),1e-14,'m³')
check('10 cylinder liners',abs(sum(o.name.startswith('NA V10 hollow cylinder liner') for o in bpy.data.objects)-10),0)
check('40 valve stems',abs(sum(o.name.startswith('NA V10 valve stem')for o in bpy.data.objects)-40),0)
check('six sequential forward gear geometries',abs(sum(o.name.startswith('Sequential forward gear')for o in bpy.data.objects)-6),0)
assert not any(any(key in o.name.lower() for key in ('turbo','drs','halo','hybrid.energy'))for o in bpy.data.objects)
# Fixed wing and rigid articulation over 25 source poses.
wing=[o.name for o in bpy.data.objects if o.type=='MESH' and o.get('assembly_section') in ['03 front fixed wing','04 rear fixed wing']]
basewing={n:vertices(bpy.data.objects[n]) for n in wing};max_ball=max_hinge=max_len=max_wing=0.
for frame in range(1,26):
 s.frame_set(frame);bpy.context.view_layer.update()
 for n,b in basewing.items():max_wing=max(max_wing,np.max(np.abs(vertices(bpy.data.objects[n])-b)))
 for n in names:
  for l in ['upper','lower']:
   pp=center(bpy.data.objects[f'{n} upright {l} pickup'],range(12))
   for j in [0,1]:
    o=bpy.data.objects[f'{n} {l} wishbone {j}'];a=center(o,range(12));b=center(o,range(12,24));a0,l0=base[o.name];max_ball=max(max_ball,(b-pp).length);max_hinge=max(max_hinge,(a-a0).length);max_len=max(max_len,abs((b-a).length-l0))
check('25 poses fixed wing vertices exactly static',max_wing,0)
check('wishbone outer ball closure',max_ball,1e-5,'m');check('chassis hinge drift',max_hinge,1e-5,'m');check('rod length change',max_len,1e-5,'m')
for n in names:check(n+' commanded spin end 2pi',abs(bpy.data.objects[n+' wheel spin axle +Y'].rotation_euler.y-2*math.pi),1e-5)
s.frame_set(1);bpy.context.view_layer.update()
report['decal_projection_misses']={o.name:int(o.get('decal_ray_misses',0))for o in bpy.data.objects if o.get('decal_candidate')}
report['full_regulatory_scope']='Neutral selected triangle-clipped envelope, actual geometric tyres/floor/holes and 25 authored rigid poses only. Complete FIA template/egress/structural load and crash, materials, dynamic contact/collision, brake, diffuser/lower union, reverse gear functional test, actual power/mass and homologation remain HOLD.'
(P/'verification.json').write_text(json.dumps(report,indent=2))
print('CHECKS',len(report['tests']),'FAIL',[(t['name'],t['error'])for t in report['tests']if not t['pass']],'DECAL',report['decal_projection_misses'],flush=True)
