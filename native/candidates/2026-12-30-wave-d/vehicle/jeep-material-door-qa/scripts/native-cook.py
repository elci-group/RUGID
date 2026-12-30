"""Cook exact original triangle XYZ/UV (not a generator for new geometry). Only Jeep-specific face ownership, names, masks."""
from parts import *
from PIL import Image
import zlib,hashlib
D,gg=load();imgs={};dims=[[99999]*3,[-99999]*3]
b=bytearray();mask=bytearray();meta=collections.Counter()
role=[80,81,83,83,81,79,83,83,83,81,83,83,78,83,84]
for k,g,t,lo,hi,a,fs,mi in gg:
 m=D['materials'][mi]['pbrMetallicRoughness'];img=None
 if 'baseColorTexture' in m:
  ii=D['textures'][m['baseColorTexture']['index']]['source']
  if ii not in imgs:imgs[ii]=Image.open(ROOT/'work'/D['images'][ii]['uri']).convert('RGB')
  img=imgs[ii]
 wheel=0
 if (k==0 and g<4) or (k==1 and g<4):
  x,z=(lo[0]+hi[0])*.5,(lo[2]+hi[2])*.5;wheel=(1 if x>0 else 2)+(2 if z>0 else 0)
 for j in t:
  ids=fs[j]; xyz=[a['POSITION'][i] for i in ids];uv=[a['TEXCOORD_0'][i] for i in ids]; mid=[sum(v[q] for v in xyz)/3 for q in range(3)]
  if img:
   u,v=[sum(w[q] for w in uv)/3 for q in range(2)];c=img.getpixel((int((u%1)*img.width),int((v%1)*img.height)))
  else:c=tuple(round(255*d**(1/2.2)) for d in m.get('baseColorFactor',[1,1,1,1])[:3])
  if k==12:c=(89,126,109)
  if k==5:c=(83,115,116)
  if k==6:c=(155,92,37)
  if k==11 and g in (0,2,3):c=(57,63,65)
  # CARLA blueprint has no functional lamp logic. Lens fixtures remain static, not registered as working lamps.
  pack=[v for i in (0,2,1) for v in (xyz[i][0],xyz[i][1],-xyz[i][2],uv[i][0],1-uv[i][1])]
  b.extend(struct.pack('<8B15f',role[k],*c,wheel,0,((1 if g==4 else 2) if k==5 else 0),(k|128) if k==11 and g in (0,2,3) else k,*pack));mask.append(k==12)
  for dim in range(3):dims[0][dim]=min(dims[0][dim],*(v[dim] for v in xyz));dims[1][dim]=max(dims[1][dim],*(v[dim] for v in xyz))
  meta[(k,g)]+=1
n=len(mask);crc=zlib.crc32(b);mcrc=zlib.crc32(mask);(ROOT/'native/JeepWrangler.meshz').write_bytes(struct.pack('<8sIII',b'VFLEET1',n,len(b),crc)+zlib.compress(b,9));(ROOT/'native/JeepWrangler.paint').write_bytes(struct.pack('<8sIII',b'VPAINT1',n,crc,mcrc)+mask)
rec={'count':n,'bytes':len(b),'crc':crc,'mask_crc':mcrc,'paint_faces':sum(mask),'dims_x_y_up_z':[q-p for p,q in zip(*dims)],'glass_faces':sum(v for (k,g),v in meta.items() if k==5),'seat_faces':sum(v for (k,g),v in meta.items() if k==11 and g in (0,2,3)),'plain_wheel_tire_faces':sum(v for (k,g),v in meta.items() if k==0 and g<4),'spare_static_faces':meta[0,6]+meta[1,4]}
(ROOT/'QA/native-meta.json').write_text(json.dumps(rec,indent=2));print(rec)
