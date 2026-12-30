from pathlib import Path
import gzip,struct,hashlib,json
S=Path('/tmp/hackney-lighting-preview-browser-tested/dist/assets/world.bin.gz');P=Path(__file__).resolve().parent
a=gzip.open(S,'rb').read();out=bytearray();mapr={};old=struct.Struct('<fffBBBB');p=(-1621.25,13.245,1276.875);seen=0
for i in range(0,len(a),48):
 x,y,z,*_=old.unpack_from(a,i)
 if abs(x-p[0])>64 or abs(z-p[2])>65:continue
 tri=[old.unpack_from(a,i+j) for j in (0,16,32)]
 vx=[v[0]-p[0] for v in tri];vz=[v[2]-p[2] for v in tri]
 if max(vx)>-8 and min(vx)<8 and max(vz)>-6 and min(vz)<17:continue
 for v in tri:out.extend(old.pack(v[0]-p[0],v[1]-p[1],v[2]-p[2],*v[3:]))
 seen+=1;mapr[tri[0][6]]=1+mapr.get(tri[0][6],0)
(P/'dist/assets/hackney-context.bin.gz').write_bytes(gzip.compress(out,6,mtime=0))
(P/'dist/assets/scene-receipt.json').write_text(json.dumps({'original_world_raw_sha256':hashlib.sha256(a).hexdigest(),'source_anchor':p,'context_triangles':seen,'roles':mapr,'selection':'Mare Street bounded vicinity subset outside box exclusion, translated positions and unchanged source colour/material','output_raw_sha256':hashlib.sha256(out).hexdigest()},indent=2));print(seen,len(out))
