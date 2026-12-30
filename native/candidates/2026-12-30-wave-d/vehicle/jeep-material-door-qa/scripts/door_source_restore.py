# Imported in build.py immediately after GLTF import; mesh objects have identity transforms.
# Blender's stock importer culls four coincident faces on the two door skins. Preserve source
# multiplicity by rebuilding just the two named donor components with independent triangle corners.
sys.path.insert(0,str(R/'scripts'))
from parts import load
source_doc,groups=load()
gr=next(q for q in groups if q[0]==12 and q[1]==0)
attrs,faces=gr[5:7]
for entry in own:
 if entry['role']!='Door.LowerSkin':continue
 obj=bpy.data.objects[entry['name']];old=obj.data; xyz=[]; uvs=[];ns=[];idx=[]
 for j in entry['source_indices']:
  f=faces[j];ids=[]
  for i in f:
   x,y,z=attrs['POSITION'][i]; nx,ny,nz=attrs['NORMAL'][i];u,v=attrs['TEXCOORD_0'][i]
   ids.append(len(xyz));xyz.append((x,-z,y));uvs.append((u,1-v));ns.append((nx,-nz,ny))
  idx.append(tuple(ids))
 me=bpy.data.meshes.new(entry['name']+'_indexed_receipt');me.from_pydata(xyz,[],idx);me.update();u=me.uv_layers.new(name='UVMap')
 for loop in me.loops:u.data[loop.index].uv=uvs[loop.vertex_index]
 for p in me.polygons:p.use_smooth=True
 me.normals_split_custom_set_from_vertices(ns)
 for m in old.materials:me.materials.append(m)
 obj.data=me;bpy.data.meshes.remove(old)
