import bpy,os,sys,math
from mathutils import Vector
from pathlib import Path
D=Path(__file__).resolve().parent;F=D/'TEEF-DAF-LF-Caged-Tipper.blend';bpy.ops.wm.open_mainfile(filepath=str(F))
# Convert full seal backplates into rings, leaving cab glass optically open in the editable master.
for o in list(bpy.data.objects):
 if not(o.name.startswith('Side window rubber surround')or o.name.startswith('Windscreen EPDM perimeter')):continue
 m=o.data; loops=[list(v.co)for v in m.vertices];N=len(loops)//2; vs=[]
 for ring in [loops[:N],loops[N:]]:
  cen=sum((Vector(v)for v in ring),Vector())/N
  for shrink in [1,.91]:
   for v in ring:vs.append(cen+(Vector(v)-cen)*shrink)
 faces=[]
 for i in range(N):
  j=(i+1)%N
  for a,b in [(0,1),(2,0),(1,3),(3,2)]:faces.append((a*N+i,a*N+j,b*N+j,b*N+i))
 m.clear_geometry();m.from_pydata(vs,[],faces);m.update()
for o in bpy.context.scene.objects:
 if o.type!='MESH':continue
 m=o.data;uv=m.uv_layers.new(name='Metric manufacturing coordinates')
 for q in m.polygons:
  n=q.normal;ax=max(range(3),key=lambda i:abs(n[i]));idx=[i for i in range(3)if i!=ax]
  for j in q.loop_indices:
   p=m.vertices[m.loops[j].vertex_index].co;uv.data[j].uv=(p[idx[0]],p[idx[1]])
# Remove stand-in backing from the translucent lower door view using actual cutout modifier.
for o in list(bpy.data.objects):
 if not o.name.startswith('Lower side visibility glass'):continue
 s=1 if o.data.vertices[0].co.x>0 else -1
 base=next(q for q in bpy.data.objects if q.name.startswith('Lower door and wheel aperture') and q.data.vertices[0].co.x*s>0)
 pts=[v.co.copy()for v in o.data.vertices];N=len(pts)//2;vs=[(x,v.y,v.z)for x in [.90*s,1.10*s] for v in pts[:N]];me=bpy.data.meshes.new('Vision aperture trim');me.from_pydata(vs,[],[tuple(range(N-1,-1,-1)),tuple(range(N,2*N))]+[(i,(i+1)%N,(i+1)%N+N,i+N)for i in range(N)]);me.update()
 # baked panel cut. Correct normals before boolean.
 import bmesh
 bm=bmesh.new();bm.from_mesh(me);bmesh.ops.recalc_face_normals(bm,faces=bm.faces);bm.to_mesh(me);bm.free()
 cut=bpy.data.objects.new('Temporary exact aperture',me);bpy.context.scene.collection.objects.link(cut)
 mod=base.modifiers.new('Lower vision opening','BOOLEAN');mod.object=cut;mod.operation='DIFFERENCE';mod.solver='EXACT'
 bpy.context.view_layer.objects.active=base;bpy.ops.object.modifier_apply(modifier=mod.name);bpy.data.objects.remove(cut,do_unlink=True)
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(F),compress=True)
