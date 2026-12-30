import struct,zlib,hashlib,itertools
import numpy as np
from fractions import Fraction
from pathlib import Path
import json
P=Path(__file__).parent
full=Path('/tmp/sol-wave09-agent/Sprinter-tyre-texmat.bin').read_bytes()
compact=(P/'Sprinter-tyre-sparse.bin').read_bytes()
mesh=zlib.decompress(Path('/tmp/car1000-wave07-agent/native/Sprinter.meshz').read_bytes()[20:])
magic,w,h,l,ng,nd,crc,mc=struct.unpack('<8s7I',compact[:36]);assert (magic,w,h,l,ng,nd,crc,mc)==(b'SPTYR2\0\0',1024,1024,11,21848,1124478,2401995130,2079786822)
assert zlib.crc32(compact[36:])==crc and zlib.crc32(mesh)==mc
offsets=struct.unpack('<%dI'%ng,compact[36:36+4*ng]);data=compact[36+4*ng:]
faces=[]
for i in range(len(mesh)//68):
 q=mesh[68*i:68*(i+1)]
 if q[0]!=80:continue
 uv=np.array(struct.unpack('<15f',q[8:]),np.float32).reshape(3,5)[:,3:]
 d=(uv[1,0]-uv[0,0])*(uv[2,1]-uv[0,1])-(uv[1,1]-uv[0,1])*(uv[2,0]-uv[0,0])
 if abs(d)<1e-6:continue
 faces.append(tuple(tuple(Fraction(float(x)) for x in p)for p in uv))
assert len(faces)==1061
checks=0;retained=0;face_mips=0;grid=0;old=32;payload_ptr=0
for mip in range(l):
 w=1024>>mip;k=min(8,w);n=w//k
 dense=np.frombuffer(full[old:old+w*w*6],np.uint8).reshape(w,w,6);old+=w*w*6
 presence=np.zeros((w,w),dtype=bool)
 for yy in range(n):
  for xx in range(n):
   pos=offsets[grid];grid+=1
   if pos==0xffffffff:continue
   assert pos==payload_ptr
   b=np.frombuffer(data[pos:pos+k*k*6],np.uint8).reshape(k,k,6)
   assert np.array_equal(b,dense[yy*k:(yy+1)*k,xx*k:(xx+1)*k])
   presence[yy*k:(yy+1)*k,xx*k:(xx+1)*k]=True
   retained+=k*k;payload_ptr+=k*k*6
 for f in faces:
  # Exact rational bounding rectangle for UVs; bilinear taps + halo.
  xs=[x for x,y in f];ys=[y for x,y in f]
  lo=[(min(a)*w-Fraction(1,2)).__floor__()-1 for a in (xs,ys)]
  hi=[(max(a)*w-Fraction(1,2)).__floor__()+2 for a in (xs,ys)]
  cols=np.arange(lo[0],hi[0]+1)%w;rows=np.arange(lo[1],hi[1]+1)%w
  assert presence[np.ix_(rows,cols)].all()
  checks+=len(cols)*len(rows);face_mips+=1
assert old==len(full) and grid==ng and payload_ptr==nd
q=dict(admitted_face_mip_rectangles=face_mips,covered_tap_rectangle_texel_memberships=checks,retained_source_texels_exact=retained,retained_source_channel_bytes_exact=retained*6,grid_entries=grid,sparse_sha256=hashlib.sha256(compact).hexdigest())
(P/'independent-proof.json').write_text(json.dumps(q,indent=2));print(json.dumps(q))
