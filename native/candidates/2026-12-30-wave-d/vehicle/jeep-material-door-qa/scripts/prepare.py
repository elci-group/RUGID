from parts import *
import hashlib
d,raw=load(); entries=[];buffer=bytearray();views=[];access=[];meshes=[];nodes=[];names={};manifest=[]
def acc(rows,kind,component,compute=False):
 fmt={'VEC4':'4f','VEC3':'3f','VEC2':'2f','SCALAR':'I'}[kind]; ss=struct.Struct('<'+fmt);buffer.extend(b'\0'*(-len(buffer)%4));off=len(buffer)
 for row in rows:buffer.extend(ss.pack(*row))
 views.append(dict(buffer=0,byteOffset=off,byteLength=len(buffer)-off));a=dict(bufferView=len(views)-1,componentType=component,count=len(rows),type=kind)
 if compute:a.update(min=list(map(min,zip(*rows))),max=list(map(max,zip(*rows))))
 access.append(a);return len(access)-1
def emit(k,g,tri,lo,hi,attr,fs,mi,role,owner):
 code=f'{k:02}.{g}';name=role+'__'+code;vindices=sorted(set(i for j in tri for i in fs[j]));remap={i:n for n,i in enumerate(vindices)};attrs={key:acc([a[i] for i in vindices],{'POSITION':'VEC3','NORMAL':'VEC3','TANGENT':'VEC4','TEXCOORD_0':'VEC2','TEXCOORD_1':'VEC2'}[key],5126,key=='POSITION') for key,a in attr.items()};idx=acc([(remap[i],) for j in tri for i in fs[j]],'SCALAR',5125);meshes.append(dict(name=name,primitives=[dict(attributes=attrs,indices=idx,material=mi)]));nodes.append(dict(name=name,mesh=len(meshes)-1));manifest.append(dict(name=name,owner=owner,role=role,source_primitive=k,source_group=g,tri_count=len(tri),source_indices=tri,source_material=d['materials'][mi]['name'],bounds_gltf=[lo,hi],normals='donor'))
def par(k,g,mid):
 x,y,z=mid;s='L' if z<0 else 'R';ax='F' if x>0 else 'R';wheel='Wheel.'+ax+s;door='Door.F'+s;b='Body'
 if k==0: return ('Tyre',wheel) if g<4 else ('Spare.Tyre',b) if g==6 else ('Lamp.Marker.Backing',b)
 if k==1:return ('Rim.Cap',wheel) if g!=4 else ('Spare.Rim',b)
 if k==2: return ('Door.Handle',door) if g in (3,4) else ('Body.TexturedCladding',b)
 if k==3:return ('Mirror.Housing',door) if g in (5,6,7,8) else ('Hinge.Hardware.Fixed',b) if g in (1,2,3,4) else ('Cabin.RearViewMount',b)
 if k==4:return ('Mirror.Reflector',door) if g<2 else ('Cabin.Rearview',b)
 if k==5:return ('Glass.Windscreen.Laminated',b) if g==4 else ('Glass.FrontDoor',door) if g in (1,3) else ('Glass.Quarter',b)
 if k==6:return 'Lamp.Marker.Cover',b
 if k==7:return 'Roof.FixedSeals',b
 if k==8:return 'Lamp.Front.Reflector',b
 if k==9:return 'Lamp.Front.Bezel',b
 if k==10:return 'Exterior.Hardware',b
 if k==11:return ({0:'Cabin.RearBench',1:'Cabin.SteeringAssembly',2:'Cabin.FrontSeat.L',3:'Cabin.FrontSeat.R',4:'Cabin.FloorConsole',5:'Cabin.SteeringAssembly'}.get(g,'Cabin.Other')),b
 if k==12:return 'Body.CoatedShell',b
 if k==13:return ('Body.HardtopCanvas' if g==9 else 'Bumper.Grille.Guard'),b
 if k==14:return 'RegistrationPlate',b
 raise ValueError(k)
for k,g,tri,lo,hi,a,fs,mi in raw:
 mid=[(i+j)*.5 for i,j in zip(lo,hi)];r,o=par(k,g,mid)
 if (k,g)==(12,0):
  # Partition visible door lower sheets at their actual topology seam. Do not invent door jambs.
  sections=collections.defaultdict(list)
  for j in tri:
   vv=[a['POSITION'][i] for i in fs[j]];x,y,z=zip(*vv);sd='L' if max(z)<-.5 else 'R' if min(z)>.5 else ''
   skin=(sd and max(y)<1.066 and max(x)<.382 and min(x)<.383)
   sections[sd if skin else 'fixed'].append(j)
  for key,ts in sorted(sections.items()):
   vv=[a['POSITION'][i] for j in ts for i in fs[j]];ll=list(map(min,zip(*vv)));hh=list(map(max,zip(*vv)));emit(k,'0'+key,ts,ll,hh,a,fs,mi,'Door.LowerSkin' if key!='fixed' else r,'Door.F'+key if key!='fixed' else o)
 else:emit(k,str(g),tri,lo,hi,a,fs,mi,r,o)
out=dict(asset=d['asset'],scene=0,scenes=[dict(nodes=list(range(len(nodes))))],nodes=nodes,materials=d['materials'],meshes=meshes,buffers=[dict(uri='split.bin',byteLength=len(buffer))],bufferViews=views,accessors=access,images=d['images'],textures=d['textures'],samplers=d['samplers'])
(ROOT/'work/split.bin').write_bytes(buffer);(ROOT/'work/split.gltf').write_text(json.dumps(out,separators=(',',':')));(ROOT/'QA/ownership.json').write_text(json.dumps(manifest,separators=(',',':')))
print('components',len(manifest),'triangles',sum(m['tri_count'] for m in manifest),'ownership',collections.Counter(m['owner'] for m in manifest))
