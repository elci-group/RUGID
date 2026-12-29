import json,struct,zlib,hashlib,math
from pathlib import Path
D=Path('/tmp/picc-cycle');PRE=Path('/tmp/terra-wheel-0400')
L=['#pragma once','#include <cstdint>','#include <cstring>','#include <zlib.h>','namespace terra_commercial {','struct Range{uint32_t start,count;uint8_t tag,lamp;};','struct P{float x,y,z,r;int n;};','struct Patch{const char*name;uint32_t count,oldcrc,newcrc;const Range*r;size_t nr;P p[6];bool turn;};']
for name in ['Truck','Van']:
 j=json.loads(Path(name+'.json').read_text());b=(D/(name+'.meshz')).read_bytes();assert hashlib.sha256(b).hexdigest()==j['old_sha256'];raw=zlib.decompress(b[20:]);new=bytearray(raw);turn=name=='Truck'
 owner=[];lamp_by_obj={x['object']:x for x in j['lampObjects']}
 ranges=[];offset=0;lampcounts={};changedLamp=0
 for obj,par,start,count,tag in j['ranges']:
  assert start==offset;offset+=count;newlamp=0
  if turn and obj in lamp_by_obj:
   lo=lamp_by_obj[obj];assert (lo['start'],lo['count'])==(start,count)
   mat=lo['material_names'];assert len(mat)==1
   typ={'Headlight clear':1 if obj.startswith('Headlamp') else 4,'Red optics':2,'Amber optics':3}[mat[0]]
   # Source positive Y faces right when the RCV faces -X. Rotate to positive X; left is negative native Z.
   z=[-struct.unpack_from('<f',raw,i*68+8+k*20+8)[0] for i in range(start,start+count) for k in range(3)]
   assert all(v<0 for v in z) or all(v>0 for v in z)
   newlamp=2*typ+int(z[0]<0)
  lamp= newlamp if turn else 255 # preserve Van's existing lamp bytes
  for i in range(start,start+count):
   new[i*68+4]=tag
   if turn:
    changedLamp+=new[i*68+5]!=lamp;new[i*68+5]=lamp;lampcounts[lamp]=lampcounts.get(lamp,0)+1
    for k in range(3):
     for off in (3,11):new[i*68+8+k*20+off]^=128
  if ranges and ranges[-1][2:]==[tag,lamp]:ranges[-1][1]+=count
  else:ranges.append([start,count,tag,lamp])
 assert offset==j['triangles']
 # Exact involutive rotation preserves every distance, and every other source byte except wheel and lamp ownership.
 if turn:
  for i in range(j['triangles']):
   rec=bytearray(new[i*68:(i+1)*68]);rec[4:6]=raw[i*68+4:i*68+6]
   for k in range(3):
    for off in (3,11):rec[8+k*20+off]^=128
   assert rec==raw[i*68:(i+1)*68]
 else:
  assert zlib.crc32(new)==j['new_raw_crc']
 piv=[]
 for q in sorted(j['pivots'],key=lambda p:p['tag']):
  x,y,z=q['centre'];v=(-x,y,-z)if turn else (x,y,z);piv.append((*v,q['radius'],q['triangles']))
 while len(piv)<6:piv.append((0,0,0,0,0))
 j.update({'candidate_crc':zlib.crc32(new),'candidate_sha256':hashlib.sha256(new).hexdigest(),'orientation_180':turn,'native_pivots':piv,'lamp_counts':lampcounts,'changed_lamp_faces':changedLamp,'compact_ranges':ranges})
 Path(name+'.json').write_text(json.dumps(j,indent=2))
 L+=['constexpr Range R_'+name+'[]={'+','.join('{'+','.join(map(str,r))+'}' for r in ranges)+'};']
 def fmt(p):return '{'+','.join(f'{v:.10f}f' for v in p[:4])+','+str(p[4])+'}'
 L+=['constexpr Patch P_'+name+'={"'+name+'",'+str(j['triangles'])+','+str(j['old_raw_crc'])+'u,'+str(j['candidate_crc'])+'u,R_'+name+',sizeof(R_'+name+')/sizeof(Range),{'+','.join(fmt(p)for p in piv)+'},'+str(turn).lower()+'};']
 print(name,'CRC',j['candidate_crc'],'lamp changes',changedLamp,lampcounts,'ranges',len(ranges),'pivots',piv)
