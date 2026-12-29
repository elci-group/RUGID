#pragma once
// TEEF art-only layered surface transport. Source atlas still controls colour and alpha.
// No biological/medical properties, injury model, or certified textile values.
#include "tissue-cooked.hpp"
#include <string_view>
namespace human_texmat {
enum Role : uint8_t {Skin,Hair,Brow,Lash,Eye,Tooth,Outfit,Lower,Shoes,Underlayer,Knit,Trim,Zip,HeadCover,Webbing,Bag,Count,Unknown=255};
inline constexpr const char* names[Count]={"skin","hair","brow","lash","eye","tooth","outfit","lower","shoes","underlayer","knit","trim","zip","headcover","webbing","bag"};
inline Role role(std::string_view n){
 auto i=n.find('.');if(i==std::string_view::npos)return Unknown;n.remove_prefix(i+1);
 if(n=="skin")return Skin;
 if(n=="hair")return Hair;
 if(n=="brows")return Brow;
 if(n=="lashes")return Lash;
 if(n=="eyes")return Eye;
 if(n=="teeth")return Tooth;
 if(n=="outfit"||n=="outfit.001")return Outfit;
 if(n=="joggers")return Lower;
 if(n=="shoes"||n=="trainers")return Shoes;
 if(n=="jersey underlayer")return Underlayer;
 if(n=="doubleknit contrast panels"||n.find("ankle-knit")==0||n=="ribbed binding")return Knit;
 if(n=="reflective seam"||n=="zip tape")return Trim;
 if(n=="brushed zip slider")return Zip;
 if(n=="stretch balaclava")return HeadCover;
 if(n=="webbing")return Webbing;
 if(n=="woven crossbody")return Bag;
 return Unknown;
}
// Cooked source generic TXMAT page IDs: fabric 68, metal 67, rubber 71.
// Artificial surface-only skin swatch 0 from existing tissue-cooked.hpp.
// New fibre and smooth artist microstructure swatches, not calibrated material values.
enum Page:uint8_t{Fabric,Metal,Rubber,OuterSkin,Fibre,Smooth};
struct Sample{uint8_t nx,ny,rough,ao;};
struct Layer {Page page;float weight;float scale;bool swap;};
struct Stack {Layer top,carrier;};
inline Stack stack(Role r){
 using L=Layer;
 switch(r){
 case Skin:return {{OuterSkin,.46f,3,false},{Smooth,.13f,1,true}};
 case Hair:return {{Fibre,.57f,7,false},{Fibre,.18f,3,true}};
 case Brow:case Lash:return {{Fibre,.37f,5,false},{Smooth,.12f,1,true}};
 case Eye:return {{Smooth,.18f,1,false},{Smooth,.09f,2,true}};
 case Tooth:return {{Smooth,.24f,2,false},{Smooth,.10f,1,true}};
 case Outfit:return {{Fabric,.49f,5,false},{Fabric,.20f,2,true}};
 case Lower:return {{Fabric,.42f,6,true},{Fabric,.19f,2,false}};
 case Shoes:return {{Rubber,.33f,3,false},{Smooth,.19f,2,true}}; // combined donor art slot, not actual outsole segmentation
 case Underlayer:return {{Fabric,.31f,4,false},{Fibre,.16f,3,true}};
 case Knit:case HeadCover:return {{Fibre,.35f,6,true},{Fabric,.27f,3,false}};
 case Trim:return {{Fabric,.30f,5,false},{Smooth,.16f,2,true}};
 case Zip:return {{Metal,.33f,3,false},{Smooth,.12f,2,true}};
 case Webbing:case Bag:return {{Fabric,.45f,4,true},{Fibre,.20f,3,false}};
 default:return {{Smooth,0,1,false},{Smooth,0,1,false}};
 }
}
inline constexpr unsigned tile=16,texels=341;
constexpr unsigned offset(unsigned mip){unsigned a=0;for(unsigned i=0;i<mip;i++)a+=(tile>>i)*(tile>>i);return a;}
using Data=std::array<Sample,2*texels>;
constexpr int clampI(int x,int l,int h){return x<l?l:x>h?h:x;}
constexpr int absI(int x){return x<0?-x:x;}
constexpr int artHeight(unsigned p,int x,int y){x&=15;y&=15;return p==0?absI((x&3)-2)*6+(unsigned(y*3+x*5)&3):((x+y)&3);}
constexpr Data cook(){Data d{};
 for(unsigned k=0;k<2;k++){const unsigned off=k*texels;
  for(int y=0;y<16;y++)for(int x=0;x<16;x++){int dx=artHeight(k,x+1,y)-artHeight(k,x-1,y),dy=artHeight(k,x,y+1)-artHeight(k,x,y-1);d[off+y*16+x]={uint8_t(clampI(128-dx,0,255)),uint8_t(clampI(128-dy,0,255)),uint8_t(k?84:162+absI(dx)),uint8_t(k?249:220+artHeight(k,x,y))};}
  for(unsigned mip=1;mip<=4;mip++){unsigned n=tile>>mip,prev=n*2;for(unsigned y=0;y<n;y++)for(unsigned x=0;x<n;x++){unsigned a=off+offset(mip-1)+y*2*prev+x*2;auto A=d[a],B=d[a+1],C=d[a+prev],D=d[a+prev+1];auto avg=[](unsigned a,unsigned b,unsigned c,unsigned d){return (a+b+c+d+2)/4;};d[off+offset(mip)+y*n+x]={uint8_t(avg(A.nx,B.nx,C.nx,D.nx)),uint8_t(avg(A.ny,B.ny,C.ny,D.ny)),uint8_t(avg(A.rough,B.rough,C.rough,D.rough)),uint8_t(avg(A.ao,B.ao,C.ao,D.ao))};}}
 }return d;
}
inline constexpr Data art=cook();
inline bool sample(const texmat::Bank& bank,Page page,float u,float v,float footprint,Sample&out){
 if(!std::isfinite(u)||!std::isfinite(v)||!std::isfinite(footprint)||std::abs(u)>1e5f||std::abs(v)>1e5f)return false;
 const unsigned mip=unsigned(std::min(6.f,std::max(0.f,std::floor(std::log2(std::max(1.f,footprint))))));
 if(page<=Rubber){unsigned id=page==Fabric?68:page==Metal?67:71;if(auto p=bank.sample(id,u,v,mip)){out={p[0],p[1],p[2],p[3]};return true;}return false;}
 const unsigned m=std::min(4u,mip),n=tile>>m;const float fu=u-floorf(u),fv=v-floorf(v);const unsigned x=unsigned(fu*n)&(n-1),y=unsigned(fv*n)&(n-1);
 if(page==OuterSkin){const auto a=texmat::tissue::CookedBank::sample(0,x,y,m);out={a.nx,a.ny,a.rough,a.ao};return true;}
 out=art[(page==Fibre?0:texels)+offset(m)+y*n+x];return true;
}
struct Binding {Role role=Unknown;bool atlas=false;};
struct Registry {
 std::array<Binding,10*128> data{};
 bool ready=false;
 bool build(const texmat::Bank&bank){ready=false;data.fill({});if(!bank.enabled()||!bank.tile(68)||!bank.tile(67)||!bank.tile(71)||!teef_human::load())return false;
 for(unsigned h=0;h<10;h++){const auto&p=teef_human::population[h];if(p.mats.size()>128)return false;for(unsigned m=0;m<p.mats.size();m++){Role r=role(p.mats[m].name);if(r==Unknown)return false;data[h*128+m]={r,bool(p.mats[m].n)};}}ready=true;return true;}
 Binding get(int id)const{if(!ready||!teef_human::surface(id))return {};return data[id-teef_human::TEX];}
};
inline float response(Sample s,const TexMatTerms&t){
 const float nx=(float(s.nx)-128.f)/127.f,ny=(float(s.ny)-128.f)/127.f;
 V n{nx,ny,sqrtf(max(0.f,1.f-nx*nx-ny*ny))};const float rough=s.rough/255.f,ao=s.ao/255.f;
 // Bounded modulation of existing source contribution; no new light or alpha.
 const float incidence=clamp(n.dot(t.incident))-clamp(t.incident.z);
 const float gloss=clamp(n.dot(t.halfway))-clamp(t.halfway.z);
 return std::max(.65f,std::min(1.16f,1.f-(1.f-ao)*.42f+t.direct*(incidence*.24f+gloss*(1.f-rough)*.20f)));
}
}
