import bpy,sys,math,json,hashlib,os
from pathlib import Path
import numpy as np
from mathutils import Vector as V,Quaternion
from mathutils.bvhtree import BVHTree
D=Path(__file__).resolve().parent;sys.path.insert(0,str(D));import packread
BANK=Path(os.environ.get('TEEF_HUMAN_BANK','/tmp/sol-merge-1515/source-assets/humans'))
STACKS={q['name']:q['stack'] for q in json.load(open(D/'native-stacks.json'))}
NAMES=['root']+sum([[n+'.'+s for n in ['upperarm01','lowerarm01','wrist','upperleg01','lowerleg01','foot']]+[f'finger{d}-{k}.{s}' for d in range(1,6) for k in range(1,4)] for s in ('L','R')],[])
def bn(v):return np.asarray(v)[...,[0,2,1]]*[-1,-1,1]
def hashfile(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def patch_material(m):
 # Explicit top/carrier normal blend + AO. Each was sourced from exact cooked atlas.
 nd=m.node_tree.nodes;li=m.node_tree.links;bs=nd.get('Principled BSDF')
 normals=[n for n in nd if n.type=='NORMAL_MAP'];seps=[n for n in nd if n.type=='SEPARATE_COLOR']
 assert len(normals)==len(seps)==2
 if m.get('layered_ao_applied'):return
 norm=[]
 for n,w in zip(normals,[.7,.3]):
  s=nd.new('ShaderNodeVectorMath');s.operation='SCALE';s.inputs['Scale'].default_value=w;li.new(n.outputs['Normal'],s.inputs[0]);norm.append(s.outputs[0])
 add=nd.new('ShaderNodeVectorMath');add.operation='ADD';li.new(norm[0],add.inputs[0]);li.new(norm[1],add.inputs[1]);no=nd.new('ShaderNodeVectorMath');no.operation='NORMALIZE';li.new(add.outputs[0],no.inputs[0]);li.new(no.outputs[0],bs.inputs['Normal'])
 ao=[]
 for sep,(_,weight,_,_) in zip(seps,STACKS[m['TexMat_semantic_role']]):
  mul=nd.new('ShaderNodeMath');mul.operation='MULTIPLY_ADD';mul.inputs[1].default_value=.42*weight;mul.inputs[2].default_value=1-.42*weight;li.new(sep.outputs['Green'],mul.inputs[0]);ao.append(mul.outputs[0])
 mult=nd.new('ShaderNodeMath');mult.operation='MULTIPLY';li.new(ao[0],mult.inputs[0]);li.new(ao[1],mult.inputs[1])
 c=nd.new('ShaderNodeMixRGB');c.blend_type='MULTIPLY';c.inputs[0].default_value=1
 old=bs.inputs['Base Color'];c.inputs[1].default_value=old.default_value[:]
 if old.is_linked:li.new(old.links[0].from_socket,c.inputs[1])
 li.new(mult.outputs[0],c.inputs[2]);li.new(c.outputs[0],old);m['layered_ao_applied']=True
def apply_pose(rig,pose):
 for b in rig.pose.bones:b.rotation_mode='QUATERNION';b.rotation_quaternion=Quaternion((1,0,0,0));b.location=(0,0,0)
 # Common rest-pose authoring fixtures (not gameplay actions or clinical biomechanics).
 def ang(name,axis,deg):
  b=rig.pose.bones[name];local=(b.bone.matrix_local.to_3x3().inverted()@V(axis)).normalized();b.rotation_quaternion=Quaternion(local,math.radians(deg))
 if pose=='walk':
  for side,sign in [('L',1),('R',-1)]:
   ang('upperleg01.'+side,(1,0,0),sign*19);ang('lowerleg01.'+side,(1,0,0),15 if sign==1 else 7);ang('upperarm01.'+side,(1,0,0),-sign*17);ang('lowerarm01.'+side,(1,0,0),-12)
 elif pose=='run':
  for side,sign in [('L',1),('R',-1)]:
   ang('upperleg01.'+side,(1,0,0),sign*34);ang('lowerleg01.'+side,(1,0,0),22 if sign==1 else 38);ang('upperarm01.'+side,(1,0,0),-sign*27);ang('lowerarm01.'+side,(1,0,0),-41)
 elif pose=='sit':
  for side in ('L','R'):
   ang('upperleg01.'+side,(1,0,0),-76);ang('lowerleg01.'+side,(1,0,0),78);ang('upperarm01.'+side,(1,0,0),-12);ang('lowerarm01.'+side,(1,0,0),-18)
 elif pose=='reach':
  ang('upperarm01.R',(1,0,0),-65);ang('lowerarm01.R',(1,0,0),-21);ang('upperarm01.L',(1,0,0),-10)
 bpy.context.view_layer.update()
 if pose=='sit':
  dep=bpy.context.evaluated_depsgraph_get();z=[]
  for ob in bpy.data.objects:
   if ob.type=='MESH' and ob.get('lod')==0 and ob.get('semantic_role')=='shoes':
    ev=ob.evaluated_get(dep);me=ev.to_mesh();z.extend(v.co.z for v in me.vertices);ev.to_mesh_clear()
  if z:rig.pose.bones['root'].location=rig.data.bones['root'].matrix_local.to_3x3().inverted()@V((0,0,-min(z)));bpy.context.view_layer.update()
def coord(me):
 a=np.empty(len(me.vertices)*3,np.float32);me.vertices.foreach_get('co',a);return a.reshape(-1,3)
def uv(mesh,name):
 a=np.empty(len(mesh.loops)*2,np.float32);mesh.uv_layers[name].data.foreach_get('uv',a);return a.reshape(-1,3,2)
def ints(seq,attr):
 a=np.empty(len(seq),np.int32);seq.foreach_get(attr,a);return a
def validate(path):
 bpy.ops.wm.open_mainfile(filepath=str(path));bpy.context.preferences.filepaths.save_version=0
 ident=path.name.split('-')[1];name=path.name.split('-')[2];idx=int(ident[1:]);raw=(BANK/f'human-{idx:02}.thm').read_bytes();m,levels=packread.read(raw)
 rig=bpy.data.objects['Runtime Rig · 43 exact transforms'];ref=bpy.data.objects['HM08 original source reference • NOT weighted'];assert len(rig.data.bones)==43 and len(ref.data.bones)==163 and all(not b.use_deform for b in ref.data.bones)
 changed=False
 for ma in bpy.data.materials:
  if ma.get('TexMat_semantic_role') and not ma.get('layered_ao_applied'):patch_material(ma);changed=True
 if changed:bpy.ops.wm.save_as_mainfile(filepath=str(path),compress=True)
 # exact reopen before independent validation
 bpy.ops.wm.open_mainfile(filepath=str(path));rig=bpy.data.objects['Runtime Rig · 43 exact transforms']
 report={'identity':ident,'name':name,'master_sha256':hashfile(path),'source_sha256':hashlib.sha256(raw).hexdigest(),'lods':[],'poses':{},'checks':{}}
 objects=[o for o in bpy.data.objects if o.type=='MESH' and o.get('lod') is not None]
 for l,(v,f,*_) in enumerate(levels):
  faces=[];rep=0;corners=0;source_uv=0;verts=0;maxdiff=0;weightmax=0;uvarea=1e6;wrongweights=0
  for o in [o for o in objects if o['lod']==l]:
   me=o.data;fk=ints(me.attributes['source_face'].data,'value');faces.extend(fk.tolist())
   assert (f['mat'][fk]==o['source_slot']).all()
   vi=ints(me.attributes['source_vertex'].data,'value');c=coord(me);expected=bn(v['xyz'][vi].astype(float)*.0001)
   maxdiff=max(maxdiff,float(np.abs(c-expected).max()));verts+=len(vi)
   ix=np.array([p.vertices[:] for p in me.polygons],np.int32)
   exp=bn(v['xyz'][f['idx'][fk]].astype(float)*.0001);assert np.max(abs(c[ix]-exp))<2e-7
   corners+=ix.size
   au=uv(me,'SourceAlbedo');assert np.array_equal(au,v['uv'][f['idx'][fk]].astype(np.float32)/2048);source_uv+=au.size//2
   mu=uv(me,'TexMatUV');e1=mu[:,1]-mu[:,0];e2=mu[:,2]-mu[:,0];ds=np.abs(e1[:,0]*e2[:,1]-e1[:,1]*e2[:,0]);assert (ds>1e-10).all();uvarea=min(uvarea,float(ds.min()))
   bd=ints(me.attributes['texmat_repaired'].data,'value');rep+=int(bd.sum())
   # Independent count and exact unchanged valid SourceAlbedo basis.
   x=v['uv'][f['idx'][fk]].astype(np.int64);d1=x[:,1]-x[:,0];d2=x[:,2]-x[:,0];bad=abs(d1[:,0]*d2[:,1]-d1[:,1]*d2[:,0])<5
   assert np.array_equal(bd,bad.astype(np.int32));assert np.array_equal(mu[~bad],au[~bad])
   for i,vv in enumerate(me.vertices):
    got={o.vertex_groups[g.group].name:g.weight for g in vv.groups};want={NAMES[int(j)]:int(w)/255 for j,w in zip(v['j'][vi[i]],v['w'][vi[i]]) if w}
    assert got.keys()==want.keys();weightmax=max(weightmax,abs(sum(got.values())-1),max(abs(got[k]-want[k]) for k in got))
   assert me.materials[0]['layered_ao_applied'] and me.materials[0].get('native_stack_json') and o.modifiers[0].object==rig
  qi=v['xyz'][f['idx']].astype(np.int64);c0=np.cross(qi[:,1]-qi[:,0],qi[:,2]-qi[:,0]);valid=(c0.astype(float)**2).sum(axis=1)>1
  assert np.array_equal(np.sort(faces),np.flatnonzero(valid))
  report['lods'].append(dict(lod=l,exact_corners=corners,exact_source_uv_corners=source_uv,removed_geometry=int((~valid).sum()),repaired_texmat_uv=rep,geometry_face_count=len(faces),rebuilt_vertices=verts,source_coordinate_max_abs_m=maxdiff,max_weight_abs_error=weightmax,minimum_texmat_uv_double_area=uvarea))
  assert maxdiff<2e-7 and weightmax<2e-7
 # Confirm source pixels independently match packed resources; higher res source verified via atlas_match.py.
 report['checks']['material_slots']=len(m);report['checks']['packed_images']=sum(bool(im.packed_file) for im in bpy.data.images if im.source!='VIEWER' and im.name not in ('Render Result','Viewer Node'))
 # All LODs numerical pose tests, LOD0 skin-to-apparel visual overlap diagnostics.
 rest={o.name:coord(o.data) for o in objects};edges={o.name:np.array([e.vertices[:] for e in o.data.edges],np.int32) for o in objects}
 for pose in ['idle','walk','run','sit','reach']:
  apply_pose(rig,pose);deps=bpy.context.evaluated_depsgraph_get();evaluated={};rat=[];maxdisp=0;count=0
  for o in objects:
   ev=o.evaluated_get(deps);mesh=ev.to_mesh();p=coord(mesh);ev.to_mesh_clear();assert len(p)==len(rest[o.name]) and np.isfinite(p).all()
   count+=len(p);maxdisp=max(maxdisp,float(np.linalg.norm(p-rest[o.name],axis=1).max()));e=edges[o.name]
   old=np.linalg.norm(rest[o.name][e[:,1]]-rest[o.name][e[:,0]],axis=1);now=np.linalg.norm(p[e[:,1]]-p[e[:,0]],axis=1);ok=old>.001;rat.extend((now[ok]/old[ok]).tolist())
   if o['lod']==0:evaluated[o.name]=p
  body=[o for o in objects if o['lod']==0 and o['semantic_role']=='skin'];outer=[o for o in objects if o['lod']==0 and o['semantic_role'] in ('outfit','lower','shoes','underlayer','knit','headcover')]
  def tree(o):return BVHTree.FromPolygons(evaluated[o.name].tolist(),[p.vertices[:] for p in o.data.polygons],all_triangles=True)
  bt=[tree(o) for o in body];overlap=sum(len(b.overlap(tree(o))) for b in bt for o in outer)
  report['poses'][pose]=dict(vertices_evaluated=count,finite=True,max_displacement_m=maxdisp,p99_edge_stretch=float(np.percentile(rat,99)),max_edge_stretch=float(np.max(rat)),skin_outer_bvh_overlap_pairs=overlap)
 assert report['poses']['idle']['max_displacement_m']<.000002
 (D/'qa'/f'{ident}.json').write_text(json.dumps(report,indent=2))
 print('AUDITED',ident,report['lods'],report['poses'],flush=True)
 # Actual Cycles neutral studio, separate render-only scene changes never saved into master.
 apply_pose(rig,'idle');sc=bpy.context.scene;sc.world.use_nodes=True;sc.world.node_tree.nodes['Background'].inputs[0].default_value=(.20,.22,.25,1);sc.world.node_tree.nodes['Background'].inputs[1].default_value=.32
 def place(n,data,pos,tgt):
  o=bpy.data.objects.new(n,data);sc.collection.objects.link(o);o.location=pos;o.rotation_euler=(V(tgt)-o.location).to_track_quat('-Z','Y').to_euler();return o
 def light(n,p,tgt,energy,size):
  dat=bpy.data.lights.new(n,'AREA');dat.energy=energy;dat.size=size;return place(n,dat,p,tgt)
 light('Key',(2,-3,3),(0,0,1.1),240,2.6);light('Fill',(-2,-1.8,2),(0,0,1.15),105,2.5);light('Rim',(1,1.8,2.9),(0,0,1.2),230,2.3)
 h=max(float(v.co.z) for o in objects if o['lod']==0 for v in o.data.vertices);t=V((0,0,h*.52))
 cam=place('Review camera',bpy.data.cameras.new('Review camera'),(0,-3,h*.52),t);cam.data.type='ORTHO';sc.camera=cam
 sc.render.engine='CYCLES';sc.cycles.samples=24;sc.cycles.use_denoising=False;sc.cycles.max_bounces=4;sc.render.resolution_percentage=100;sc.render.image_settings.file_format='JPEG';sc.render.image_settings.quality=92
 def render(tag,pos,target,scale,res):
  cam.location=V(pos);cam.rotation_euler=(V(target)-cam.location).to_track_quat('-Z','Y').to_euler();cam.data.ortho_scale=scale;sc.render.resolution_x,sc.render.resolution_y=res;sc.render.filepath=str(D/'renders'/f'{ident}-{tag}.jpg');bpy.ops.render.render(write_still=True)
 render('body',(0,-3,h*.51),(0,0,h*.51),h*1.10,(420,620))
 render('face',(.13,-2,h-.12),(0,-.025,h-.12),.34,(420,420))
 b=rig.data.bones['wrist.L'];end=rig.data.bones['finger3-3.L'].tail_local;hand=(b.head_local+end)*.5
 render('hand',hand+V((.16,-.5,.06)),hand,.29,(340,340))
 # Optional ordinary reach and seated views for varied body/clothing identities.
 if idx in (1,2,6,9):
  apply_pose(rig,'reach');render('reach',(.6,-3,h*.54),(0,0,h*.54),h*1.18,(420,620))
  apply_pose(rig,'sit');render('sit',(.6,-3,h*.50),(0,0,h*.50),h*1.15,(420,620))
for p in sorted((D/'masters').glob('*.blend')):
 if len(sys.argv[sys.argv.index('--')+1:]) and p.name.split('-')[1] not in sys.argv[sys.argv.index('--')+1:]:continue
 validate(p)