L+=['inline const Patch* find(const char*n){if(!std::strcmp(n,"Truck"))return &P_Truck;if(!std::strcmp(n,"Van"))return &P_Van;return nullptr;}',
'''inline void transform(unsigned char*rec,uint8_t tag,uint8_t lamp,bool turn){rec[4]=tag;if(lamp!=255)rec[5]=lamp;if(turn)for(int k=0;k<3;k++){rec[8+k*20+3]^=128;rec[8+k*20+11]^=128;}}
template<typename Fleet> bool apply(Fleet& f){
 const auto*p=find(f.name.c_str());if(!p||f.two||f.faces.size()!=p->count)return false;
 using Tri=typename Fleet::Tri;static_assert(sizeof(Tri)==68);static_assert(sizeof(f.wh)/sizeof(f.wh[0])==6);
 auto*raw=reinterpret_cast<unsigned char*>(f.faces.data());const size_t sz=f.faces.size()*68;if(crc32(0,raw,sz)!=p->oldcrc)return false;
 uint32_t cursor=0;for(size_t k=0;k<p->nr;k++){auto&r=p->r[k];if(r.start!=cursor||r.tag>6||r.count>p->count-cursor||(r.lamp!=255&&r.lamp>9))return false;cursor+=r.count;}if(cursor!=p->count)return false;
 uint32_t crc=0;unsigned char rec[68];for(size_t k=0;k<p->nr;k++){auto&r=p->r[k];for(uint32_t i=r.start;i<r.start+r.count;i++){memcpy(rec,raw+68*i,68);transform(rec,r.tag,r.lamp,p->turn);crc=crc32(crc,rec,68);}}if(crc!=p->newcrc)return false;
 for(size_t k=0;k<p->nr;k++){auto&r=p->r[k];for(uint32_t i=r.start;i<r.start+r.count;i++)transform(raw+68*i,r.tag,r.lamp,p->turn);}
 for(int i=0;i<6;i++){auto&q=p->p[i];f.wh[i].c={q.x,q.y,q.z};f.wh[i].rad=q.r;f.wh[i].count=q.n;}
 if(p->turn){f.head[0]={};f.head[1]={};f.headCount[0]=f.headCount[1]=0;for(auto&t:f.faces)if(t.lamp==2||t.lamp==3){int k=t.lamp-2;for(auto&v:t.p)f.head[k]=f.head[k]+V{v[0],v[1],v[2]};f.headCount[k]+=3;}for(int k=0;k<2;k++)if(f.headCount[k])f.head[k]=f.head[k]/f.headCount[k];}
 return true;
}
}''']
Path('terra-commercial.hpp').write_text('\n'.join(L)+'\n')
# Changes to actual previous fleet mesh: six-slot storage and six-slot draw loop only; Original load untouched.
s=(D/'multifleet.hpp').read_text()
assert s.count('Pivot wh[4]')==1 and s.count('Rotation spins[4];for(int i=0;i<4;i++)')==1 and s.count('t.wheel<=4')==1
s=s.replace('Pivot wh[4]','Pivot wh[6]').replace('Rotation spins[4];for(int i=0;i<4;i++)','Rotation spins[6];for(int i=0;i<6;i++)').replace('t.wheel<=4','t.wheel<=6')
# Existing load copies only 4 pivots: clear new slots when reusing the object.
s=s.replace('f.wh[3]=p[3];f.two=tw;','f.wh[3]=p[3];f.wh[4]={};f.wh[5]={};f.two=tw;')
Path('multifleet-candidate.hpp').write_text(s)
Path('fleetmesh-candidate.hpp').write_text(s.split('inline void drawRider')[0])
# Keep Lime patches independently toggleable; opt-out legacy path remains exact.
s=(PRE/'fleet-data-candidate.hpp').read_text().replace('#include "terra-axle.hpp"','#include "terra-axle.hpp"\n#include "terra-commercial.hpp"').replace('loadAll(bool corrected=true)','loadAll(bool corrected=true,bool commercial=true)')
s='\n'.join(line.replace('a.push_back(std::move(m));','if(commercial&&!terra_commercial::apply(m))throw std::runtime_error("Terra commercial source mismatch");a.push_back(std::move(m));') if '"Truck"' in line or '"Van"' in line else line for line in s.splitlines())+'\n'
Path('fleet-data-candidate.hpp').write_text(s)
Path('terra-axle.hpp').write_bytes((PRE/'terra-axle.hpp').read_bytes())
