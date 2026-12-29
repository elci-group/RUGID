import bpy,sys,struct,zlib,math,hashlib,json,os,re,numpy as np
from pathlib import Path
from mathutils import Vector
D=Path('/tmp/picc-cycle'); O=Path('/tmp/terra-commercial-0800')
models=[('Truck','/tmp/picc-cycle/input/Hackney-26t-split-RCV.blend'),('Van','/tmp/picc-cycle/input/VEH-081.blend')]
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
 rec=[];roles={};cache={};owners=[];pivots={};lampObjects=[]
 for o,e,m,verts in candidates:
  uv=m.uv_layers.active;start=len(rec);parent=o.parent.name if o.parent else ""; owner=re.fullmatch(r"Wheel spin (\d) (-?1)",parent) if name=="Truck" else re.fullmatch(r"AXLE_(\d)_([+-]1)_rolling_hub",parent);tag=0
  if owner:
   axle,side=map(int,owner.groups());assert axle in range(3 if name=="Truck" else 2);tag=1+axle*2+(side>0);p=conv(o.parent.matrix_world.translation);pivots[tag]={"tag":tag,"parent":parent,"centre":[p[0],p[1],-p[2]]}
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
  count=len(rec)-start
  if count:
   owners.append([o.name,parent,start,count,int(tag)])
   if name=="Truck" and re.search(r"Headlamp projector|Rear stack optics|Rear lamp lens",o.name):lampObjects.append({"object":o.name,"start":start,"count":count,"material_names":[m.name for m in o.data.materials],"rgb":list(rec[start][1:4]),"old_lamp":rec[start][5]})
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
 old=(D/(name+'.meshz')).read_bytes();expected=zlib.decompress(old[20:]);raw=bytearray(raw)
 for i in range(len(rec)):
  for j in range(3):
   o=i*68+8+j*20+8;v=struct.unpack_from('<f',raw,o)[0];struct.pack_into('<f',raw,o,-v)
 assert raw==expected,(name,len(raw),len(expected),next((i for i,(a,b) in enumerate(zip(raw,expected)) if a!=b),None))
 assert len(pivots)==(6 if name=="Truck" else 4)
 result={'name':name,'old_sha256':hashlib.sha256(old).hexdigest(),'old_raw_crc':zlib.crc32(expected),'source_sha256':hashlib.sha256(Path(src).read_bytes()).hexdigest(),'triangles':len(rec),'ranges':owners,'pivots':list(pivots.values()),'lampObjects':lampObjects}
 new=bytearray(expected);counts={};old_new={}
 for obj,par,start,count,tag in owners:
  for i in range(start,start+count):
   oldtag=expected[68*i+4];old_new[str((oldtag,tag))]=old_new.get(str((oldtag,tag)),0)+1;new[68*i+4]=tag
   counts[tag]=counts.get(tag,0)+1
 for q in result['pivots']:
  tag=q['tag'];c=q['centre'];vv=[struct.unpack_from('<3f',new,i*68+8+k*20)for o,par,start,count,t in owners if t==tag and re.search('tyre|tread',o,re.I) for i in range(start,start+count)for k in range(3)]
  assert vv,(name,tag)
  rad=max(math.hypot(v[0]-c[0],v[1]-c[1]) for v in vv)
  q.update({'radius':rad,'min_y':min(v[1] for v in vv),'triangles':counts[tag],'radius_vs_height':c[1]-rad})
 result.update({'counts':counts,'old_to_new':old_new,'new_raw_crc':zlib.crc32(new),'new_sha256_raw':hashlib.sha256(new).hexdigest()})
 (O/(name+'.json')).write_text(json.dumps(result,indent=2))
 print(name,'raw exact',len(raw),'counts',counts,'old_new',old_new,'pivots',result['pivots'],'lampObjects',lampObjects,flush=True)
for n,p in models:run(n,p)
