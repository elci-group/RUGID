import bpy,json,math,numpy as np,hashlib
from pathlib import Path
from mathutils import Vector as V,Quaternion
from mathutils.bvhtree import BVHTree
P=Path(__file__).parent
A=Path('/tmp/teef-character-rebuild-v02/masters/TEEF-H03-Leon-Rebuilt.blend')
B=P/'TEEF-H03-Leon-Collar-Fit.blend'
J=json.loads((P/'fit.json').read_text())
def gate(co):return abs(co.x)<.15 and 1.405<co.z<1.56
src=Path('/tmp/teef-character-rebuild-v02/qa_and_render.py').read_text()
exec(src[src.index('def apply_pose'):src.index('def coord')])
def hashes(a):
 h=hashlib.sha256()
 for b in a:h.update(b)
 return h.hexdigest()
def state(o):
 m=o.data
 co=np.array([tuple(v.co) for v in m.vertices],np.float32)
 f=np.array([p.vertices[:] for p in m.polygons],np.int32)
 uv=[np.array([x.uv[:] for x in l.data],np.float32).tobytes() for l in m.uv_layers]
 weights=json.dumps([[(g.group,g.weight) for g in v.groups] for v in m.vertices]).encode()
 attr=[json.dumps([x.value for x in at.data]).encode() for at in m.attributes if at.name in ('source_face','source_vertex')]
 return co,hashes([f.tobytes(),*uv,weights,*attr,json.dumps([x.name for x in m.materials]).encode()])
def snap_images():
 return {i.name:hashlib.sha256(i.packed_file.data).hexdigest() for i in bpy.data.images if i.packed_file}
def snap_materials():
 d={}
 for m in bpy.data.materials:
  if not m.use_nodes:continue
  nodes=sorted((n.name,n.type,[(i.name,str(i.default_value) if not hasattr(i.default_value,'__len__') else tuple(i.default_value)) for i in n.inputs if hasattr(i,'default_value')]) for n in m.node_tree.nodes)
  links=sorted((l.from_node.name,l.from_socket.identifier,l.to_node.name,l.to_socket.identifier) for l in m.node_tree.links)
  d[m.name]=hashes([str(nodes).encode(),str(links).encode()])
 return d
def getpose(o):
 ev=o.evaluated_get(bpy.context.evaluated_depsgraph_get());m=ev.to_mesh();p=np.array([tuple(v.co) for v in m.vertices],np.float32);ev.to_mesh_clear();return p
def extra_pose(rig,which):
 apply_pose(rig,'idle')
 if which in ('reach_left','shoulder_twist'):
  for side,s in [('L',1),('R',-1)]:
   b=rig.pose.bones['upperarm01.'+side];axis=V((1,0,0)) if which=='reach_left' else V((0,0,1))
   local=(b.bone.matrix_local.to_3x3().inverted()@axis).normalized();b.rotation_quaternion=Quaternion(local,math.radians(-50 if which=='reach_left' and side=='L' else (12*s if which=='shoulder_twist' else -8)))
  bpy.context.view_layer.update()
 else:apply_pose(rig,which)
def eval_scene(path,before=None):
 bpy.ops.wm.open_mainfile(filepath=str(path))
 rig=bpy.data.objects['Runtime Rig · 43 exact transforms'];obs=[o for o in bpy.data.objects if o.type=='MESH' and o.get('lod') is not None]
 data={o.name:state(o) for o in obs}
 im=snap_images();mat=snap_materials()
 qa={'master_sha256':hashlib.sha256(path.read_bytes()).hexdigest(),'poses':{},'images':len(im),'materials':len(mat),'independent_neck':False,'head_bones':[b.name for b in rig.data.bones if 'neck' in b.name.lower() or 'head' in b.name.lower()]}
 if before:
  b,bi,bm=before
  assert im==bi and mat==bm
  for k,(co,sig) in data.items():
   old,si=b[k];assert sig==si and co.shape==old.shape
   changed=np.flatnonzero(np.any(co!=old,axis=1))
   assert list(changed)==J.get(k,{}).get('changed_indices',[])
   assert all(gate(V(old[i])) for i in changed)
  qa['source_preserved']={'objects':len(data),'vertices':sum(len(c) for c,s in data.values()),'topology_uv_weights_material_provenance_exact':True,'packed_images_exact':True,'node_materials_exact':True,'changed_positions':sum(x['moved'] for x in J.values())}
 for pose in ['idle','walk','run','sit','reach','reach_left','shoulder_twist']:
  extra_pose(rig,pose);result={}
  for l in range(3):
   os=[o for o in obs if o['lod']==l];coords={o.name:getpose(o) for o in os}
   def bt(o):return BVHTree.FromPolygons(coords[o.name].tolist(),[p.vertices[:] for p in o.data.polygons],all_triangles=True)
   sk=next(o for o in os if o['semantic_role']=='skin');skc=coords[sk.name];skin_tree=bt(sk)
   counts={}
   for o in os:
    if o['semantic_role'] not in ('outfit','lower','shoes','underlayer','knit','headcover'):continue
    pair=skin_tree.overlap(bt(o));origsk=(before[0] if before else data)[sk.name][0];orig=(before[0] if before else data)[o.name][0]
    n=len(pair);neck=sum(gate(V(origsk[list(sk.data.polygons[a].vertices)].mean(0))) and gate(V(orig[list(o.data.polygons[b].vertices)].mean(0))) for a,b in pair)
    counts[o.name]=[n,neck]
   rat=[];verts=0
   for o in os:
    p=coords[o.name];assert np.isfinite(p).all();verts+=len(p)
    r=data[o.name][0];e=np.array([e.vertices[:] for e in o.data.edges],np.int32);bas=np.linalg.norm(r[e[:,1]]-r[e[:,0]],axis=1);now=np.linalg.norm(p[e[:,1]]-p[e[:,0]],axis=1);ok=bas>.001;rat.extend((now[ok]/bas[ok]).tolist())
   result[str(l)]={'overlap_total':sum(x[0] for x in counts.values()),'collar_overlap':sum(x[1] for x in counts.values()),'counts':counts,'vertices':verts,'p99_stretch':float(np.percentile(rat,99))}
  qa['poses'][pose]=result
 return (data,im,mat),qa
before,qa=eval_scene(A);_,qb=eval_scene(B,before)
# Evaluate exact same fixed ROI rest vertex identities for before and after except after values gate uses updated centers only.
res={'before':qa,'after':qb,'notes':'BVH overlap candidates, not exact signed collision volume. Seven ordinary shoulder/arm-body fixtures, all three LODs. Native rig has no independent neck bone, therefore separate neck turn fit not demonstrated.'}
(P/'qa.json').write_text(json.dumps(res,indent=1))
for pose in qa['poses']:
 print(pose,[(l,qa['poses'][pose][l]['collar_overlap'],qb['poses'][pose][l]['collar_overlap'],qa['poses'][pose][l]['overlap_total'],qb['poses'][pose][l]['overlap_total']) for l in ['0','1','2']])
