"""Apply source-verified ownership correction to exact Wave05 Blender master; preserve all original source corner data."""
import os,sys,pathlib,json,collections,hashlib,math,itertools
import bpy,bmesh
from mathutils import Matrix,Vector
R=pathlib.Path(__file__).resolve().parent;sys.path.insert(0,str(R))
from topology import *
src=pathlib.Path(os.getenv('WAVE05_DIR',str(SRC)));out=pathlib.Path(os.getenv('WAVE06_DIR',str(R)));opt=os.getenv('WAVE06_HINGE_JSON')
base=pathlib.Path(bpy.data.filepath);assert base.is_file() and digest(base)==BASE
d,a,faces,q=load(src/'source/ThreeMojo-Wrangler.zip',src/'QA/ownership.json')
scene=bpy.context.scene
fixed=q['Body.CoatedShell__12.0fixed'];new_fixed=set(fixed);moved={};geos={};receipt={};parts={};capture={}
for side in 'LR':
 n='Door.LowerSkin__12.0'+side;old=q[n];ids,geo,r=solve(a,faces,old,fixed);new_fixed-=ids;parts[n]=ids;moved[side]=r;geos[side]=geo
parts['Body.CoatedShell__12.0fixed']=new_fixed
assert len(new_fixed)==184 and sum(len(ids) for ids in parts.values())==376
# Restore exact raw corners to the three affected pieces. Each triangle is kept as an independent
# mesh face, including source duplicates; no lossy Blender importer merge.
def rawmesh(o,indices):
 orig=o.data;mat=orig.materials[0];xyz=[];uvs=[];norms=[];tris=[]
 for j in sorted(indices):
  ids=[]
  for i in faces[j]:
   x,y,z=a['POSITION'][i];nx,ny,nz=a['NORMAL'][i];u,v=a['TEXCOORD_0'][i]
   ids.append(len(xyz));xyz.append((x,-z,y));uvs.append((u,1-v));norms.append((nx,-nz,ny))
  tris.append(tuple(ids))
 m=bpy.data.meshes.new(o.name+'_wave06_source_corners');m.from_pydata(xyz,[],tris);m.update();u=m.uv_layers.new(name='UVMap')
 for l in m.loops:u.data[l.index].uv=uvs[l.vertex_index]
 for p in m.polygons:p.use_smooth=True
 m.normals_split_custom_set_from_vertices(norms);m.materials.append(mat)
 assert len(m.polygons)==len(indices);o.data=m;o['source_face_count']=len(indices);o['source_primitive']=12
 o['wave06_exact_source_faces']=list(sorted(indices))
 bpy.data.meshes.remove(orig)
for name,ids in parts.items():
 o=bpy.data.objects[name];rawmesh(o,ids)
 o['wave06_ownership']='Closed exact-source door ownership' if 'LowerSkin' in o.name else 'Fixed source body and A-pillar, excluding completed mobile door shell'
# Independent welded, solid collision shells retain one representative face per coincident
# geometric source group. The render shell retains both original duplicates and source UV.
coll=bpy.data.collections.new('04 | exact donor lower door colliders · wire QA only');scene.collection.children.link(coll)
for side in 'LR':
 door=bpy.data.objects['Door.F'+side];geo=geos[side];ids=parts['Door.LowerSkin__12.0'+side]
 by=collections.defaultdict(list)
 for j in sorted(ids):by[key(j,a,faces)].append(j)
 verts=[];index={};tris=[];source_map=[]
 for geo_key in sorted(geo):
  j=by[geo_key][0];tri=[]
  for i in faces[j]:
   p=tuple(round(v,5) for v in a['POSITION'][i])
   if p not in index:
    xyz=a['POSITION'][i];index[p]=len(verts);verts.append((xyz[0],-xyz[2],xyz[1]))
   tri.append(index[p])
  tris.append(tuple(tri));source_map.append(by[geo_key])
 mesh=bpy.data.meshes.new('Door.Collider.Welded.'+side);mesh.from_pydata(verts,[],tris);mesh.update()
 bm=bmesh.new();bm.from_mesh(mesh);bmesh.ops.recalc_face_normals(bm,faces=bm.faces[:]);vol=bm.calc_volume(signed=True)
 if vol<0:bmesh.ops.reverse_faces(bm,faces=bm.faces[:]);vol=bm.calc_volume(signed=True)
 # Connectivity/manifold/orientation validation.
 assert len(bm.verts)==48 and len(bm.edges)==138 and len(bm.faces)==92
 assert all(e.is_manifold and e.is_contiguous for e in bm.edges) and vol>0
 assert all(f.calc_area()>1e-12 for f in bm.faces)
 bm.to_mesh(mesh);bm.free();mesh.update()
 o=bpy.data.objects.new('Door.Collider.Welded.'+side,mesh);coll.objects.link(o);o.parent=door;o.matrix_parent_inverse=door.matrix_basis.inverted();o.display_type='WIRE';o.hide_render=True;o.hide_set(True)
 o['source_only']=True;o['sim_role']='welded lower door collision candidate; excludes window, hinges, trim; not installed in native collision engine';o['ownership']=door.name
 receipt[side]=dict(collider_name=o.name,door_name=door.name,vertices_blender_world_m=verts,triangles=[list(p.vertices) for p in mesh.polygons],source_triangle_ids_per_canonical_face=source_map,volume_m3=vol,unique_vertices=48,manifold_edges=138,triangles_count=92)
# Optional calibrated axis revision selected after source-only corrected geometry audit.
if opt:
 cfg=json.loads(pathlib.Path(opt).read_text())
 for side,xyz in sorted(cfg.items()):
  p=bpy.data.objects['Door.F'+side];assert p.type=='EMPTY'
  # Re-anchor unchanged child closed pose, including internal optical interfaces and new collider.
  bpy.context.view_layer.update();world={o.name:o.matrix_world.copy() for o in p.children};p.location=xyz;bpy.context.view_layer.update()
  for n,w in world.items():
   o=bpy.data.objects[n];o.matrix_world=w
  bpy.context.view_layer.update()
  for n,w in world.items():
   assert max(abs(a-b) for vr,ws in zip(w,bpy.data.objects[n].matrix_world) for a,b in zip(vr,ws))<1e-6
  p['pivot_source']='Wave06 bounded fit to donor hinge hardware, no actual manufacturer hinge axis measurement'
  p['wave06_preview_fit']=True
receipt_out=dict(base_sha256=BASE,source_zip_sha256=ARCH,moved_faces=moved,remaining_body_faces=sorted(new_fixed),colliders=receipt,hinge_fit=cfg if opt else None)
(out/'ownership-closure.json').write_text(json.dumps(receipt_out,indent=2))
scene['wave06']='Source topology completion: 28 transferred original primitive12 faces, two separate welded source-only closed lower-door colliders, render source corners unchanged. Door operation still gated.'
bpy.context.preferences.filepaths.save_version=0;out.mkdir(exist_ok=True);bpy.ops.wm.save_as_mainfile(filepath=str(out/'C0389-Jeep-Wrangler-Wave06.blend'),compress=True);print('PASS 28 exact source faces transferred, 2 manifold source-owned lower door colliders; original master not edited.')
