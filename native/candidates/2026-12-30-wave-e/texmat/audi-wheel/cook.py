import sys,pathlib,hashlib,json,zlib,struct,numpy as np
from PIL import Image
p=pathlib.Path(sys.argv[1]);o=pathlib.Path(sys.argv[2])
sys.path.insert(0,str(p/'scripts'));from parts import load
d,groups=load()
n=0;matched=0;eligible=0;owner={}
blob=(p/'native/AudiA2.meshz').read_bytes();raw=zlib.decompress(blob[20:]); assert len(raw)==26749*68 and zlib.crc32(raw)==0x06c5276d
for k,g,t,lo,hi,a,fs,mi in groups:
 for j in t:
  rr=raw[68*n:68*(n+1)]
  if k==15:
   assert mi==12 and d['materials'][mi]['name']=='Vh_Car_AudiA2_CoverWheelMat_BaseColor_Mat'
   ids=fs[j]; xyz=[a['POSITION'][i] for i in ids];uv=[a['TEXCOORD_0'][i] for i in ids]
   f=[v for i in (0,2,1) for v in (xyz[i][0],xyz[i][1],-xyz[i][2],uv[i][0],1-uv[i][1])]
   assert rr[8:]==struct.pack('<15f',*f) and rr[0]==81 and rr[4] in (1,2,3,4) and rr[5:8]==bytes([0,0,15])
   u=np.array(f,dtype=np.float32).reshape((3,5))[:,3:]
   delta=(u[1,0]-u[0,0])*(u[2,1]-u[0,1])-(u[1,1]-u[0,1])*(u[2,0]-u[0,0])
   passed=abs(delta)>=1e-6
   owner.setdefault(rr[4],[0,0]);owner[rr[4]][0]+=1;owner[rr[4]][1]+=bool(passed)
   eligible+=bool(passed);matched+=1
  n+=1
assert n==26749 and matched==1680 and eligible==1440 and owner=={k:[420,360] for k in range(1,5)}
m=d['materials'][12]; assert m['pbrMetallicRoughness']['roughnessFactor']==.6 and m['pbrMetallicRoughness']['metallicFactor']==0 and m['normalTexture']['index']==9
f=p/'work'/d['images'][d['textures'][9]['source']]['uri']; im=Image.open(f).convert('RGB')
assert im.size==(640,480)
# source texel bytes kept exact, bottom-up native UV; green inverted in shader.
out=bytearray();dims=[];cur=im
while True:
 w,h=cur.size;dims.append([w,h,len(out)])
 out.extend(np.array(cur)[::-1].tobytes())
 if w==h==1:break
 cur=cur.resize((max(1,w//2),max(1,h//2)),Image.Resampling.BOX)
crc=zlib.crc32(out)
header=struct.pack('<8sIIIIII',b'ACOVN1\0\0',640,480,len(dims),len(out),crc,0x06c5276d)
(o/'AudiA2-wheel-normal.bin').write_bytes(header+out)
sha=lambda a:hashlib.sha256(pathlib.Path(a).read_bytes()).hexdigest()
q={'faces_total':n,'exact_source_corners':matched*3,'source_primitive':15,'source_material':m,'source_wheel_faces':owner,'admitted':eligible,'degenerate_uv_hold':matched-eligible,'normal_source_sha256':sha(f),'original_gltf_sha256':sha(p/'work/vehicle.audi.a2.gltf'),'original_bin_sha256':sha(p/'work/vehicle.audi.a2.bin'),'native_mesh_sha256':sha(p/'native/AudiA2.meshz'),'normal_size':im.size,'mips':dims,'payload_bytes':len(out),'payload_crc':crc,'sidecar_sha256':sha(o/'AudiA2-wheel-normal.bin')}
(o/'source-proof.json').write_text(json.dumps(q,indent=2)+'\n'); print(json.dumps(q))
