"""Applies dense facial art controls to exact verified source character masters.
Shared BVH surface for hair/accessory clearance, never a bodily impact model."""
import bpy,sys,json,hashlib,zipfile,math,os,time
from pathlib import Path
import numpy as np
from mathutils import Vector as V
from mathutils.bvhtree import BVHTree
D=Path(__file__).resolve().parent;sys.path.insert(0,str(D));from dense import build,TARGET
M=Path(os.environ.get('CHARACTER_MASTERS','/tmp/teef-character-rebuild-v02/masters'));OUT=D/'applied';OUT.mkdir(exist_ok=True);(D/'qa').mkdir(exist_ok=True)
ctrl_names=['smile','brow_lift','cheek_raise']
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def arr(mesh):a=np.empty(len(mesh.vertices)*3,np.float32);mesh.vertices.foreach_get('co',a);return a.reshape(-1,3)
def att(me,name,domain,values):a=me.attributes.new(name,'INT' if np.issubdtype(values.dtype,np.integer) else 'FLOAT',domain);a.data.foreach_set('value',values.astype(np.int32 if np.issubdtype(values.dtype,np.integer) else np.float32));return a
def shape(obj,name,coords,owner,prop):
 key=obj.shape_key_add(name=name,from_mix=False);key.data.foreach_set('co',np.asarray(coords,np.float32).reshape(-1));key.slider_min=-1;key.slider_max=1
 drv=key.driver_add('value').driver;drv.type='SCRIPTED';var=drv.variables.new();var.name='v';var.type='SINGLE_PROP';var.targets[0].id=owner;var.targets[0].data_path='["'+prop+'"]';drv.expression='v';return key
def bary(t,p):
 e1=t[1]-t[0];e2=t[2]-t[0];q=p-t[0];a=e1@e1;b=e1@e2;c=e2@e2;den=a*c-b*b;assert den>1e-24
 x=(q@e1*c-q@e2*b)/den;y=(q@e2*a-q@e1*b)/den
 w=np.clip([1-x-y,x,y],0,1);return w/np.sum(w)
