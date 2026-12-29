import bpy,sys,struct,zlib,math,hashlib,json,os,re,numpy as np
from pathlib import Path
from mathutils import Vector
D=Path('/tmp/picc-cycle'); OUT=Path('/tmp/terra-wheel-0400')
models=[
('Leon','/tmp/car1000-hatch/release/Leon.blend'),('Micra','/tmp/car1000-hatch/release/Nissan_Micra.blend'),('Prius','/tmp/car1000-saloons/prius/Toyota-Prius.blend'),('BMW','/tmp/car1000-saloons/tourer/BMW-2-Series-Gran-Tourer.blend'),('TT','/tmp/car1000-performance/TT/Audi-TT.blend'),('Mustang','/tmp/car1000-performance/Mustang/Ford-Mustang-1966.blend'),('Etron','/tmp/car1000-suvs/Audi.blend'),('Patrol','/tmp/car1000-suvs/Nissan.blend'),('Beetle','/tmp/car1000-classics/Volkswagen-Beetle.blend'),('Microlino','/tmp/car1000-classics/Micro-Microlino.blend'),('Tesla','/tmp/teef-cad-tesla-1551/Tesla-Model3-Source-Mechanical-Candidate.blend'),('TX',str(D/'input/TX.blend')),('TX4',str(D/'input/TX4.blend')),('LimeGen4',str(D/'input/Lime-bike-Gen4.blend')),('Lime20',str(D/'input/LimeBike-20inch.blend')),('LimeScooter',str(D/'input/Lime-scooter-Gen4.blend'))]
def icolor(v):
 v=max(0.,min(float(v),1.));return int(round(255*(12.92*v if v<=.0031308 else 1.055*v**(1/2.4)-.055)))
def lookup(m):
 nm=(m.name+' '+str(m.get('texmat_role',''))+' '+str(m.get('texmat_id',''))).lower()
 # bank ids 78..90 use appended native pages. Candidate role mapping, not authenticated optical fit.
 role=78
 if any(x in nm for x in ['glass','windows','glaz']):role=79
 elif any(x in nm for x in ['rubber','tyre','tire']):role=80
 elif any(x in nm for x in ['wheel','rim','alloy','metal','chrome','steel']):role=82
 elif any(x in nm for x in ['light','lamp','optic','faros']):role=86
 elif any(x in nm for x in ['plastic','black','grill','trim']):role=81
 elif any(x in nm for x in ['seat','cloth','fabric','interior']):role=85
 base=tuple(m.diffuse_color[:3]);tex=None
 if m.use_nodes:
  pp=next((n for n in m.node_tree.nodes if n.type=='BSDF_PRINCIPLED'),None)
  if pp:
   base=tuple(pp.inputs['Base Color'].default_value[:3])
   if pp.inputs['Base Color'].is_linked:
    n=pp.inputs['Base Color'].links[0].from_node
    if n.type=='TEX_IMAGE' and n.image and n.image.size[0]>0:
     img=n.image
     p=np.empty(len(img.pixels),dtype=np.float32);img.pixels.foreach_get(p);tex=p.reshape(img.size[1],img.size[0],4)
   # Named lamp material is not always an emissive lamp: infer only known source cluster roles.
 return nm,role,base,tex
