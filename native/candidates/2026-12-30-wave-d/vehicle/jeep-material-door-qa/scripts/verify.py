import bpy,sys,json,math,struct,hashlib,collections,pathlib
from mathutils import Vector,Matrix
R=pathlib.Path(__file__).resolve().parents[1];sys.path.insert(0,str(R/'scripts'));from parts import load
s=bpy.context.scene;objects=sorted((o for o in s.objects if 'source_primitive' in o),key=lambda o:o.name)
assert len(objects)==len(json.loads((R/"QA/ownership.json").read_text()))
D,groups=load();nsource=sum(len(t) for k,g,t,*_ in groups);source=collections.defaultdict(collections.Counter)
quant=lambda v:tuple(round(a*1e5) for a in v)
for k,g,tri,lo,hi,attrs,faces,mi in groups:
 for t in tri:
  source[k][tuple(sorted(quant((x,-z,y)) for x,y,z in [attrs['POSITION'][i] for i in faces[t]]))]+=1
actual=collections.defaultdict(collections.Counter); a={'native_integration':False,'model_sha256':hashlib.sha256((R/'C0389-Jeep-Wrangler-Rubicon.blend').read_bytes()).hexdigest(),'vehicle_source_triangles':0,'donor_components':len(objects),'source_bounds_m':{},'degenerate_geometry':0,'triangles_missing_material':0,'triangles_missing_uv':0,'collapsed_primary_uv':0,'nonfinite_vertices':0,'uv_sets':{},'source_roles':{},'poses':[]}
pts=[]; mats=set();h=hashlib.sha256()
def world(o):return [o.matrix_world@v.co for v in o.data.vertices]
for o in objects:
 me=o.data;me.calc_loop_triangles();xyz=world(o);pts.extend(xyz);mats|=set(m for m in me.materials if m);a['nonfinite_vertices']+=sum(not all(map(math.isfinite,v)) for v in xyz);a['uv_sets'][len(me.uv_layers)]=a['uv_sets'].get(len(me.uv_layers),0)+1
 a['source_roles'][o.name]=dict(owner=o.parent.name,triangles=len(me.loop_triangles));k=o['source_primitive']
 for tri in me.loop_triangles:
  v=[xyz[i] for i in tri.vertices];key=tuple(sorted(quant(x) for x in v)); actual[k][key]+=1;h.update(str((k,key)).encode())
  a['vehicle_source_triangles']+=1;a['degenerate_geometry']+=((v[1]-v[0]).cross(v[2]-v[0]).length<1e-12)
  if len(me.materials)<=tri.material_index or me.materials[tri.material_index] is None:a['triangles_missing_material']+=1
  if not me.uv_layers.active:a['triangles_missing_uv']+=1
  else:
   uv=[me.uv_layers.active.data[i].uv[:] for i in tri.loops];u,v,w=uv;a['collapsed_primary_uv']+=abs((v[0]-u[0])*(w[1]-u[1])-(v[1]-u[1])*(w[0]-u[0]))<1e-12
a['geometry_sha256']=h.hexdigest();a['geometry_quantisation_m']=1e-5;a['base_donor_triangle_multisets_exact']=all(source[k]==actual[k] for k in source);a['multiset_differences']={k:[sum((source[k]-actual[k]).values()),sum((actual[k]-source[k]).values())] for k in source if source[k]!=actual[k]};a['materials']=len(mats);a['source_bounds_m']=dict(min=list(map(min,zip(*pts))),max=list(map(max,zip(*pts))));a['material_slots']=sorted(m.name for m in mats)
a['file_images']=[dict(name=im.name,packed=bool(im.packed_file),width=im.size[0],height=im.size[1]) for im in bpy.data.images if im.source=='FILE' and im.users>0];assert all(i['packed'] for i in a['file_images'])
a['door_articulation_method']='one pivot at a time; compared every vertex with explicit rigid reference rotation at fitted parent pivot; unrelated pieces must not move; exact closure verified. Does not certify collision/hinge travel.'
def flat():return {o.name:world(o) for o in objects}
baseline=flat()
for par in sorted(o for o in (p.name for p in s.objects) if o.startswith(('Door.','Wheel.')) and s.objects[o].type=='EMPTY'):
 p=s.objects[par];isd=par.startswith('Door');angle=p['preview_open_deg'] if isd else 50
 p.rotation_euler[2 if isd else 1]=math.radians(angle);bpy.context.view_layer.update();actualp=flat();ref=Matrix.Translation(p.location)@Matrix.Rotation(math.radians(angle),4,'Z' if isd else 'Y')@Matrix.Translation(-p.location);moved=unrelated=error=0;owned=[]
 for ob in objects:
  own=ob.parent==p
  if own:owned.append(ob.name)
  for v,w in zip(baseline[ob.name],actualp[ob.name]):
   if own:error=max(error,(ref@v-w).length);moved+=(v-w).length>1e-5
   else:unrelated=max(unrelated,(v-w).length)
 p.rotation_euler=(0,0,0);bpy.context.view_layer.update();closure=max((a-b).length for o in objects for a,b in zip(baseline[o.name],world(o)));a['poses'].append(dict(owner=par,angle_deg=angle,components=owned,vertices_moved=moved,independent_rigid_error_m=error,unowned_motion_m=unrelated,closure_m=closure));assert moved>10 and error<1e-6 and unrelated==0 and closure==0
assert sum(o['derived_from'].startswith('Glass.') for o in s.objects if 'depth_m' in o)==6
for o in objects:
 if 'glass_build' in o and '25um' in o['glass_build']:
  assert o.modifiers[0].material_offset==1 and len(o.data.materials)==2 and abs(o.data.materials[1]['stack_thickness_m']-25e-6)<1e-10
a['optics']=[dict(name=o.name,geometry_thickness_m=o['optical_thickness_m'],material=o.data.materials[0].name) for o in objects if 'optical_thickness_m' in o];a['shell_transitions']=[dict(name=o.name,offset_m=o['depth_m'],ratio=o.data.materials[0]['interface_ratio']) for o in s.objects if 'depth_m' in o];assert len(a['optics'])==5 and len(a['shell_transitions'])==6
(R/'QA/fresh-reopen.json').write_text(json.dumps(a,indent=2));print('SUMMARY',[(k,v) for k,v in a.items() if k not in ['poses','source_roles','optics','material_slots','file_images']]);assert a['vehicle_source_triangles']==nsource and not a['nonfinite_vertices'] and not a['triangles_missing_uv'] and not a['triangles_missing_material']
