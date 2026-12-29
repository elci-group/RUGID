#pragma once
#include <cmath>
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
namespace c3_head_lens {
constexpr uint32_t sourceCRC=0xf16f4129u, sourceFaces=22827u;
constexpr bool aperture(uint32_t i){return (i>=18638&&i<18668)||(i>=18700&&i<18730);}
inline bool enabled(){const char*p=std::getenv("TEEF_C3_HEADLENS");return p&&std::strcmp(p,"1")==0;}
template<class T>bool validate(const T& f,uint32_t crc){
 if(crc!=sourceCRC||f.size()!=sourceFaces)return false;
 unsigned lenses=0,reflectors=0,remaining=0;
 for(uint32_t i=0;i<f.size();i++){
  const auto& t=f[i];
  if(i>=18606&&i<18730){if(t.role!=83||t.pad[0]||t.pad[1]!=9||t.wheel||t.lamp)return false;if(aperture(i))++lenses;else ++remaining;}
  if(i>=22543&&i<22603){if(t.role!=83||t.pad[0]||t.pad[1]!=13||t.wheel||(t.lamp!=2&&t.lamp!=3))return false;++reflectors;}
 }
 return lenses==60&&remaining==64&&reflectors==60;
}
// C3 Wave03 Blender art profile: 1.2 mm clear moulded shell, IOR 1.58,
// roughness 0.035. Extinction proxy is illustrative, not measured/OEM.
// Incoherent forward/reverse interface folding with bulk attenuation.
constexpr float ior=1.58f,texmatThicknessM=.0012f,roughness=.035f;
struct RT{float reflection,transmission,absorption;};
inline RT stack(float airCos,float bulk){
 const float c=std::clamp(airCos,.0001f,1.f);
 const float ct=std::sqrt(1.f-(1.f-c*c)/(ior*ior));
 const float s=(c-ior*ct)/(c+ior*ct),p=(ct-ior*c)/(ct+ior*c);
 const float r=.5f*(s*s+p*p),a=std::exp(-bulk*texmatThicknessM/ct),t=1.f-r;
 const float den=std::max(1e-12f,1.f-r*r*a*a);
 const float R=std::clamp(r+t*t*a*a*r/den,0.f,1.f),T=std::clamp(t*t*a/den,0.f,1.f-R);
 return {R,T,std::max(0.f,1.f-R-T)};
}
}
