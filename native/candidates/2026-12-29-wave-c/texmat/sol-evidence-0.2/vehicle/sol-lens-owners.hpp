#pragma once
#include <string_view>
#include <array>
#include <cstdint>
#include <cstdlib>
namespace sol_lens {
// Runtime role sidecar: original source triangle byte ranges remain immutable.
struct Range{uint32_t first,count;};
struct Owner{std::string_view name;uint32_t triangles,crc,lens,cabin;uint8_t profile;std::array<Range,2> ranges;};
inline constexpr Owner owners[]={
{"BMW",9649u,2365396611u,45u,0u,13u,{{{6141u,45u}}}},
{"Patrol",41774u,4214212770u,3603u,3980u,11u,{{{31831u,2229u},{35432u,1374u}}}},
{"Tesla",14820u,133184431u,512u,244u,12u,{{{7668u,512u}}}},
{"Bus",135543u,2414593214u,3052u,4276u,10u,{{{130353u,3052u}}}},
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
