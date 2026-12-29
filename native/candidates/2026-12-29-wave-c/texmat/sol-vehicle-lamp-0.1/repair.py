"""Build reversible source-pinned native role sidecar and narrowly scoped candidate renderer patch."""
from pathlib import Path
import hashlib,struct,zlib,json,re,csv
D=Path(__file__).parent;OLD=Path('/tmp/layered-vehicle-glass/src')
S=Path('/tmp/picc-cycle');P=Path('/tmp/sol-vehicle-audit')
models=json.loads((D/'blender-owner.json').read_text())+[json.loads((D/'bus-owner.json').read_text())]
# The original face bytes stay intact; classification is separate from geometry and existing paint CRC.
rows=[];out=[]
for m in models:
 p=S/(m['name']+'.meshz');b=p.read_bytes();assert hashlib.sha256(b).hexdigest()==m['native_sha']
 _,n,size,crc=struct.unpack('<8sIII',b[:20]);a=zlib.decompress(b[20:]);assert len(a)==size==68*n and zlib.crc32(a)==crc==m['crc32'] and n==m['triangles']
 count=sum(n for st,n in m['ranges']); owned=set(i for st,n in m['ranges'] for i in range(st,st+n));assert len(owned)==count and max(owned)<n
 assert all(a[i*68]==79 and a[i*68+4: i*68+6]==b'\0\0' for i in owned)
 cabin=sum(a[i*68]==79 for i in range(n))-count
 em=sum(a[i*68]==86 for i in range(n))
 profile={'Bus':10,'Patrol':11,'Tesla':12,'BMW':13}[m['name']]
 out.append({'name':m['name'],'source_sha':m['source_sha'],'native_sha':m['native_sha'],'raw_crc32':crc,'triangles':n,'cabin_retained':cabin,'transparent_lamp_lens':count,'emission_role86_retained':em,'profile':profile,'ranges':m['ranges'],'xyz_uv_rgba_wheel_lamp_source_bytes_changed':0,'source_role79_externally_classified_as_lens':count})
 rows.append(f'{{"{m["name"]}",{n}u,{crc}u,{count}u,{cabin}u,{profile}u,{{{{'+','.join('{%uu,%uu}'%(s,c) for s,c in m['ranges'])+'}}},')
(D/'repair-ledger.json').write_text(json.dumps(out,indent=2)+'\n')
h='''#pragma once
#include <string_view>
#include <array>
#include <cstdint>
#include <cstdlib>
namespace sol_lens {
// Runtime role sidecar: original source triangle byte ranges remain immutable.
struct Range{uint32_t first,count;};
struct Owner{std::string_view name;uint32_t triangles,crc,lens,cabin;uint8_t profile;std::array<Range,2> ranges;};
inline constexpr Owner owners[]={
'''+ '\n'.join(rows)+'''
};
inline const Owner* find(std::string_view n){for(auto&x:owners)if(x.name==n)return &x;return nullptr;}
inline bool enabled(){auto s=std::getenv("TEEF_LAMP_LENS_REPAIR");return !s|| std::string_view(s)!="0";}
inline bool contains(const Owner*o,uint32_t i){if(!o)return false;for(auto r:o->ranges)if(i>=r.first && i-r.first<r.count)return true;return false;}
template<class Face> bool validate(const Owner*o,const Face*faces,size_t n,uint32_t crc){
 if(!o)return true;
 if(n!=o->triangles||crc!=o->crc)return false;
 uint32_t c=0,g=0;
 for(size_t i=0;i<n;i++){const auto &f=faces[i];if(contains(o,uint32_t(i))){if(f.role!=79||f.wheel||f.lamp)return false;++c;}else if(f.role==79)++g;}
 return c==o->lens&&g==o->cabin;
}
}
'''
(D/'sol-lens-owners.hpp').write_text(h)
def edit(name,replacements):
 p=OLD/name;a=p.read_text()
 for old,new in replacements:
  assert a.count(old)==1,(name,old,a.count(old));a=a.replace(old,new)
 (D/name).write_text(a)
