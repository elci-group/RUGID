from owners import *
from PIL import Image
import zlib,hashlib
D,G=load();imgs={};payload=bytearray();mask=bytearray();stats=collections.Counter();bounds=[[1e9]*3,[-1e9]*3]
for k,g,tt,l,h,a,fs,mi in G:
 owner,role,wheel,gl,paint,seat,active=classify(k,g);dt=off(D,k)
 if not active:stats['hidden_secondary_reference']+=len(tt);continue
 R=80 if role=='Wheel.Tyre' else 81 if wheel else 79 if gl else 78 if paint else 86 if k in (100,101) else 84 if k==5 else 83
 material=D['materials'][mi]['pbrMetallicRoughness'];img=None
 if 'baseColorTexture' in material:
  ii=D['textures'][material['baseColorTexture']['index']]['source']
  if ii not in imgs:imgs[ii]=Image.open(ROOT/'work'/D['images'][ii]['uri']).convert('RGB')
  img=imgs[ii]
 for j in tt:
  ids=fs[j];ps=[tuple(v+t for v,t in zip(a['POSITION'][i],dt)) for i in ids];uv=[a['TEXCOORD_0'][i] for i in ids]
  if img:
   u,v=[sum(v[q] for v in uv)/3 for q in (0,1)];c=img.getpixel((int((u%1)*img.width),int((v%1)*img.height)))
  else:c=tuple(round(v**(1/2.2)*255) for v in material.get('baseColorFactor',[1]*4)[:3])
  if paint:c=(52,147,142)
  if gl:c=(102,128,130)
  if k in (2,3):c=(120,128,135)
  color=c; xyz=[v for i in (0,2,1) for v in (ps[i][0],ps[i][1],-ps[i][2],uv[i][0],1-uv[i][1])]
  payload.extend(struct.pack('<8B15f',R,*color,wheel,(3-g if k==100 and g in (0,1) else 5-g if k==101 and g in (0,1) else 0),gl,(128 if seat else 64 if k in (2,3) else 32 if k in (100,101) else 0),*xyz));mask.append(int(paint))
  for q in range(3):bounds[0][q]=min(bounds[0][q],*(v[q] for v in ps));bounds[1][q]=max(bounds[1][q],*(v[q] for v in ps))
 stats[role]+=len(tt)
n=len(mask);crc=zlib.crc32(payload);mcrc=zlib.crc32(mask);(ROOT/'native/TransporterT2.meshz').write_bytes(struct.pack('<8sIII',b'VFLEET1',n,len(payload),crc)+zlib.compress(payload,9));(ROOT/'native/TransporterT2.paint').write_bytes(struct.pack('<8sIII',b'VPAINT1',n,crc,mcrc)+mask)
res=dict(count=n,bytes=len(payload),crc=crc,mask_crc=mcrc,stats=dict(stats),display_bounds=bounds,local_bbox_extent_m=[v-p for p,v in zip(*bounds)],source_meshes=len(D['meshes']),original_triangle_count=sum(len(p[2]) for p in G),source_components=len(G))
(ROOT/'QA/native-meta.json').write_text(json.dumps(res,indent=2));print(res)