def process(p):
 id=p.name.split('-')[1];meta=json.load(open(D/f'{id}-original.json'));assert meta['master_sha256']==sha(p)
 data=np.load(D/f'{id}-original.npz');start=time.monotonic();s=build(data,meta);v,f,pts=s['vertices'],s['faces'],s['points'];assert not any(r['inverted_or_zero_faces'] for r in s['qa']['expression_fixtures'])
 bpy.ops.wm.open_mainfile(filepath=str(p));bpy.context.preferences.filepaths.save_version=0
 rig=bpy.data.objects['Runtime Rig · 43 exact transforms']
 root=next(c for c in bpy.data.collections if c.get('source_packed_sha256'))
 col=bpy.data.collections.new(id+' FacialDense · 100k facets + 100k actuators');root.children.link(col);col['master_sha256']=meta['master_sha256'];col['scope']='Facial animation and cosmetic accessory clearance';col['status']='HOLD live title and physical performance'
 owner=bpy.data.objects.new(id+' Facial art controls',None);col.objects.link(owner);owner.parent=rig;owner.empty_display_type='PLAIN_AXES';owner.empty_display_size=.03
 for n in ctrl_names:owner[n]=0.;owner.id_properties_ui(n).update(min=-1.0,max=1.0,description='Artist expression control only')
 owner['actuation_points']=TARGET;owner['collider_primitives']=TARGET;owner['mask_note']='Original full facial artwork under headwear; hidden skin is not newly exposed or game collision enabled.'
 me=bpy.data.meshes.new(id+' facial collider tessellation');me.from_pydata(v.tolist(),[],f.tolist());me.update();o=bpy.data.objects.new(id+' Facial collision mesh · 100000 facets',me);col.objects.link(o);o.parent=rig;o.hide_render=True;o.display_type='WIRE';o.hide_set(True)
 att(me,'collider_id','FACE',np.arange(TARGET,dtype=np.int32));att(me,'source_triangle','FACE',s['parents'])
 sf=data['source_faces'][s['parents']];att(me,'source_polygon','FACE',sf[:,0]);att(me,'source_polygon_triangle','FACE',sf[:,1])
 att(me,'source_anchor_triangle','POINT',s['vertex_parent'])
 for k in range(3):att(me,f'source_bary_{k}','POINT',s['vertex_bary'][:,k])
 # Actual Blender cloth collision surface; disabled by default, not a title/physical contact feature.
 mod=o.modifiers.new('Facial accessory clearance only · disabled until qualified','COLLISION');mod.show_viewport=False;mod.show_render=False
 o['primitive_count']=TARGET;o['collision_scope']='Shared triangle mesh BVH; one object, not 100000 rigid bodies';o['source_registration']='Original source facial skin artwork, registered to the current master'
 ps=bpy.data.meshes.new(id+' facial actuation records');ps.from_pydata(pts.tolist(),[],[]);ps.update()
 po=bpy.data.objects.new(id+' Facial actuation points · 100000',ps);col.objects.link(po);po.parent=rig;po.hide_render=True;po.hide_set(True)
 att(ps,'actuator_id','POINT',np.arange(TARGET,dtype=np.int32));att(ps,'collider_id','POINT',np.arange(TARGET,dtype=np.int32))
 for k,pr in enumerate(ctrl_names):att(ps,pr,'POINT',s['weights'][:,k])
 po['actuation_scope']='Independent per-facet centroid records. dense.py supports individual local edits; preview controls are smooth field.'
 o.shape_key_add(name='Basis');po.shape_key_add(name='Basis')
 for k,(n,pose) in enumerate(zip(ctrl_names,s['poses'])):shape(o,n,pose[0],owner,n);shape(po,n,pose[1],owner,n)
 # Binding to the actual current rendered skin. We do not add exposed geometry behind masks.
 # Map visible master face vertices to the dense source patch; if >2mm away, hold that vertex.
 tree=BVHTree.FromPolygons(v.tolist(),f.tolist(),all_triangles=True,epsilon=0.0)
 # Test actual Blender BVH nearest query at 1000 deterministic actuator locations and posed positions.
 I=np.linspace(0,TARGET-1,1000,dtype=np.int64);errors=[];posed_errors=[]
 for j in I:
  q=tree.find_nearest(V(pts[j]));assert q[0] is not None;errors.append(q[3])
 assert max(errors)<2e-6,max(errors)
 posed=s['poses'][3][0];pt=s['poses'][3][1];tt=BVHTree.FromPolygons(posed.tolist(),f.tolist(),all_triangles=True,epsilon=0.)
 for j in I:
  q=tt.find_nearest(V(pt[j]));assert q[0] is not None;posed_errors.append(q[3])
 assert max(posed_errors)<2e-6,max(posed_errors)
 skin_stats=[]
 for so in [a for a in bpy.data.objects if a.type=='MESH' and a.get('semantic_role')=='skin' and a.get('lod') in (0,1,2)]:
  src=arr(so.data).astype(float);zlo,zhi,ymax=[meta[k] for k in ('zlo_m','zhi_m','ymax_m')]
  sel=np.flatnonzero((src[:,2]>=zlo)&(src[:,2]<=zhi)&(src[:,1]<=ymax))
  mapping=[];dists=[]
  for i in sel:
   hit=tree.find_nearest(V(src[i]));pos,_,ix,d=hit
   if pos is not None and d<=.002:
    mapping.append((int(i),int(ix),bary(v[f[ix]],np.array(pos))));dists.append(float(d))
  if not len(mapping):continue
  if so.data.shape_keys is None:so.shape_key_add(name='Basis')
  for k,n in enumerate(ctrl_names):
   result=src.copy();delta=s['poses'][k][0]-v
   for i,ix,w in mapping:result[i]+=w@delta[f[ix]]
   shape(so,'FacialDense '+n,result,owner,n)
  so['facial_dense_bound_vertices']=len(mapping);so['facial_dense_held_vertices']=len(sel)-len(mapping)
  skin_stats.append(dict(lod=int(so['lod']),selected=len(sel),bound=len(mapping),held=len(sel)-len(mapping),max_source_distance_m=max(dists),p95_source_distance_m=float(np.percentile(dists,95))))
 # The exact current runtime master remains neutral on open. Verify each common control driver at 0.75/0.5/0.25.
 for n,z in zip(ctrl_names,[.75,.5,.25]):owner[n]=z
 owner.update_tag();bpy.context.view_layer.update()
 assert all(abs(o.data.shape_keys.key_blocks[n].value-z)<1e-6 for n,z in zip(ctrl_names,[.75,.5,.25]))
 assert all(abs(po.data.shape_keys.key_blocks[n].value-z)<1e-6 for n,z in zip(ctrl_names,[.75,.5,.25]))
 for so in [a for a in bpy.data.objects if a.type=='MESH' and a.get('facial_dense_bound_vertices')]:
  assert all(abs(so.data.shape_keys.key_blocks['FacialDense '+n].value-z)<1e-6 for n,z in zip(ctrl_names,[.75,.5,.25]))
 for n in ctrl_names:owner[n]=0.
 owner.update_tag();bpy.context.view_layer.update();assert all(abs(o.data.shape_keys.key_blocks[n].value)<1e-7 for n in ctrl_names)
 out=OUT/(p.stem+'-FacialDense.blend');bpy.ops.wm.save_as_mainfile(filepath=str(out),compress=True)
 qa=dict(s['qa'],identity=id,actual_master_sha256=sha(out),source_master_sha256=meta['master_sha256'],original_face_source_geometry=meta,skin_bindings=skin_stats,blender_neutral_centroid_query_max_m=float(max(errors)),blender_posed_centroid_query_max_m=float(max(posed_errors)),driver_fixture_verified=True,build_seconds=time.monotonic()-start)
 # Fresh reopen and verify actual primitive/record counts and exact stable identifiers.
 bpy.ops.wm.open_mainfile(filepath=str(out));o=bpy.data.objects[id+' Facial collision mesh · 100000 facets'];po=bpy.data.objects[id+' Facial actuation points · 100000'];assert len(o.data.polygons)==TARGET and len(po.data.vertices)==TARGET and len(po.data.polygons)==0
 a=np.empty(TARGET,np.int32);o.data.attributes['collider_id'].data.foreach_get('value',a);assert np.array_equal(a,np.arange(TARGET));po.data.attributes['actuator_id'].data.foreach_get('value',a);assert np.array_equal(a,np.arange(TARGET));assert o.modifiers[0].type=='COLLISION' and not o.modifiers[0].show_viewport
 qa['fresh_reopen']=True;qa['blend_bytes']=out.stat().st_size
 (D/'qa'/f'{id}.json').write_text(json.dumps(qa,indent=2));print('APPLIED',id,qa['collider_primitives'],qa['actuation_points'],qa['skin_bindings'],qa['blend_bytes'],flush=True)
 return out
if __name__=='__main__':
 ids=sys.argv[sys.argv.index('--')+1:]
 for p in sorted(M.glob('*.blend')):
  if ids and p.name.split('-')[1] not in ids:continue
  process(p)
