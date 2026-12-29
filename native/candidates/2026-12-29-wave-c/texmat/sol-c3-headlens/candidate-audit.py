import bpy, numpy as np, hashlib,json,re,zlib,struct
from pathlib import Path
from mathutils import Vector
from collections import Counter
D=Path('/tmp/sol-mustang');src=D/'Mustang/Ford-Mustang-1966.blend'
assert hashlib.sha256(src.read_bytes()).hexdigest()=='55e0e2979c9acc3149474d6c63e291fa1f4eaa8101297fb300b5592a89f1e4e3'
bpy.ops.wm.open_mainfile(filepath=str(src));s=bpy.context.scene;s.frame_set(s.frame_start);deps=bpy.context.evaluated_depsgraph_get()
candidates=[]
for o in s.objects:
 if o.type!='MESH' or o.hide_render or re.search(r'Backdrop|Studio|Ground|Floor|Cyclorama|Plane',o.name,re.I):continue
 e=o.evaluated_get(deps);m=e.to_mesh();m.calc_loop_triangles();verts=[o.matrix_world@v.co for v in m.vertices]
 if not verts:continue
 if max(max(abs(q.x),abs(q.y),abs(q.z)) for q in verts)>25:e.to_mesh_clear();continue
 candidates.append((o,e,m,verts))
pts=np.array([p for _,_,_,v in candidates for p in v]);mins=np.min(pts,axis=0);maxs=np.max(pts,axis=0);dims=maxs-mins;axis=0 if dims[0]>=dims[1] else 1;sign=1 if axis==0 else -1;cx=(mins[axis]+maxs[axis])*.5;cy=(mins[1-axis]+maxs[1-axis])*.5;floor=mins[2]
def conv(p):return ((p[axis]-cx)*sign,p.z-floor,(p[1-axis]-cy)*sign*(1 if axis==0 else -1))
rec=[];labels=[];uvs=[];objects=[]
for o,e,m,verts in candidates:
 for tri in m.loop_triangles:
  vs=[conv(verts[i]) for i in tri.vertices];p0,p1,p2=map(Vector,vs)
  if (p1-p0).cross(p2-p0).length<1e-10:continue
  mat=m.materials[tri.material_index] if len(m.materials)>tri.material_index else None
  if not mat:continue
  rec.append(vs);labels.append(mat.name);objects.append(o.name)
  uv=m.uv_layers.active;uvs.append([tuple(uv.data[k].uv) for k in tri.loops] if uv else [(0,0),(1,0),(0,1)])
 e.to_mesh_clear()
blob=(D/'Mustang.meshz').read_bytes();_,n,size,crc=struct.unpack_from('<8sIII',blob);raw=zlib.decompress(blob[20:]);assert len(raw)==68*n and zlib.crc32(raw)==crc==719715788 and len(rec)==n==16927
geom=np.ndarray((n,3,3),dtype='<f4',buffer=raw,offset=8,strides=(68,20,4));rec=np.array(rec,dtype='<f4');err=min(float(np.max(np.abs(rec*np.array([1,1,z],dtype=np.float32)-geom)))for z in (1,-1));assert err<=1e-6
native_uv=np.ndarray((n,3,2),dtype='<f4',buffer=raw,offset=20,strides=(68,20,4));assert np.array_equal(native_uv,np.array(uvs,dtype='<f4'))
front=np.array([i for i in range(n) if (16187<=i<16203 or 16235<=i<16347 or 16395<=i<16419)]);assert len(front)==152 and len(set(labels[i] for i in front))==1
roles=np.ndarray((n,8),'u1',raw,0,(68,1))
assert all(roles[i,0]==86 and roles[i,4]==0 and roles[i,5] in (2,3) for i in front),[(i,roles[i].tolist()) for i in front[:3]]
back=np.array([i for i in range(16419,n) if roles[i,5] in (2,3)]);assert len(back)==296
rear=np.array([i for i in range(16419) if "Optic atlas" in labels[i] and i not in set(front)]);print(Counter(labels[i] for i in rear),len(rear));assert len(rear)==260
rearback=np.array([i for i in range(16419,n) if i not in set(back)]);assert len(rearback)==212
np.savez('/tmp/sol-wave03-agent-vehicle/records.npz',labels=labels,objects=objects,roles=roles,geom=geom,uv=native_uv)
from itertools import groupby
def chunks(indices):
 return [(min(gg),max(gg)+1) for _,g in groupby(enumerate(indices),lambda ik:ik[1]-ik[0]) if(gg:=[i for _,i in g])]
for ids in [rear,rearback]:
 for key,g in groupby(sorted(ids,key=lambda i:(labels[i],roles[i,5],objects[i])),key=lambda i:(labels[i],int(roles[i,5]),objects[i])):
  g=list(g);print(key,len(g),chunks(g),geom[g].reshape(-1,3).min(0),geom[g].reshape(-1,3).max(0), Counter(map(tuple,roles[g,1:4])))
for x in [i for i in s.objects if i.type=='MESH']:
 for mat in x.data.materials:
  if mat and ('Optic atlas' in mat.name or 'Lamp colour' in mat.name):
   print(x.name,mat.name,[(n.type,n.label,n.image.name if n.type=='TEX_IMAGE' and n.image else '') for n in mat.node_tree.nodes])
