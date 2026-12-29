#pragma once
// Included below existing Frame colour/lighting types.
#include "rugid-fabric.hpp"
namespace rugid_fabric_optics {
inline constexpr int First=6000,Last=6003;
inline bool is(int t){return t>=First&&t<=Last;}
inline float filtered(float cycle,float width){const float a=std::min(1.f,std::max(0.f,width)),s=1.f-a;return std::cos(6.283185307179586f*cycle)*s*s;}
inline V apply(V base,const TexMatTerms& terms,const texmat::Bank& bank,int tex,float u,float v,float footprint){
 if(!is(tex)||!std::isfinite(footprint)||!std::isfinite(u)||!std::isfinite(v))return base;
 unsigned id=unsigned(tex-First);float f=std::max(0.f,footprint);
 float A=filtered(u,f),B=filtered(v,f),T=id==1?filtered((u+v)*.5f,f):id==2?filtered(u*.5f-v*.5f,f):A*B;
 unsigned mip=unsigned(std::min(6.f,std::max(0.f,std::floor(std::log2(std::max(1.f,64.f*f))))));
 const auto* p=bank.sample(68,u,v,mip);if(!p)return base;
 float nx=(p[0]-128.f)/127.f,ny=(p[1]-128.f)/127.f;
 const float anisU[]={.12f,.21f,.30f,.16f},anisV[]={.12f,.12f,.09f,.15f};
 V n{nx*.36f+anisU[id]*A,ny*.36f+anisV[id]*B,1};n=n.normal();
 const float incidence=clamp(n.dot(terms.incident))-clamp(terms.incident.z);
 const float rough=p[2]/255.f,ao=p[3]/255.f;
 float modulation=std::clamp(1.f-(1.f-ao)*.17f+.08f*T+terms.direct*.46f*incidence,.70f,1.20f);
 const float sheen=(1.f-rough)*terms.direct*.13f*(clamp(n.dot(terms.halfway))-clamp(terms.halfway.z));
 return base*std::clamp(modulation+sheen,.70f,1.20f);
}
}
