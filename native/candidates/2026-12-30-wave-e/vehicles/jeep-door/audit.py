"""Fresh-open collider source parity and separate physical lower-shell overlap screen."""
import bpy,bmesh,json,math,pathlib,collections,hashlib,struct,zlib,sys
from mathutils import Vector, Matrix
from mathutils.bvhtree import BVHTree
R=pathlib.Path(__file__).resolve().parent;sys.path.insert(0,str(R));from topology import *
s=bpy.context.scene
r=json.load(open(R/'ownership-closure.json'))
def quant(v):return tuple(round(x*100000) for x in v)
def canon(v):return tuple(sorted(quant(p) for p in v))
def mesh_data(o,eval=False):
 ob=o.evaluated_get(bpy.context.evaluated_depsgraph_get()) if eval else o
 mesh=ob.to_mesh() if eval else ob.data;mesh.calc_loop_triangles()
 v=[ob.matrix_world@p.co for p in mesh.vertices];t=[tuple(p.vertices) for p in mesh.loop_triangles]
 if eval:ob.to_mesh_clear()
 return v,t
def colliders(o):
 vs,fs=mesh_data(o);keys=collections.Counter(canon([vs[i] for i in tr]) for tr in fs);return vs,fs,keys
def extract(obs):
 vs=[];ts=[];names=[]
 for o in obs:
  v,tri=mesh_data(o,True);i=len(vs);vs.extend(v);ts.extend(tuple(i+k for k in t) for t in tri);names.extend([o.name]*len(tri))
 return vs,ts,names
objs=sorted([o for o in s.objects if 'source_primitive' in o],key=lambda x:x.name)
# Authored native sidecar is a proposed collision geometry admission: no operation enabled while
# full fixed-body clearance, pane-frame and hinge hardware remain unqualified.
payload=bytearray();report={};pose_witness=[]
def qv(v):return (v.x,v.z,-v.y)
for sd in 'LR':
 door=s.objects['Door.F'+sd];visual=s.objects['Door.LowerSkin__12.0'+sd];coll=s.objects['Door.Collider.Welded.'+sd]
 assert coll.parent==door and visual.parent==door
 vv,vt=mesh_data(visual);src_keys=set(canon([vv[i] for i in tri]) for tri in vt)
 cv,ct,keys=colliders(coll);assert len(src_keys)==len(keys)==92 and src_keys==keys.keys() and max(keys.values())==1
 bm=bmesh.new();bm.from_mesh(coll.data);eulers=len(bm.verts)-len(bm.edges)+len(bm.faces);vol=bm.calc_volume(signed=True);bad=sum(not e.is_manifold or not e.is_contiguous for e in bm.edges)
 assert vol>0 and not bad and eulers==2
 bm.free()
 tree=BVHTree.FromPolygons(cv,ct,all_triangles=True,epsilon=0)
 self_hits=set(tuple(sorted([i,j])) for i,j in tree.overlap(tree) if i!=j and not (set(ct[i])&set(ct[j])))
 # Topological manifold does not by itself imply self-intersection-free. Be explicit.
 # Exact source position+UV intact, collider face count fixed; no hidden culling of flagged self intersections.
 fv,ft,fo=extract([o for o in objs if o.parent!=door])
 f=BVHTree.FromPolygons(fv,ft,all_triangles=True,epsilon=0);rest=set(tree.overlap(f));samples=[]
 pv=door.matrix_world.translation.copy();basis=qv(pv);side=0 if sd=='L' else 1
 payload.extend(struct.pack('<BBHHH3f',side,0,len(cv),len(ct),0,*basis))
 for v in cv:payload.extend(struct.pack('<3f',*qv(v)))
 for tr in ct:payload.extend(struct.pack('<3H',*tr))
 anchors=[o for o in door.children if o.type=='MESH'];closed={o.name:o.matrix_world.copy() for o in anchors};closedverts={o.name:[o.matrix_world@v.co for v in o.data.vertices] for o in anchors}
 angles=[0, .25, .5, .75, 1,2,3,5,8,10,15,21,28,35,42]
 maxpose=0
 for angle in angles:
  sg=-1 if sd=='L' else 1;door.rotation_euler.z=math.radians(sg*angle);bpy.context.view_layer.update()
  mr=Matrix.Translation(pv)@Matrix.Rotation(math.radians(sg*angle),4,'Z')@Matrix.Translation(-pv)
  current,_=mesh_data(coll);t=BVHTree.FromPolygons(current,ct,all_triangles=True,epsilon=0);pairs=set(t.overlap(f));new=pairs-rest
  for o in anchors:
   for p,v in zip(closedverts[o.name],o.data.vertices):
    maxpose=max(maxpose,((mr@p)-(o.matrix_world@v.co)).length)
  for v in current:pose_witness.append(struct.pack('<Bf3f',side,angle*math.pi/180,*qv(v)))
  c=collections.Counter(fo[j] for i,j in new)
  samples.append(dict(angle_deg=angle,all_overlap_pairs=len(pairs),new_vs_rest_pairs=len(new),new_roles=dict(c)))
 door.rotation_euler.z=0;bpy.context.view_layer.update();closure=max(((o.matrix_world@v.co)-w).length for o in anchors for v,w in zip(o.data.vertices,closedverts[o.name]))
 assert closure==0 and maxpose<1e-6
 report[sd]=dict(collider_vertices=len(cv),collider_triangles=len(ct),manifold_orient_edges=138,euler=eulers,signed_independent_volume_m3=vol,self_intersection_flags_nonadjacent=list(sorted(self_hits)),source_welded_triangle_counter_equal=True,rest_overlap_pairs=len(rest),samples=samples,replay_transform_error_m=maxpose,closed_replay_error_m=closure,pivot_native_xyz_m=basis)
 print(sd,'vol',vol,'self',len(self_hits),'prior rest pair',len(rest),'sample new',samples[-1]['new_vs_rest_pairs'],'pose err',maxpose,'closure',closure,flush=True)
# Native binary requires exact master + source SHA receipts and CRC pin; no automatic admission for collision clearance.
master=hashlib.sha256(pathlib.Path(bpy.data.filepath).read_bytes()).digest()
source=bytes.fromhex(ARCH)
crc=zlib.crc32(payload);header=struct.pack('<8s32s32sIII',b'JDCL001\0',master,source,2,len(payload),crc)
(R/'JeepWrangler-W06.dcoll').write_bytes(header+payload)
(R/'pose-witness.bin').write_bytes(b''.join(pose_witness))
out=dict(master_hash=master.hex(),source_zip_hash=source.hex(),payload_crc=crc,sidecar_bytes=len(payload)+len(header),sidecar_sha256=digest(R/'JeepWrangler-W06.dcoll'),scope='Exact corrected native coordinate basis lower-door collider only; per-side hold=0; not live title integration or clearance qualification.',doors=report)
(R/'collider-audit.json').write_text(json.dumps(out,indent=2))
print('PASS',len(pose_witness),'witness points',len(header)+len(payload),'bytes sidecar, CRC',hex(crc))
