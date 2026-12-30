"""Fresh opened .blend vs independently decoded ZIP, independent raw source joint transforms. No exporter imports."""
import bpy,sys,json,hashlib,zipfile,struct,zlib,collections,math,pathlib
from mathutils import Vector,Matrix
from mathutils.bvhtree import BVHTree
R=pathlib.Path(__file__).resolve().parents[1];s=bpy.context.scene;Z=zipfile.ZipFile(R/'source/source.zip');G=json.loads(Z.read('vehicle.mercedes.sprinter.gltf'));blob=Z.read('vehicle.mercedes.sprinter.bin')
def acc(i):
 A=G['accessors'][i];V=G['bufferViews'][A['bufferView']];F=struct.Struct('<'+str({'SCALAR':1,'VEC3':3,'VEC2':2}[A['type']])+{5121:'B',5123:'H',5125:'I',5126:'f'}[A['componentType']]);off=A.get('byteOffset',0)+V.get('byteOffset',0);return [F.unpack_from(blob,off+j*V.get('byteStride',F.size)) for j in range(A['count'])]
def VEC(p):x,y,z=p;return (x,-z,y)
def snap(t):return tuple(round(x*1e5) for x in t)
E=collections.Counter();B=collections.Counter();local_ns=collections.Counter();P=collections.Counter();nativepts=[];baseN=0;bounds=[];native_crc=0; mats=set();image_info={};missing=nov=deg=uvdeg=0;activeT=0
joints={n['name']:n['translation'] for n in G['nodes'] if 'translation' in n}
for M,mesh in enumerate(G['meshes']):
 for K,p in enumerate(mesh['primitives']):
  k=M*10+K;att=p['attributes'];vv=acc(att['POSITION']);uu=acc(att['TEXCOORD_0']);ix=[v[0] for v in acc(p['indices'])]
  offset=joints['Door_L' if M==13 else 'Door_R'] if M in (13,14) else (0,0,0)
  for j in range(0,len(ix),3):
   ids=ix[j:j+3];E[k,tuple(sorted(snap((*VEC(vv[i]),uu[i][0],1-uu[i][1])) for i in ids))]+=1;baseN+=1
   if M not in (2,3,4,6,7,8,10,11,12):
    # Independent float32 native corner multiset uses archive and local source pivots, not ownership ledger.
    pts=tuple(sorted(struct.pack('<5f',vv[i][0]+offset[0],vv[i][1]+offset[1],-(vv[i][2]+offset[2]),uu[i][0],1-uu[i][1]) for i in ids));P[pts]+=1
