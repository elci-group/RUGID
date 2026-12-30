import collections, hashlib, json,pathlib,struct,zlib,sys
from fractions import Fraction
from PIL import Image
p=pathlib.Path(sys.argv[1]);a=pathlib.Path(sys.argv[2])
doc=json.loads((p/'work/vehicle.mercedes.sprinter.gltf').read_text());b=(p/'work/vehicle.mercedes.sprinter.bin').read_bytes()
def read(idx):
 ac=doc['accessors'][idx];v=doc['bufferViews'][ac['bufferView']];fmt={5126:'f',5125:'I',5123:'H',5121:'B'}[ac['componentType']]*{'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4}[ac['type']];stride=v.get('byteStride',struct.calcsize('<'+fmt));base=v.get('byteOffset',0)+ac.get('byteOffset',0)
 return [struct.unpack_from('<'+fmt,b,base+i*stride)for i in range(ac['count'])]
pr=doc['meshes'][0]['primitives'][1];assert pr['material']==1
mat=doc['materials'][1];assert mat['pbrMetallicRoughness']['roughnessFactor']==1 and mat['pbrMetallicRoughness']['metallicFactor']==1
idx=[x[0] for x in read(pr['indices'])];pos=read(pr['attributes']['POSITION']);uv=read(pr['attributes']['TEXCOORD_0'])
records=[];neighbors=collections.defaultdict(list)
for i in range(0,len(idx),3):
 ids=[idx[i],idx[i+2],idx[i+1]];f=[]
 for k in ids:
  v=pos[k];u=uv[k];f.extend([v[0],v[1],-v[2],u[0],1-u[1]])
  neighbors[tuple(round(t,5)for t in v)].append(i//3)
 records.append(struct.pack('<15f',*f))
# Determine source-connected components from shared source position identifiers,
# separately from cook grouping. Compare exact native tyre sub-multisets (not roles alone).
rem=set(range(len(records)));components=[]
while rem:
 todo=[rem.pop()];component=[]
 while todo:
  i=todo.pop();component.append(i)
  for k in idx[3*i:3*i+3]:
   for j in neighbors[tuple(round(t,5)for t in pos[k])]:
    if j in rem:rem.remove(j);todo.append(j)
 components.append(component)
raw=zlib.decompress((p/'native/Sprinter.meshz').read_bytes()[20:]);assert len(raw)==48004*68 and zlib.crc32(raw)==2079786822
owners=collections.defaultdict(lambda:[0,0]);actual=collections.defaultdict(collections.Counter);admitted=[]
for i in range(0,len(raw),68):
 q=raw[i:i+68]
 if q[0]!=80:continue
 assert q[4] in range(1,5) and q[5:8]==bytes(3)
 actual[q[4]][q[8:]]+=1;owners[q[4]][0]+=1
 v=struct.unpack('<15f',q[8:]);u0,w0,u1,w1,u2,w2=map(Fraction,[v[3],v[4],v[8],v[9],v[13],v[14]])
 det=abs((u1-u0)*(w2-w0)-(w1-w0)*(u2-u0))
 passed=det>=Fraction(1,1000000);owners[q[4]][1]+=int(passed)
 if passed:admitted.append(i//68)
assert dict(owners)=={1:[276,275],2:[264,264],3:[264,264],4:[258,258]} and sum(map(sum,[c.values()for c in actual.values()]))==1062
witness=[]
for wheel,c in sorted(actual.items()):
 eligible=[g for g in components if len(g)==sum(c.values()) and collections.Counter(records[i]for i in g)==c]
 assert len(eligible)==1
 g=eligible[0];pts=[pos[k]for j in g for k in idx[3*j:3*j+3]]
 lo=[min(v[k]for v in pts)for k in range(3)];hi=[max(v[k]for v in pts)for k in range(3)]
 assert all(.68<hi[k]-lo[k]<.76 for k in (0,1)) and .25<hi[2]-lo[2]<.30 and lo[1]<.01
 witness.append(dict(wheel=wheel,source_component_faces=len(g),bounds=[lo,hi]))
paths=[p/'work'/doc['images'][doc['textures'][i]['source']]['uri'] for i in(1,2)]
ims=[Image.open(f).convert('RGB') for f in paths];x=(a/'Sprinter-tyre-texmat.bin').read_bytes();magic,w,h,mips,payload,crc,mesh_crc=struct.unpack('<8sIIIIII',x[:32]);assert magic==b'SPTYR1\0\0' and (w,h)==ims[0].size==ims[1].size and zlib.crc32(raw)==mesh_crc and len(x[32:])==payload and zlib.crc32(x[32:])==crc
for i,im in enumerate(ims):
 base=x[32:32+w*h*6];interleaved=bytearray()
 for j in range(i*3,i*3+3):interleaved.extend(base[j::6])
 assert all(interleaved[j*w*h:(j+1)*w*h]==im.transpose(Image.Transpose.FLIP_TOP_BOTTOM).getchannel(j).tobytes() for j in range(3))
digest=hashlib.sha256(struct.pack('<%dI'%len(admitted),*admitted)).hexdigest();assert digest==json.load(open(a/'source-proof.json'))['admitted_face_indices_sha256']
print(json.dumps(dict(source_mesh=0,source_primitive=1,source_component_count=len(components),exact_source_faces=1062,exact_source_corner_witnesses=3186,owner_admission=dict(owners),witness=witness,source_normal_pixels_exact=w*h,source_orm_pixels_exact=w*h,mips=mips,payload_crc=crc,admitted_face_indices_sha256=digest,source_hashes=[hashlib.sha256(f.read_bytes()).hexdigest()for f in paths]),indent=2))