edit('layered-vehicle-texmat.hpp',[
 ('CableInner=7922','CableInner=7922, LampFusoProxy=7923, LampPatrol=7924, LampTesla=7925, LampBMW=7926'),
 ('Classic=9','Classic=9, LampFuso=10, LampPatrol=11, LampTesla=12, LampBMW=13'),
 ('struct Stack {','''// Clear neutral lens transport; Fuso IOR/roughness and all thickness/extinction are
// authored non-OEM defaults. Patrol/Tesla IOR and roughness from exact source nodes.
// Patrol old zero transmission intentionally replaced by clear dielectric transport.
constexpr Material lampFuso{MaterialID::LampFusoProxy,1.52,.0025,{5.,5.,5.},.12};
constexpr Material lampPatrol{MaterialID::LampPatrol,1.50,.0025,{5.,5.,5.},.12};
constexpr Material lampTesla{MaterialID::LampTesla,1.51,.0025,{5.,5.,5.},.15};
constexpr Material lampBMW{MaterialID::LampBMW,1.48,.0025,{5.,5.,5.},.08};
struct Stack {'''),
 ('case Profile::Classic:return','''case Profile::LampFuso:return {{lampFuso,{},{},{}},1};
 case Profile::LampPatrol:return {{lampPatrol,{},{},{}},1};
 case Profile::LampTesla:return {{lampTesla,{},{},{}},1};
 case Profile::LampBMW:return {{lampBMW,{},{},{}},1};
 case Profile::Classic:return''')
])
edit('render-piccadilly.hpp',[
 ('VEHICLE_GLASS_LAST=163','VEHICLE_GLASS_LAST=167'),
 ('std::array<std::array<vehicle_texmat::Result,N+1>,20>a{}','std::array<std::array<vehicle_texmat::Result,N+1>,28>a{}'),
 ('for(unsigned p=0;p<20;p++){auto st=vehicle_texmat::stack(vehicle_texmat::Profile(p%10));if(p>=10)','for(unsigned p=0;p<28;p++){auto st=vehicle_texmat::stack(vehicle_texmat::Profile(p%14));if(p>=14)'),
 ('unsigned p=profile+(reverse?10:0);','unsigned p=profile+(reverse?14:0);'),
 ('if(texmatActive()){auto p=texmatBank.sample((profile==','if(profile>=10){rough=float(vehicle_texmat::stack(vehicle_texmat::Profile(profile)).plies[0].roughness);}else if(texmatActive()){auto p=texmatBank.sample((profile==')
])
edit('multifleet.hpp',[
 ('#include <zlib.h>','#include <zlib.h>\n#include "sol-lens-owners.hpp"'),
 ('std::string name;std::vector<Tri> faces;','std::string name;const sol_lens::Owner* lensOwner=nullptr;bool lensRepair=true;std::vector<Tri> faces;'),
 ('for(auto&t:f.faces)if(t.lamp==2','''f.lensOwner=sol_lens::find(name);f.lensRepair=sol_lens::enabled();
  if(f.lensRepair&&!sol_lens::validate(f.lensOwner,f.faces.data(),f.faces.size(),crc))return false;
  for(auto&t:f.faces)if(t.lamp==2'''),
 ('for(const auto&t:faces){V p[3];','for(uint32_t faceIndex=0;faceIndex<faces.size();++faceIndex){const auto&t=faces[faceIndex];V p[3];'),
 ('if(t.role==79&&t.lamp==0&&f.vehicleGlassEnabled){','''if(lensRepair&&f.vehicleGlassEnabled&&sol_lens::contains(lensOwner,faceIndex))tex=Frame::vehicleGlassTex(vehicle_texmat::Profile(lensOwner->profile));
   else if(t.role==79&&t.lamp==0&&f.vehicleGlassEnabled){''')
])
print('PASS source-owned semantic sidecar all target bytes immutable:',sum(a['transparent_lamp_lens'] for a in out),out)
