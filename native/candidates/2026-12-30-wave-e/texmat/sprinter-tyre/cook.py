import sys,pathlib,hashlib,json,zlib,struct,numpy as np,collections
from PIL import Image
p=pathlib.Path(sys.argv[1]);o=pathlib.Path(sys.argv[2])
sys.path.insert(0,str(p/'scripts'));from owners import load,classify,off
d,groups=load()
blob=(p/'native/Sprinter.meshz').read_bytes();raw=zlib.decompress(blob[20:]);assert len(raw)==48004*68 and zlib.crc32(raw)==2079786822
n=0;matched=0;eligible=0;owner={};admitted=[]
for k,g,t,lo,hi,a,fs,mi in groups:
 who,role,wheel,gl,paint,seat,active=classify(k,g)
 if not active:continue
 for j in t:
  rr=raw[68*n:68*(n+1)]
  if role=='Wheel.Tyre':
   assert k==1 and g in (72,73,74,75) and mi==1 and not any(off(d,k))
   ids=fs[j];xyz=[a['POSITION'][i] for i in ids];uv=[a['TEXCOORD_0'][i] for i in ids]
   f=[v for i in (0,2,1) for v in (xyz[i][0],xyz[i][1],-xyz[i][2],uv[i][0],1-uv[i][1])]
   assert rr[8:]==struct.pack('<15f',*f) and rr[0]==80 and rr[4]==wheel and rr[5:8]==bytes(3)
   u=np.array(f,dtype=np.float32).reshape((3,5))[:,3:]
   delta=(u[1,0]-u[0,0])*(u[2,1]-u[0,1])-(u[1,1]-u[0,1])*(u[2,0]-u[0,0])
   passed=abs(delta)>=1e-6
   owner.setdefault(wheel,[0,0]);owner[wheel][0]+=1;owner[wheel][1]+=bool(passed)
   if passed:admitted.append(n)
   eligible+=bool(passed);matched+=1
  else:assert rr[0]!=80
  n+=1
assert n==48004 and matched==1062 and eligible==1061 and owner=={1:[276,275],2:[264,264],3:[264,264],4:[258,258]},owner
m=d['materials'][1]; assert m['name']=='MI_Details2_Sprinter' and m['pbrMetallicRoughness']['roughnessFactor']==1 and m['pbrMetallicRoughness']['metallicFactor']==1 and m['normalTexture']['index']==1 and m['occlusionTexture']['index']==2 and m['pbrMetallicRoughness']['metallicRoughnessTexture']['index']==2
paths=[p/'work'/d['images'][d['textures'][i]['source']]['uri'] for i in (1,2)]
ims=[Image.open(f).convert('RGB') for f in paths]
assert all(im.size==(1024,1024) for im in ims)
out=bytearray();dims=[];cur=ims
while True:
 w,h=cur[0].size;dims.append([w,h,len(out)])
 out.extend(np.concatenate([np.array(i)[::-1]for i in cur],axis=2).tobytes())
 if w==h==1:break
 cur=[im.resize((max(1,w//2),max(1,h//2)),Image.Resampling.BOX) for im in cur]
crc=zlib.crc32(out)
header=struct.pack('<8sIIIIII',b'SPTYR1\0\0',1024,1024,len(dims),len(out),crc,2079786822)
(o/'Sprinter-tyre-texmat.bin').write_bytes(header+out)
sha=lambda a:hashlib.sha256(pathlib.Path(a).read_bytes()).hexdigest()
q={'faces_total':n,'exact_source_corners':matched*3,'source_mesh':0,'source_primitive':1,'source_material':m,'source_wheel_faces':owner,'admitted':eligible,'degenerate_uv_hold':matched-eligible,'admitted_face_indices_sha256':hashlib.sha256(struct.pack('<%dI'%len(admitted),*admitted)).hexdigest(),'normal_source_sha256':sha(paths[0]),'orm_source_sha256':sha(paths[1]),'original_gltf_sha256':sha(p/'work/vehicle.mercedes.sprinter.gltf'),'original_bin_sha256':sha(p/'work/vehicle.mercedes.sprinter.bin'),'native_mesh_sha256':sha(p/'native/Sprinter.meshz'),'normal_orm_size':ims[0].size,'mips':dims,'payload_bytes':len(out),'payload_crc':crc,'sidecar_sha256':sha(o/'Sprinter-tyre-texmat.bin')}
(o/'source-proof.json').write_text(json.dumps(q,indent=2)+'\n'); print(json.dumps(q))
