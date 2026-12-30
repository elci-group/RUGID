import bpy,math,json,bmesh
from pathlib import Path
from mathutils import Vector as V
from mathutils.bvhtree import BVHTree
P=Path(__file__).parent;bpy.ops.wm.open_mainfile(filepath=str(P/'TEEF-H03-Leon-Collar-Fit.blend'))
rig=bpy.data.objects['Runtime Rig · 43 exact transforms']
def tree(obj):return BVHTree.FromPolygons([v.co for v in obj.data.vertices],[p.vertices[:] for p in obj.data.polygons],all_triangles=True)
def rad(B,z,a):
 d=V((math.sin(a),-math.cos(a),0));c=V((0,-.035,z));p,n,i,t=B.ray_cast(c+d*.23,-d,.23)
 if p is None:raise RuntimeError('neck ray missing')
 return .23-t
rows=7;receipt=[]
for l in [0,1]:
 N=128 if l==0 else 80
 obs=[o for o in bpy.data.objects if o.type=='MESH' and o.get('lod')==l]
 skin=next(x for x in obs if x.get('semantic_role')=='skin');jersey=next(x for x in obs if x.get('semantic_role')=='underlayer');binding=next(x for x in obs if 'ribbed binding' in x.name)
 S=tree(skin);U=tree(jersey);m=binding.data.materials[0];print('role',m.name,m.diffuse_color[:])
 # Sewn narrow line, measured against actual skin cross section. Vary elevations only slightly to follow
 # original neckline and minimise front chin coverage. Inner face radial clearance >=3 mm proxy.
 coords=[];layers=[]
 for layer in (0,1):
  for j in range(rows):
   row=[]
   for i in range(N):
    a=i*math.tau/N;top=1.5275+.0015*math.cos(2*a)
    z=top-.0140*(1-j/(rows-1));d=V((math.sin(a),-math.cos(a),0))
    # Neighbour maxima avoid triangle chords cutting below surface along uneven source sections.
    rr=max(rad(S,z,a+da) for da in (-.008,0,.008))
    clear=.0052+(layer==1)*.0017
    # Smooth subtler lip at very top, bottom remains tapered into existing garment.
    r=rr+clear
    if j==0 and layer==0:
     # Base remains separated from skin; it may intentionally bond to existing shirt.
     r=rr+.0049
    row.append(len(coords));coords.append((r*d.x,-.035+r*d.y,z))
   layers.append(row)
 faces=[];uv=[]
 # Tube wall faces. Metric UV scale from authored physical circumference; source mapping neutral here
 # because existing binding has no source-colour image. Existing garment UVs untouched.
 for layer in (0,1):
  off=layer*rows
  for j in range(rows-1):
   for i in range(N):
    k=(i+1)%N;f=[layers[off+j][i],layers[off+j][k],layers[off+j+1][k],layers[off+j+1][i]]
    if layer==0:f=f[::-1]
    faces.append(f);uv.append([(i/N*.43,j/(rows-1)*.014),((i+1)/N*.43,j/(rows-1)*.014),((i+1)/N*.43,(j+1)/(rows-1)*.014),(i/N*.43,(j+1)/(rows-1)*.014)][::(-1 if layer==0 else 1)])
 for j in [0,rows-1]:
  for i in range(N):
   k=(i+1)%N;f=[layers[j][i],layers[j][k],layers[rows+j][k],layers[rows+j][i]]
   if j==rows-1:f=f[::-1]
   faces.append(f);uv.append([(i/N*.43,0),((i+1)/N*.43,0),((i+1)/N*.43,.0017),(i/N*.43,.0017)][::(-1 if j==rows-1 else 1)])
 me=bpy.data.meshes.new(f'H03 authored continuous binding LOD{l}');me.from_pydata(coords,[],faces);me.update()
 ob=bpy.data.objects.new(me.name,me);binding.users_collection[0].objects.link(ob);ob.data.materials.append(m)
 for key in ['lod','semantic_role']:ob[key]=binding[key]
 ob['authored_fit']='Separate continuous narrow seam band; no source face ID claimed. Closed measured cross-section shell; no original vertices changed.'
 for name in ('SourceAlbedo','TexMatUV'):
  u=me.uv_layers.new(name=name)
  for p,xy in zip(me.polygons,uv):
   p.use_smooth=True
   for k,ix in enumerate(p.loop_indices):u.data[ix].uv=xy[k]
 bm=bmesh.new();bm.from_mesh(me);bmesh.ops.recalc_face_normals(bm,faces=bm.faces[:]);assert all(e.is_manifold and e.is_contiguous for e in bm.edges);bm.to_mesh(me);bm.free();me.update()
 # Use current source skin torso weights: neutral head is root-owned. All measured collar vertices
 # use existing shared torso/root transform; no newly introduced neck movement.
 from mathutils.kdtree import KDTree
 kd=KDTree(len(skin.data.vertices))
 for v in skin.data.vertices:kd.insert(v.co,v.index)
 kd.balance()
 for vg in skin.vertex_groups:ob.vertex_groups.new(name=vg.name)
 for v in ob.data.vertices:
  ob.vertex_groups['root'].add([v.index],1.0,'REPLACE')
 mod=ob.modifiers.new('Runtime exact rig','ARMATURE');mod.object=rig
 # Inherit visibility state/parent transformation where original objects are world-coordinate identity.
 ob.hide_render=binding.hide_render;ob.hide_viewport=binding.hide_viewport
 me.calc_loop_triangles();bt=BVHTree.FromPolygons([v.co for v in me.vertices],[t.vertices[:] for t in me.loop_triangles],all_triangles=True)
 receipt.append({'lod':l,'mesh':ob.name,'vertices':len(me.vertices),'triangles':len(me.loop_triangles),'skin_overlap':len(S.overlap(bt)),'garment_join_overlap':len(U.overlap(bt)),'top_range_m':[1.526,1.529],'nominal_vertical_height_m':.014})
 print(receipt[-1])
(P/'band-fit.json').write_text(json.dumps(receipt,indent=1));bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(P/'TEEF-H03-Leon-Collar-Band.blend'),compress=True)
