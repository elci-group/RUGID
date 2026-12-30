import json,hashlib,zipfile,pathlib,struct,collections,math
R=pathlib.Path(__file__).resolve().parents[1];H=lambda b:hashlib.sha256(b).hexdigest()
z=zipfile.ZipFile(R/'source/source.zip');e=json.loads((R/'source/record.json').read_text());assert H((R/'source/source.zip').read_bytes())==e['files'][0]['sha256'];assert set(z.namelist())=={s['member'] for s in e['files'][0]['extract']};G=json.loads(z.read('vehicle.mercedes.sprinter.gltf'));buf=z.read('vehicle.mercedes.sprinter.bin')
def get(i):
 a=G['accessors'][i];view=G['bufferViews'][a['bufferView']];S=struct.Struct('<'+str({'SCALAR':1,'VEC2':2,'VEC3':3}[a['type']])+{5123:'H',5125:'I',5126:'f'}[a['componentType']]);return [S.unpack_from(buf,a.get('byteOffset',0)+view.get('byteOffset',0)+j*view.get('byteStride',S.size)) for j in range(a['count'])]
c=collections.Counter();collapsed=collections.Counter();near=collections.Counter();minbad=[]
for m,M in enumerate(G['meshes']):
 for p,K in enumerate(M['primitives']):
  X=get(K['attributes']['POSITION']);U=get(K['attributes']['TEXCOORD_0']);I=[r[0] for r in get(K['indices'])]
  for j in range(0,len(I),3):
   a,b,d=[X[i] for i in I[j:j+3]];ax=[u-v for u,v in zip(b,a)];bx=[u-v for u,v in zip(d,a)];cross=[ax[(i+1)%3]*bx[(i+2)%3]-ax[(i+2)%3]*bx[(i+1)%3] for i in range(3)];la=math.sqrt(sum(x*x for x in cross));u,v,w=[U[i] for i in I[j:j+3]];ar=abs((v[0]-u[0])*(w[1]-u[1])-(v[1]-u[1])*(w[0]-u[0]));c[m,p]+=1
   if la<1e-12:near[m,p]+=1;minbad.append([m,p,j//3,la])
   if ar<1e-12:collapsed[m,p]+=1
K=lambda x:{str(k):v for k,v in sorted(x.items())}
out=dict(record_id=e['id'],archive_sha=H((R/'source/source.zip').read_bytes()),archive_bytes=(R/'source/source.zip').stat().st_size,member_count=len(z.namelist()),original_faces=sum(c.values()),original_geo_cross_m2_under_1e_12=sum(near.values()),original_unnormalized_cross=K(near),near_zero_details=minbad,original_uv_determinant_under_1e_12=sum(collapsed.values()),source_uv_degenerates=K(collapsed),members=[(r,len(z.read(r)),H(z.read(r))) for r in z.namelist()]);(R/'QA/archive.json').write_text(json.dumps(out,indent=2));print({k:v for k,v in out.items() if not isinstance(v,(dict,list))})
