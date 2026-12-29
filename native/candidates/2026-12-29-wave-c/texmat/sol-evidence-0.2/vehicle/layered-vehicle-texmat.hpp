#pragma once
// Native vehicle layered TexMat optical stack. The individual plies retain IDs,
// IOR, thickness, absorption coefficients (m^-1), and ordered medium boundaries.
// Incoherent multiple internal reflections; no single-alpha approximations.
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace vehicle_texmat {
using RGB=std::array<double,3>;
enum class MaterialID:uint16_t { SodaLimeOuter=7901, PVBInterlayer=7902, SodaLimeInner=7903, TemperedPly=7904, NeutralTintFilm=7905, PolycarbonateScreen=7906, BusOuterSafety=7907, BusInterlayer=7908, BusInnerSafety=7909, RailOuterSafety=7910, RailInterlayer=7911, RailInnerSafety=7912, LightTintFilm=7913, RailTintFilm=7914, TaxiOuter=7915, TaxiInner=7916, CommercialOuter=7917, CommercialInterlayer=7918, CommercialInner=7919, CableOuter=7920, CableInterlayer=7921, CableInner=7922, LampFusoProxy=7923, LampPatrol=7924, LampTesla=7925, LampBMW=7926, LampMustangProxy=7927 };
enum class Profile:uint8_t { Laminated=0, Tempered=1, Privacy=2, Polycarbonate=3, BusSafety=4, RailSafety=5, TaxiMPV=6, Commercial=7, CableSafety=8, Classic=9, LampFuso=10, LampPatrol=11, LampTesla=12, LampBMW=13, LampMustang=14 };
struct Material {MaterialID id;double ior,thicknessM;RGB extinction;double roughness;};
constexpr Material outer{MaterialID::SodaLimeOuter,1.52,.0021,{10.,6.,9.},.025};
constexpr Material pvb{MaterialID::PVBInterlayer,1.48,.00076,{8.,6.,7.},.01};
constexpr Material inner{MaterialID::SodaLimeInner,1.52,.0021,{10.,6.,9.},.02};
constexpr Material tempered{MaterialID::TemperedPly,1.52,.0040,{10.,6.,9.},.035};
constexpr Material film{MaterialID::NeutralTintFilm,1.50,.000075,{6300.,5400.,5100.},.025};
constexpr Material poly{MaterialID::PolycarbonateScreen,1.586,.0028,{10.0,7.4,7.0},.035};
constexpr Material busOuter{MaterialID::BusOuterSafety,1.52,.0032,{10.,6.,9.},.025};
constexpr Material busInter{MaterialID::BusInterlayer,1.48,.00152,{8.,6.,7.},.01};
constexpr Material busInner{MaterialID::BusInnerSafety,1.52,.0032,{10.,6.,9.},.025};
constexpr Material railOuter{MaterialID::RailOuterSafety,1.52,.0040,{10.,6.,9.},.025};
constexpr Material railInter{MaterialID::RailInterlayer,1.48,.00152,{8.,6.,7.},.01};
constexpr Material railInner{MaterialID::RailInnerSafety,1.52,.0040,{10.,6.,9.},.025};
// Shared Blender-authoring profile thickness and extinction arrays. Per-ply
// material ID is preserved independently of its profile's ordered material stack.
constexpr Material lightFilm{MaterialID::LightTintFilm,1.50,.00005,{270.,150.,280.},.025};
constexpr Material railFilm{MaterialID::RailTintFilm,1.50,.00010,{180.,100.,190.},.025};
constexpr Material taxiOuter{MaterialID::TaxiOuter,1.52,.0025,{10.,6.,9.},.025},taxiInner{MaterialID::TaxiInner,1.52,.0025,{10.,6.,9.},.025};
constexpr Material comOuter{MaterialID::CommercialOuter,1.52,.0030,{10.,6.,9.},.025},comInner{MaterialID::CommercialInner,1.52,.0030,{10.,6.,9.},.025};
constexpr Material comPvb{MaterialID::CommercialInterlayer,1.48,.00114,{8.,6.,7.},.01};
constexpr Material cableOuter{MaterialID::CableOuter,1.52,.0032,{10.,6.,9.},.025},cableInner{MaterialID::CableInner,1.52,.0032,{10.,6.,9.},.025};
constexpr Material cablePvb{MaterialID::CableInterlayer,1.48,.00076,{8.,6.,7.},.01};
// Clear neutral lens transport; Fuso IOR/roughness and all thickness/extinction are
// authored non-OEM defaults. Patrol/Tesla IOR and roughness from exact source nodes.
// Patrol old zero transmission intentionally replaced by clear dielectric transport.
constexpr Material lampFuso{MaterialID::LampFusoProxy,1.52,.0025,{5.,5.,5.},.12};
constexpr Material lampPatrol{MaterialID::LampPatrol,1.50,.0025,{5.,5.,5.},.12};
constexpr Material lampTesla{MaterialID::LampTesla,1.51,.0025,{5.,5.,5.},.15};
constexpr Material lampBMW{MaterialID::LampBMW,1.48,.0025,{5.,5.,5.},.08};
constexpr Material lampMustang{MaterialID::LampMustangProxy,1.52,.0025,{5.,5.,5.},.12};
struct Stack {std::array<Material,4> plies{};unsigned n=0;};
constexpr Stack stack(Profile p){
 switch(p){
 case Profile::Laminated:return {{outer,pvb,inner,lightFilm},4}; // P01
 case Profile::TaxiMPV:return {{taxiOuter,pvb,taxiInner,lightFilm},4}; // P02
 case Profile::Commercial:return {{comOuter,comPvb,comInner,lightFilm},4}; // P03
 case Profile::BusSafety:return {{busOuter,busInter,busInner,lightFilm},4}; // P04
 case Profile::RailSafety:return {{railOuter,railInter,railInner,railFilm},4}; // P05
 case Profile::CableSafety:return {{cableOuter,cablePvb,cableInner,lightFilm},4}; // P06
 case Profile::Tempered:return {{tempered,lightFilm,{},{}},2}; // P08
 case Profile::LampFuso:return {{lampFuso,{},{},{}},1};
 case Profile::LampPatrol:return {{lampPatrol,{},{},{}},1};
 case Profile::LampTesla:return {{lampTesla,{},{},{}},1};
 case Profile::LampBMW:return {{lampBMW,{},{},{}},1};
 case Profile::LampMustang:return {{lampMustang,{},{},{}},1};
 case Profile::Classic:return {{outer,pvb,inner,{}},3}; // P09
 case Profile::Privacy:return {{tempered,film,{},{}},2}; // explicit rear-only option, not shared OEM profile
 case Profile::Polycarbonate:return {{poly,{},{},{}},1}; // only explicit two-wheel windshield source
 }
 return {};
}
struct Interface {double nFrom,nTo,cosFrom,cosTo,F;};
struct Result {
 RGB R{},T{},A{};std::array<RGB,4> layerBeer{};std::array<Interface,5> joints{};std::array<double,4> pathM{};unsigned layers=0,interfaces=0;double lateralOffsetM=0;
};
inline double fresnel(double ni,double nt,double ci,double ct){
 const double rs=(ni*ci-nt*ct)/(ni*ci+nt*ct),rp=(nt*ci-ni*ct)/(nt*ci+ni*ct);
 return std::clamp(.5*(rs*rs+rp*rp),0.,1.);
}
inline Result solve(const Stack&s,double cosAir){
 Result o{};o.layers=s.n;o.interfaces=s.n+1;
 if(!s.n||s.n>4||!std::isfinite(cosAir)){o.A={1,1,1};return o;}
 for(unsigned i=0;i<s.n;i++){auto&m=s.plies[i];if(!std::isfinite(m.ior)||m.ior<1||m.ior>2.2||!std::isfinite(m.thicknessM)||m.thicknessM<=0){o.A={1,1,1};return o;}for(auto e:m.extinction)if(!std::isfinite(e)||e<0){o.A={1,1,1};return o;}}
 const double c0=std::clamp(cosAir,1e-7,1.),q=std::sqrt(std::max(0.,1.-c0*c0)); // Unknown material fails closed.
 double prev=1,cc=c0;
 for(unsigned i=0;i<s.n;i++){
  const Material&m=s.plies[i];double ct=std::sqrt(std::max(0.,1.-(q/m.ior)*(q/m.ior)));
  o.joints[i]={prev,m.ior,cc,ct,fresnel(prev,m.ior,cc,ct)};
  double path=m.thicknessM/std::max(1e-7,ct);o.pathM[i]=path;o.lateralOffsetM+=m.thicknessM*(q/c0-q/m.ior/ct);
  for(unsigned k=0;k<3;k++)o.layerBeer[i][k]=std::exp(-m.extinction[k]*path);
  prev=m.ior;cc=ct;
 }
 o.joints[s.n]={prev,1,cc,c0,fresnel(prev,1,cc,c0)};
 // Fold the reciprocal incoherent scattering matrices from rear interface to
 // foremost boundary; back-reflected light re-traverses each absorbing ply.
 for(unsigned k=0;k<3;k++){
   double r=o.joints[s.n].F,t=1-r;
   for(int i=int(s.n)-1;i>=0;i--){
    double a=o.layerBeer[i][k],f=o.joints[i].F,den=std::max(1e-14,1-f*a*a*r);
    t=(1-f)*a*t/den;r=f+(1-f)*(1-f)*a*a*r/den;
   }
   o.R[k]=std::clamp(r,0.,1.);o.T[k]=std::clamp(t,0.,1.-o.R[k]);o.A[k]=std::max(0.,1.-o.R[k]-o.T[k]);
 }
 return o;
}
inline double srgbToLinear(double x){x=std::clamp(x,0.,1.);return x<=.04045? x/12.92:std::pow((x+.055)/1.055,2.4);}
inline double linearToSrgb(double x){x=std::clamp(x,0.,1.);return x<=.0031308?12.92*x:1.055*std::pow(x,1./2.4)-.055;}
inline RGB combine(const Result&r,RGB R,RGB T){RGB z{};for(unsigned k=0;k<3;k++)z[k]=r.R[k]*R[k]+r.T[k]*T[k];return z;}
// Art profile of admitted local-space panels, not OEM VLT or a measured pane.
// Origin X forward. Front glazing uses three plies, side/rear clear tempered.
// Optional privacy is explicit and rear only; two-wheel screen is polymer.
inline Profile classify(double centreX,double normalX,double extentX,bool twoWheel,bool rearPrivacy,bool bus=false,bool rail=false,Profile front=Profile::Laminated){
 if(rail)return Profile::RailSafety;
 if(bus)return Profile::BusSafety;
 if(twoWheel)return Profile::Polycarbonate;
 if(centreX>extentX*.16&&std::abs(normalX)>.42)return front;
 if(rearPrivacy&&centreX<-extentX*.29)return Profile::Privacy;
 return Profile::Tempered;
}
}
