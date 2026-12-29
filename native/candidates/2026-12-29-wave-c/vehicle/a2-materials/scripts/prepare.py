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
 x,y,z=mid;s='L' if z<0 else 'R';ax='F' if x>0 else 'R';f='Door.F'+s;r='Door.R'+s;b='Body'
 if k==0:return ('Lamp.FrontReflectorHardware' if g in (0,11,12,13,14,15,16,17) else 'Grille.Rib'),b
 if k==1:return 'Lamp.FrontReflector.'+s,b
 if k==2:return 'Lamp.FrontPolycarbonateCover.'+s,b
 if k==3:return 'Lamp.RearOptics.'+s,b
 if k==4:
  if g in (11,12):return 'Door.RearOuterPanel',r
  if g in (17,18):return 'Door.FrontOuterPanel',f
  if g in (6,9):return 'Door.FrontHandle',f
  if g in (7,8):return 'Door.RearHandle',r
  if g in (20,21):return 'Mirror.Housing',f
  return ('Bonnet' if g==10 else 'FrontFender' if g in (15,16) else 'Body.PaintedPanel'),b
 if k in (5,6):return 'Exterior.BrightTrim',b
 if k in (7,12):
  if k==7 and g in (0,3):return 'Glass.FrontDoor',f
  if k==7 and g in (1,2):return 'Glass.RearDoor',r
  return ('Glass.Windscreen.Laminated' if k==7 and g==6 else 'Glass.UpperRear' if k==12 and g==1 else 'Glass.LowerRear' if k==12 else 'Glass.FixedQuarter'),b
 if k==8:
  if g in (0,5):return 'Door.RearSeal',r
  if g in (1,8):return 'Door.FrontSeal',f
  return 'Window.FixedSeal',b
 if k==9:
  if g in (3,4):return 'Door.FrontCard',f
  if g in (7,9):return 'Door.RearCard',r
  return ({0:'Cabin.RearBench',1:'Cabin.FrontSeat.R',2:'Cabin.SteeringWheel',5:'Cabin.Rearview',6:'Cabin.MirrorStem',8:'Bonnet.Inner',10:'Tailgate.Inner',11:'Chassis.Sill.L',12:'Chassis.Sill.R',13:'Cabin.FrontSeat.L',14:'Cabin.FloorDash'}.get(g,'Interior.Fixed')),b
 if k==10:return 'Mirror.Reflector',f
 if k==11:return 'Exterior.AuthoredSmallCloth',b
 if k==13:return 'RegistrationPlate',b
 if k==14:return 'Wiper',b
 if k in (15,16):return ('WheelCover' if k==15 else 'Tyre'),'Wheel.'+ax+s
 raise ValueError(k)
for k,g,tri,lo,hi,a,fs,mi in raw:
 mid=[(a+b)*.5 for a,b in zip(lo,hi)];r,o=par(k,g,mid);emit(k,str(g),tri,lo,hi,a,fs,mi,r,o)
out=dict(asset=d['asset'],scene=0,scenes=[dict(nodes=list(range(len(nodes))))],nodes=nodes,materials=d['materials'],meshes=meshes,buffers=[dict(uri='split.bin',byteLength=len(buffer))],bufferViews=views,accessors=access,images=d['images'],textures=d['textures'],samplers=d['samplers'])
(ROOT/'work/split.bin').write_bytes(buffer);(ROOT/'work/split.gltf').write_text(json.dumps(out,separators=(',',':')));(ROOT/'QA/ownership.json').write_text(json.dumps(manifest,separators=(',',':')))
print('components',len(manifest),'triangles',sum(m['tri_count'] for m in manifest),'ownership',collections.Counter(m['owner'] for m in manifest))