rec=struct.Struct('<8B15f');file=(R/'native/Sprinter.meshz').read_bytes();raw=zlib.decompress(file[20:]);assert zlib.crc32(raw)==struct.unpack_from('<I',file,16)[0];nativeC=collections.Counter()
for r in rec.iter_unpack(raw):nativeC[tuple(sorted(struct.pack('<5f',*r[i:i+5]) for i in (8,13,18)))]+=1
assert nativeC==P and len(raw)//68==sum(P.values())
obs=sorted((o for o in s.objects if 'source_primitive' in o),key=lambda o:o.name); tris={};rotchecks=[];display=collections.Counter()
for o in obs:
 me=o.data;k=o['source_primitive'];act=o['display_surface'];vertices=[];me.calc_loop_triangles();trans=VEC(joints['Door_L' if k//10==13 else 'Door_R']) if k//10 in (13,14) else (0,0,0);err=max((o.matrix_world@v.co-(v.co+Vector(trans))).length for v in me.vertices);assert err<5e-7,(k,o.name,err)
 for t in me.loop_triangles:
  pos=[me.vertices[i].co for i in t.vertices];uvs=[me.uv_layers.active.data[i].uv for i in t.loops];B[k,tuple(sorted(snap((*v,*u)) for v,u in zip(pos,uvs)))]+=1
  missing+=not me.materials[t.material_index];mats.add(me.materials[t.material_index].name);deg+=(pos[1]-pos[0]).cross(pos[2]-pos[0]).length<1e-12;uvdeg+=abs((uvs[1].x-uvs[0].x)*(uvs[2].y-uvs[0].y)-(uvs[1].y-uvs[0].y)*(uvs[2].x-uvs[0].x))<1e-12
 if act:
  tris[o.name]=([tuple(o.matrix_world@v.co) for v in me.vertices],[tuple(p.vertices) for p in me.polygons]);display[o['shade_role']]+=len(me.polygons);bounds.extend(tris[o.name][0])
assert E==B,(sum((E-B).values()),sum((B-E).values()));assert not missing
for im in bpy.data.images:
 if im.source!='FILE' or not im.users:continue
 fn=pathlib.Path(im.filepath).name;matches=[n for n in Z.namelist() if n.endswith('/'+fn)];assert len(matches)==1 and im.packed_file and bytes(im.packed_file.data)==Z.read(matches[0]);image_info[fn]=hashlib.sha256(im.packed_file.data).hexdigest()
# Source-owned poses vs explicit rigid matrix for every vertex (including stationary/hidden originals).
for coll in bpy.data.collections:
 if coll.name.startswith("02 |"):coll.hide_viewport=False
bpy.context.view_layer.update()
baselines={o.name:[o.matrix_world@v.co for v in o.data.vertices] for o in obs}
for p in [o for o in s.objects if o.type=='EMPTY' and 'pivot_source' in o]:
 door=p.name.startswith('Door.');ang=(-40 if p.name=='Door.Left' else 40) if door else 37;idx=2 if door else 1;p.rotation_euler[idx]=math.radians(ang);bpy.context.view_layer.update();ref=Matrix.Translation(p.location)@Matrix.Rotation(math.radians(ang),4,'Z' if door else 'Y')@Matrix.Translation(-p.location);e=u=0;moved=0
 for o in obs:
  own=o.parent==p
  for a,v in zip(baselines[o.name],o.data.vertices):
   b=o.matrix_world@v.co
   if own:e=max(e,(b-ref@a).length);moved+=(b-a).length>1e-6
   else:u=max(u,(b-a).length)
 p.rotation_euler[idx]=0;bpy.context.view_layer.update();ret=max((o.matrix_world@v.co-a).length for o in obs for a,v in zip(baselines[o.name],o.data.vertices));assert e<1.2e-6 and u==ret==0 and moved>200,(p.name,e,u,ret,moved);rotchecks.append(dict(owner=p.name,angle=ang,vertices_moved=moved,max_rigid_error_m=e,max_other_motion_m=u,max_return_m=ret))
# Raw source triangles only. Remove each individual triangle pair already crossing at rest; don't subtract scalar counts.
def gather(objects):
 vs=[];fs=[]
 for o in objects:
  vv,tt=tris[o.name];n=len(vs);vs.extend(vv);fs.extend(tuple(i+n for i in t) for t in tt)
 return vs,fs
sweep={}
for left in (True,False):
 name='Door.Left' if left else 'Door.Right';door=s.objects[name];moving=[o for o in obs if o['display_surface'] and o.parent==door];fixed=[o for o in obs if o['display_surface'] and o.parent!=door];mv,mf=gather(moving);sv,sf=gather(fixed);SV=BVHTree.FromPolygons(sv,sf,all_triangles=True);mc=dict();base=set(BVHTree.FromPolygons(mv,mf,all_triangles=True).overlap(SV))
 for angle in [0.5,1,2,4,7,10,15,20,25,30,35,40,45,50,55,60]:
  T=Matrix.Translation(door.location)@Matrix.Rotation(math.radians(angle*(-1 if left else 1)),4,'Z')@Matrix.Translation(-door.location);vs=[T@Vector(v) for v in mv];allp=set(BVHTree.FromPolygons(vs,mf,all_triangles=True).overlap(SV));mc[angle]=len(allp-base)
 sweep[name]=dict(source_pivot=list(door.location),triangles_moving=len(mf),triangles_other=len(sf),baseline_pair_count=len(base),new_pair_counts=mc,clearance='NOT ADMITTED. Discrete conservative triangle-pair overlap; no full swept mesh or measured hardware.')
A=dict(sha256=hashlib.sha256((R/'C0579-Sprinter-W07.blend').read_bytes()).hexdigest(),exact_original_local_XYZ_UV_faces=baseN,quantum=1e-5,exact_native_source_float32_faces=len(raw)//68,archive_primitives=sum(len(m['primitives']) for m in G['meshes']),component_count=len(obs),active_components=len(tris),hidden_source_components=len(obs)-len(tris),selected_geometry_sha256=hashlib.sha256(repr(sorted(B.items())).encode()).hexdigest(),active_roles=dict(display),all_source_materials_used=sorted(mats),invalid_material_triangles=missing,zero_area_triangles=deg,collapsed_uv_triangles=uvdeg,packed_original_image_hashes=image_info,poses=rotchecks,door_sweep=sweep,dimensions_blender_xyz_m=[max(p[i] for p in bounds)-min(p[i] for p in bounds) for i in range(3)],localised_optical_interfaces=sum('depth_m' in o for o in s.objects))
(R/'QA/fresh-reopen.json').write_text(json.dumps(A,indent=2));print(json.dumps(A,indent=2))