def run(name,src):
 bpy.ops.wm.open_mainfile(filepath=src);s=bpy.context.scene;s.frame_set(s.frame_start);deps=bpy.context.evaluated_depsgraph_get()
 candidates=[]
 for o in s.objects:
  if o.type!='MESH' or o.hide_render or re.search(r'Backdrop|Studio|Ground|Floor|Cyclorama|Plane',o.name,re.I):continue
  e=o.evaluated_get(deps);m=e.to_mesh();m.calc_loop_triangles();verts=[o.matrix_world@v.co for v in m.vertices]
  if not verts:continue
  if max(abs(q.x)for q in verts)>25 or max(abs(q.y)for q in verts)>25 or max(abs(q.z)for q in verts)>25:e.to_mesh_clear();continue
  candidates.append((o,e,m,verts))
 pts=[p for _,_,_,v in candidates for p in v];mins=np.min(pts,axis=0);maxs=np.max(pts,axis=0);dims=maxs-mins
 # Most recent CARLA models +X forward, +Z up. Authored cab and Lime geometry inspection below.
 axis=0 if dims[0]>=dims[1] else 1
 print(name,'bounds',mins,maxs,'axis',axis,flush=True)
 # Front source orientation set from documented asset axes for cars; cabs and Lime use source Y sign checked separately.
 sign=1
 # coordinate convention source+X nose or source-Y nose for Y longitudinal; actual inspection of wheel/head anchors below
 if axis==1:sign=-1
 cx=(mins[axis]+maxs[axis])*.5;cy=(mins[1-axis]+maxs[1-axis])*.5;floor=mins[2]
 def conv(p):return ((p[axis]-cx)*sign,p.z-floor,(p[1-axis]-cy)*sign*(1 if axis==0 else -1))
 rec=[];roles={};cache={};owners=[]
 for o,e,m,verts in candidates:
  uv=m.uv_layers.active; start=len(rec)
  # No simplification, except exclusion of nonvehicle studio/guide meshes. wheel group tagging only from authored names/weights.
  groups=[g.name.lower() for g in o.vertex_groups];wn=[i for i,n in enumerate(groups) if 'wheel' in n and ('front' in n or 'rear' in n or 'fl' in n or 'rr' in n or 'fr' in n or 'rl' in n)]
  objectwheel=bool(re.search(r'(wheel|tyre|tire|rim)',o.name,re.I))
  for tri in m.loop_triangles:
   ids=tri.vertices;vs=[conv(verts[i]) for i in ids]
   p0,p1,p2=map(Vector,vs)
   if (p1-p0).cross(p2-p0).length<1e-10:continue
   mat=m.materials[tri.material_index] if len(m.materials)>tri.material_index else None
   if not mat:continue
   if mat.name not in cache:cache[mat.name]=lookup(mat)
   nm,role,base,tex=cache[mat.name]
   uvv=[tuple(uv.data[i].uv) for i in tri.loops] if uv else [(0,0),(1,0),(0,1)]
   col=base
   if tex is not None:
    u=sum(p[0]for p in uvv)/3;v=sum(p[1]for p in uvv)/3;col=tex[int((v%1)*tex.shape[0])%tex.shape[0],int((u%1)*tex.shape[1])%tex.shape[1],:3]
   # Opaque traffic LOD for glazing (transparent cabin not established in this renderer).
   if role==79:col=(.08,.12,.16)
   rgb=[icolor(c) for c in col]
   if role==78 and max(rgb)<25:rgb=[32,35,38]
   mean=(p0+p1+p2)/3;wheel=0
   # Assign only explicit wheel objects or vertices dominantly weighted to a wheel.
   if objectwheel or (wn and all(any(g.group in wn and g.weight>.6 for g in m.vertices[i].groups) for i in ids)):
    wheel=1 if mean.x>=0 else 2
    wheel+=0 if mean.z>=0 else 2
   lamp=0
   if role==86 and abs(mean.x)>dims[axis]*.30:
    if mean.x>0:lamp=2+(mean.z>0)
    elif rgb[0]>rgb[1]*1.5 and rgb[0]>rgb[2]*1.5:lamp=4+(mean.z>0)
   # Actual triangles and UVs; per-face sampled source albedo is an explicit traffic LOD approximation.
   rec.append((role,*rgb,wheel,lamp,0,0,*[f for k in range(3) for f in (*vs[k],*uvv[k])]))
   roles[role]=roles.get(role,0)+1
  par=o.parent.name if o.parent else ''
  tag={'Joint | front axle':1,'Joint | rear axle':2}.get(par,0)
  owners.append([o.name,par,start,len(rec)-start,tag])
  e.to_mesh_clear()
 # Wheel pivot estimated from actual tagged component bounds; proper rotation only if enough tagged tris.
 wb=[]
 for k in range(1,5):
  vs=[r[8+5*j:8+5*j+3] for r in rec if r[4]==k for j in range(3)]
  if len(vs)>10:
   v=np.array(vs);c=(v.min(0)+v.max(0))/2;rr=(v[:,1].max()-v[:,1].min())/2
   wb.append([*map(float,c),float(rr),len(vs)//3])
  else:wb.append([0.,0.,0.,0.,0])
 raw=b''.join(struct.pack('<8B15f',*r)for r in rec)
 old=(D/(name+'.meshz')).read_bytes()
 expected=zlib.decompress(old[20:]); assert len(expected)==len(raw)
 raw=bytearray(raw)
 for i in range(len(rec)):
  for j in range(3):
   o=i*68+8+j*20+8;v=struct.unpack_from('<f',raw,o)[0];struct.pack_into('<f',raw,o,-v)
 assert raw==expected, (name,next(i for i,(a,b) in enumerate(zip(raw,expected))if a!=b))
 piv=[]
 for tag,key in [(1,'Joint | front axle'),(2,'Joint | rear axle')]:
  joint=s.objects[key]; pos=conv(joint.matrix_world.translation);pos=[pos[0],pos[1],-pos[2]]
  casing=next(x for x in owners if x[4]==tag and 'crowned casing' in x[0])
  verts=[struct.unpack_from('<3f',raw,i*68+8+j*20) for i in range(casing[2],casing[2]+casing[3]) for j in range(3)]
  rad=max(math.hypot(v[0]-pos[0],v[1]-pos[1]) for v in verts)
  piv.append({'tag':tag,'centre':pos,'radius':rad,'casing':casing[0]})
 changes=[]
 old_to_new={}
 for obj,parent,first,count,tag in owners:
  for i in range(first,first+count):
   oldtag=raw[68*i+4];old_to_new[str((oldtag,tag))]=old_to_new.get(str((oldtag,tag)),0)+1
   if oldtag!=tag: raw[68*i+4]=tag
  if count:changes.append([obj,parent,first,count,tag])
 result={'name':name,'old_sha256':hashlib.sha256(old).hexdigest(),'old_raw_crc':zlib.crc32(expected),'new_raw_crc':zlib.crc32(raw),'source_sha256':hashlib.sha256(Path(src).read_bytes()).hexdigest(),'triangles':len(rec),'ranges':changes,'pivots':piv,'old_to_new':old_to_new}
 (OUT/(name+'.json')).write_text(json.dumps(result,indent=2))
 print(name,'matched raw exactly',len(raw),'old_to_new',old_to_new,'pivots',piv,flush=True)
 return {'name':name,'source':src,'source_sha256':hashlib.sha256(Path(src).read_bytes()).hexdigest(),'triangles':len(rec),'dims':dims.tolist(),'axis':axis,'forward_sign':sign,'wheel_groups':wb,'roles':roles}
for n,p in models:
 if n.startswith("Lime"):run(n,p)
