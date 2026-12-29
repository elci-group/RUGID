import json,struct,zlib,hashlib,math
from pathlib import Path
names=['Lime20','LimeGen4','LimeScooter']
lines=['#pragma once','#include <cstdint>','#include <cstring>','#include <zlib.h>','namespace terra_axle {','struct Range{uint32_t start,count;uint8_t tag;};','struct P{float x,y,z,r;int n;};','struct Patch{const char*name;uint32_t count,oldcrc,newcrc;const Range*r;size_t nr;P p[2];};']
meta=[]
for name in names:
 j=json.loads(Path(name+'.json').read_text())
 b=Path('/tmp/picc-cycle/'+name+'.meshz').read_bytes();assert hashlib.sha256(b).hexdigest()==j['old_sha256'];raw=zlib.decompress(b[20:])
 # Verify source ownership ranges cover all triangles, no overlap/holes; compute exact tire tread extents separately.
 offset=0;counts=[0,0,0];new=bytearray(raw)
 ranges=[]
 for obj,parent,start,count,tag in j['ranges']:
  assert start==offset;offset+=count;counts[tag]+=count
  for i in range(start,start+count):new[i*68+4]=tag
  if ranges and ranges[-1][2]==tag:ranges[-1][1]+=count
  else:ranges.append([start,count,tag])
 assert offset==j['triangles'] and zlib.crc32(new)==j['new_raw_crc']
 ps=[]
 for q in j['pivots']:
  tag=q['tag'];x,y,z=q['centre']; vv=[struct.unpack_from('<3f',new,i*68+8+k*20)for obj,parent,start,count,t in j['ranges'] if t==tag and 'directional tread' in obj for i in range(start,start+count)for k in range(3)]
  radius=max(math.hypot(v[0]-x,v[1]-y)for v in vv);min_y=min(v[1]for v in vv);assert abs(y-radius)<.002
  ps.append((x,y,z,radius,counts[tag]))
  q.update({'tread_radial_max':radius,'tread_min_y':min_y,'rotating_triangles':counts[tag]})
 j['stationary_triangles']=counts[0]; j['new_sha256_raw']=hashlib.sha256(new).hexdigest()
 Path(name+'.json').write_text(json.dumps(j,indent=2))
 lines+=['constexpr Range R_'+name+'[]={'+','.join('{'+','.join(map(str,r))+'}'for r in ranges)+'};']
 def fmt(p):return '{'+','.join(f'{v:.10f}f' for v in p[:4])+','+str(p[4])+'}'
 lines+=['constexpr Patch P_'+name+'={"'+name+'",'+str(j['triangles'])+','+str(j['old_raw_crc'])+'u,'+str(j['new_raw_crc'])+'u,R_'+name+',sizeof(R_'+name+')/sizeof(Range),{'+','.join(fmt(p)for p in ps)+'}};']
 print(name,counts,ps)
 meta.append(j)
lines+=['inline const Patch* find(const char*n){'+''.join('if(!std::strcmp(n,"'+n+'"))return &P_'+n+';'for n in names)+'return nullptr;}',
'''// Apply after FleetMesh::load; no mutation on unknown name, size or CRC mismatch.
template<typename Fleet> bool apply(Fleet& f){
 const auto*p=find(f.name.c_str()); if(!p||!f.two||f.faces.size()!=p->count)return false;
 using Tri=typename Fleet::Tri;static_assert(sizeof(Tri)==68);
 auto*raw=reinterpret_cast<unsigned char*>(f.faces.data()); const size_t size=f.faces.size()*68;
 if(crc32(0,raw,size)!=p->oldcrc)return false;
 // Validate range table before mutating.
 uint32_t cursor=0;for(size_t k=0;k<p->nr;k++){const auto&r=p->r[k];if(r.start!=cursor||r.tag>2||r.count>p->count-cursor)return false;cursor+=r.count;}if(cursor!=p->count)return false;
 // Verify prospective result without allocating a duplicate of the mesh.
 uint32_t crc=0; unsigned char rec[68];for(size_t k=0;k<p->nr;k++){const auto&r=p->r[k];for(uint32_t i=r.start;i<r.start+r.count;i++){std::memcpy(rec,raw+68*i,68);rec[4]=r.tag;crc=crc32(crc,rec,68);}}
 if(crc!=p->newcrc)return false;
 for(size_t k=0;k<p->nr;k++){const auto&r=p->r[k];for(uint32_t i=r.start;i<r.start+r.count;i++)f.faces[i].wheel=r.tag;}
 for(int i=0;i<2;i++){const auto&q=p->p[i];f.wh[i].c={q.x,q.y,q.z};f.wh[i].rad=q.r;f.wh[i].count=q.n;}
 for(int i=2;i<4;i++){f.wh[i].rad=0;f.wh[i].count=0;}
 return true;
}
}''']
Path('terra-axle.hpp').write_text('\n'.join(lines)+'\n')
