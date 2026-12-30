"""Source-exact sparse tile residency; conservative triangle UV bounds, all 11 mips."""
import struct,zlib,numpy as np,hashlib,json
from pathlib import Path
P=Path(__file__).resolve().parent
old=Path('/tmp/sol-wave09-agent/Sprinter-tyre-texmat.bin')
mesh=Path('/tmp/car1000-wave07-agent/native/Sprinter.meshz')
H=lambda data:hashlib.sha256(data).hexdigest()
full=old.read_bytes();assert H(full)=='f1c0726cb9bffe19f87db5dd430e76b4cbc567d4f2892e5dd19e44643334965b'
m=mesh.read_bytes();a=zlib.decompress(m[20:]);assert len(a)==48004*68 and zlib.crc32(a)==2079786822
r=[];indices=[]
for i in range(48004):
 b=a[i*68:(i+1)*68]
 if b[0]!=80:continue
 assert b[4] in (1,2,3,4) and b[5:8]==bytes(3)
 uv=np.array(struct.unpack('<15f',b[8:]),np.float32).reshape(3,5)[:,3:]
 d=(uv[1,0]-uv[0,0])*(uv[2,1]-uv[0,1])-(uv[1,1]-uv[0,1])*(uv[2,0]-uv[0,0])
 if abs(d)<1e-6:continue
 r.append(uv.astype(np.float64));indices.append(i)
assert len(r)==1061
assert H(struct.pack('<1061I',*indices))==json.load(open('/tmp/sol-wave09-agent/source-proof.json'))['admitted_face_indices_sha256']
r=np.array(r);tile=8;data=bytearray();grid=[];off=32;proof=[]
for level in range(11):
 w=1024>>level;k=min(w,tile);n=(w+k-1)//k;used=np.zeros((n,n),bool)
 for uv in r:
  # bilinear taps at floor(u*w-.5), +1; add a one-texel halo on either side
  lo=np.floor(uv.min(0)*w-.5).astype(int)-1;hi=np.floor(uv.max(0)*w-.5).astype(int)+2
  xs=np.unique((np.arange(lo[0],hi[0]+1)%w)//k);ys=np.unique((np.arange(lo[1],hi[1]+1)%w)//k)
  used[np.ix_(ys,xs)]=True
 img=np.frombuffer(full[off:off+w*w*6],np.uint8).reshape(w,w,6);off+=w*w*6
 count=0
 for y in range(n):
  for x in range(n):
   if not used[y,x]:grid.append(0xffffffff);continue
   grid.append(len(data));block=img[y*k:y*k+k,x*k:x*k+k,:].tobytes();assert len(block)==k*k*6
   data+=block;count+=1
 proof.append(dict(level=level,width=w,tile_side=k,grid_cells=n*n,resident_tiles=count,raw_tile_bytes=count*k*k*6))
assert off==len(full)
idx=struct.pack('<%dI'%len(grid),*grid);payload=idx+data;crc=zlib.crc32(payload)
hdr=struct.pack('<8sIIIIIII',b'SPTYR2\0\0',1024,1024,11,len(grid),len(data),crc,2079786822)
(P/'Sprinter-tyre-sparse.bin').write_bytes(hdr+payload)
q=dict(source_full_sha256=H(full),source_mesh_sha256=H(m),admitted_faces=1061,source_face_index_sha256=H(struct.pack('<1061I',*indices)),tile_side=tile,grid_count=len(grid),index_bytes=len(idx),tile_bytes=len(data),payload_bytes=len(payload),crc=crc,compact_sha256=H(hdr+payload),levels=proof,source_full_payload_bytes=len(full)-32,reduction_pct=100*(1-len(payload)/(len(full)-32)))
(P/'cook-proof.json').write_text(json.dumps(q,indent=2));print(json.dumps(q))
