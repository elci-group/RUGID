#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <stdexcept>
#include <vector>
namespace roadpaint {
struct P {double x,z;};
enum class Evidence:uint8_t {PointOnly, ReferenceLine, PhotoApprox, Surveyed};
enum class Kind:uint8_t {Stop, Lane};
enum class Kerb:uint8_t {Yellow, RedWide, RedDouble};
struct Wear {uint64_t days=0,axles=0,rainMinutes=0,generation=0;};
struct Mark {
 uint64_t id=0,road=0; P a{},b{}; double width=3,phase=0,wordS=-1;
 double lineWidth=.20,outerWidth=.10,dash=1.6,gap=1.0,wordHeight=1.6;
 int side=1; bool start=true,end=true,brokenLane=false; Kind kind=Kind::Stop;
 Kerb kerb=Kerb::Yellow; Evidence evidence=Evidence::PointOnly;
 Wear wear{};
};
struct Material {double r,g,b,roughness,nx,nz;};
struct Sample {double coverage=0,roughness=0,nx=0,nz=0,r=0,g=0,b=0;uint64_t id=0;};
inline double sat(double v){return std::clamp(v,0.,1.);}
inline double sq(double v){return v*v;}
inline double smooth(double x){x=sat(x);return x*x*(3.-2.*x);}
inline double cov(double d,double aa){return smooth(.5-d/(2*aa));}
inline uint64_t mix64(uint64_t a){a^=a>>30;a*=0xbf58476d1ce4e5b9ULL;a^=a>>27;a*=0x94d049bb133111ebULL;return a^(a>>31);}
inline double noise(double x,double y,uint64_t id){
 const auto i=static_cast<int64_t>(std::floor(x)),j=static_cast<int64_t>(std::floor(y));
 auto n=[&](int64_t a,int64_t b){return double(mix64(id^mix64(uint64_t(a))^mix64(uint64_t(b)+0x989ULL))>>11)*0x1p-53;};
 const double u=smooth(x-i),v=smooth(y-j);return (1-v)*(n(i,j)*(1-u)+n(i+1,j)*u)+v*(n(i,j+1)*(1-u)+n(i+1,j+1)*u);
}
inline double rect(double s,double t,double s0,double s1,double t0,double t1){
 return std::max({s0-s,s-s1,t0-t,t-t1});
}
inline double line(double x,double y,double a,double b,double c,double d){
 double vx=c-a,vy=d-b,u=sat(((x-a)*vx+(y-b)*vy)/(vx*vx+vy*vy));
 return std::hypot(x-a-u*vx,y-b-u*vy);
}
// Stroke geometry, not a claim of the prescribed Transport alphabet outline.
inline double glyph(char c,double x,double y){
 double q=1e6;auto S=[&](double a,double b,double d,double e){q=std::min(q,line(x,y,a,b,d,e));};
 switch(c){
 case 'B':S(.13,.08,.13,.92);S(.13,.92,.64,.92);S(.64,.92,.87,.79);S(.87,.79,.87,.64);S(.87,.64,.65,.50);S(.13,.50,.65,.50);S(.65,.50,.9,.35);S(.9,.35,.9,.20);S(.9,.20,.66,.08);S(.66,.08,.13,.08);break;
 case 'U':S(.13,.92,.13,.22);S(.13,.22,.32,.08);S(.32,.08,.68,.08);S(.68,.08,.87,.22);S(.87,.22,.87,.92);break;
 case 'S':S(.86,.84,.67,.92);S(.67,.92,.28,.92);S(.28,.92,.13,.76);S(.13,.76,.13,.62);S(.13,.62,.78,.43);S(.78,.43,.87,.28);S(.87,.28,.72,.08);S(.72,.08,.21,.08);S(.21,.08,.13,.16);break;
 case 'T':S(.08,.92,.92,.92);S(.5,.92,.5,.08);break;
 case 'O':S(.30,.92,.70,.92);S(.70,.92,.87,.72);S(.87,.72,.87,.28);S(.87,.28,.70,.08);S(.70,.08,.30,.08);S(.30,.08,.13,.28);S(.13,.28,.13,.72);S(.13,.72,.30,.92);break;
 case 'P':S(.13,.08,.13,.92);S(.13,.92,.72,.92);S(.72,.92,.87,.76);S(.87,.76,.87,.61);S(.87,.61,.72,.47);S(.72,.47,.13,.47);break;
 case 'L':S(.13,.92,.13,.08);S(.13,.08,.87,.08);break;
 case 'A':S(.13,.08,.42,.92);S(.42,.92,.58,.92);S(.58,.92,.87,.08);S(.29,.47,.71,.47);break;
 case 'N':S(.13,.08,.13,.92);S(.13,.92,.87,.08);S(.87,.08,.87,.92);break;
 case 'E':S(.13,.08,.13,.92);S(.13,.92,.87,.92);S(.13,.50,.73,.50);S(.13,.08,.87,.08);break;
 }return q-.075;
}
inline double word(const char* label,double s,double t,double centre,double width,double length,double aa){
 const size_t n=std::strlen(label);double letter=width/n;
 double along=(s-centre)/length+.5,across=(t-width*.5)/letter+n*.5;
 if(along<-.1||along>1.1||across<-.1||across>n+.1)return 0;
 int index=int(std::floor(across));double out=0;
 for(int k=std::max(index-1,0);k<=std::min(index+1,int(n)-1);++k){
   // glyph x grows to driver's right, s grows forward.
   double d=glyph(label[k],across-k,along)*std::min(letter,length);
   out=std::max(out,cov(d,aa));
 }return out;
}
inline bool increment(Wear& w,uint64_t days,uint64_t axles,uint64_t rain){
 if(UINT64_MAX-w.days<days||UINT64_MAX-w.axles<axles||UINT64_MAX-w.rainMinutes<rain)return false;
 w.days+=days;w.axles+=axles;w.rainMinutes+=rain;return true;
}
inline bool repaint(Wear& w){if(w.generation==UINT64_MAX)return false;w={0,0,0,w.generation+1};return true;}
inline Sample evaluate(const Mark& m,P p,double footprint,bool isRoad,uint64_t road,bool preview=false){
 Sample out;if(!isRoad||!road||m.road!=road||!std::isfinite(p.x)||!std::isfinite(p.z)||!std::isfinite(footprint)||footprint<=0||!(m.evidence==Evidence::Surveyed||(preview&&m.evidence==Evidence::PhotoApprox)))return out;
 const double dx=m.b.x-m.a.x,dz=m.b.z-m.a.z,L=std::hypot(dx,dz);
 if(!std::isfinite(L)||L<2||L>500||!std::isfinite(m.width)||m.width<2.7||m.width>5||(m.kind!=Kind::Stop&&m.kind!=Kind::Lane)||m.kerb>Kerb::RedDouble||!std::isfinite(m.dash)||!std::isfinite(m.gap)||m.dash<=0||m.gap<=0)return out;
 const double s=((p.x-m.a.x)*dx+(p.z-m.a.z)*dz)/L,t=m.side*((p.x-m.a.x)*(-dz)+(p.z-m.a.z)*dx)/L;
 const double aa=std::clamp(footprint*.5,.004,.15);
 if(s<-.2||s>L+.2||t<-.2||t>m.width+.2)return out;
 double kerbCov=0,outerCov=0;auto R=[&](double s0,double s1,double t0,double t1){return cov(rect(s,t,s0,s1,t0,t1),aa);};
 if(m.kind==Kind::Stop){
  if(m.kerb==Kerb::RedDouble)kerbCov=std::max(R(0,L,.04,.12),R(0,L,.17,.25));
  else kerbCov=R(0,L,.04,.04+m.lineWidth);
  double period=m.dash+m.gap,along=std::fmod(s+m.phase,period);if(along<0)along+=period;
  // Deliberately do not paint a dash gap: exact centre/inverse-period mask.
  outerCov=R(0,L,m.width-m.outerWidth,m.width)*cov(std::max(-along,along-m.dash),aa);
  if(m.start)outerCov=std::max({outerCov,R(0,m.outerWidth,.10,m.width),R(0,1,m.width-m.outerWidth,m.width)});
  if(m.end)outerCov=std::max({outerCov,R(L-m.outerWidth,L,.10,m.width),R(L-1,L,m.width-m.outerWidth,m.width)});
 }else{
  outerCov=R(0,L,m.width-m.lineWidth,m.width);
  if(m.brokenLane){double u=std::fmod(s+m.phase,m.dash+m.gap);if(u<0)u+=m.dash+m.gap;outerCov*=cov(std::max(-u,u-m.dash),aa);}
 }
 if(m.wordS>=0){
   // Rescale only the transverse glyph coordinate so its centre is the physical lane centre.
   const double tw=m.width-.60,tx=t-(m.width-tw)*.5;
   const double label=std::max(word("BUS",s,tx,m.wordS-m.wordHeight*.78,tw,m.wordHeight,aa),word(m.kind==Kind::Stop?"STOP":"LANE",s,tx,m.wordS+m.wordHeight*.78,tw,m.wordHeight,aa));
   outerCov=std::max(outerCov,label);
 }
 const bool red=kerbCov>outerCov&&m.kerb!=Kerb::Yellow&&m.kind==Kind::Stop;
 double shape=std::max(kerbCov,outerCov);if(shape<=0)return out;
 // Separate pigment ageing from chip loss; wheel tracks use stronger abrasion.
 const double track=std::exp(-sq((t-.64)/.34))+std::exp(-sq((t-(m.width-.64))/.34));
 const double abrasion=m.wear.axles*(1.+2.5*track)/400000.;
 const double weather=m.wear.days/1600.+m.wear.rainMinutes/1200000.;
 const double remaining=std::exp(-abrasion-weather);
 const double chips=.74*noise(p.x*19,p.z*19,m.id)+.26*noise(p.x*3,p.z*3,m.id^11);
 const double intact=remaining<=0?0:smooth((remaining-chips)*6.+.5);
 out.coverage=shape*intact*.98; if(out.coverage<=0)return out;
 const double pigment=.74+.26*std::exp(-weather*.55);
 const std::array<double,3> rgb=red?std::array<double,3>{.65,.035,.018}:m.kind==Kind::Lane?std::array<double,3>{.80,.80,.74}:std::array<double,3>{.85,.58,.026};
 out.r=rgb[0]*pigment;out.g=rgb[1]*pigment;out.b=rgb[2]*pigment;
 out.roughness=.53+.32*(1.-remaining);
 out.nx=(noise(p.x*28+.13,p.z*28,m.id^19)-noise(p.x*28-.13,p.z*28,m.id^19))*.16;
 out.nz=(noise(p.x*28,p.z*28+.13,m.id^19)-noise(p.x*28,p.z*28-.13,m.id^19))*.16;
 out.id=m.id;return out;
}
inline Material blend(Material a,Sample b){if(b.coverage<=0)return a;double f=b.coverage;return {a.r+(b.r-a.r)*f,a.g+(b.g-a.g)*f,a.b+(b.b-a.b)*f,a.roughness+(b.roughness-a.roughness)*f,a.nx+(b.nx-a.nx)*f,a.nz+(b.nz-a.nz)*f};}
class Registry {
 std::vector<Mark> marks; std::map<std::pair<int,int>,std::vector<size_t>> tiles;
 bool preview=false;
 static int cell(double v){return int(std::floor(v/16.));}
 static bool valid(const Mark&m){
  const auto L=std::hypot(m.b.x-m.a.x,m.b.z-m.a.z);
  return m.id&&m.road&&(m.kind==Kind::Stop||m.kind==Kind::Lane)&&m.kerb<=Kerb::RedDouble&&std::isfinite(m.a.x)&&std::isfinite(m.a.z)&&std::isfinite(m.b.x)&&std::isfinite(m.b.z)&&std::max({std::abs(m.a.x),std::abs(m.a.z),std::abs(m.b.x),std::abs(m.b.z)})<1e7&& L>=2&&L<=500&&std::isfinite(m.width)&&m.width>=2.7&&m.width<=5&&std::isfinite(m.phase)&&std::isfinite(m.wordS)&&(m.wordS<0||m.wordS<=L)&&std::isfinite(m.lineWidth)&&m.lineWidth>=.075&&m.lineWidth<=.30&&std::isfinite(m.outerWidth)&&m.outerWidth>=.075&&m.outerWidth<=.30&&std::isfinite(m.dash)&&m.dash>.2&&m.dash<=12&&std::isfinite(m.gap)&&m.gap>.2&&m.gap<=12&&std::isfinite(m.wordHeight)&&m.wordHeight>=1&&m.wordHeight<=2.8&&(m.side==1||m.side==-1);
 }
public:
 explicit Registry(bool allowPhotoApprox=false):preview(allowPhotoApprox){}
 bool add(Mark m){
  if(!valid(m)||!(m.evidence==Evidence::Surveyed||(preview&&m.evidence==Evidence::PhotoApprox))||marks.size()>=65536)return false;
  if(std::any_of(marks.begin(),marks.end(),[&](const Mark&x){return x.id==m.id;}))return false;
  double pad=m.width+.2;int x0=cell(std::min(m.a.x,m.b.x)-pad),x1=cell(std::max(m.a.x,m.b.x)+pad),z0=cell(std::min(m.a.z,m.b.z)-pad),z1=cell(std::max(m.a.z,m.b.z)+pad);if(int64_t(x1-x0+1)*(z1-z0+1)>1600)return false;
  const auto i=marks.size();marks.push_back(m);for(int x=x0;x<=x1;x++)for(int z=z0;z<=z1;z++)tiles[{x,z}].push_back(i);return true;
 }
 size_t size()const{return marks.size();}
 bool advance(uint64_t id,uint64_t days,uint64_t axles,uint64_t rain){for(auto&m:marks)if(m.id==id)return increment(m.wear,days,axles,rain);return false;}
 bool maintain(uint64_t id){for(auto&m:marks)if(m.id==id)return repaint(m.wear);return false;}
 Sample at(P p,double footprint,bool isRoad,uint64_t road)const{
  Sample out;if(!isRoad||!road||!std::isfinite(p.x)||!std::isfinite(p.z)||std::max(std::abs(p.x),std::abs(p.z))>=1e7||!std::isfinite(footprint)||footprint<=0)return out;
  auto i=tiles.find({cell(p.x),cell(p.z)});if(i==tiles.end())return out;
  bool stop=false;for(auto j:i->second){const auto&m=marks[j];Sample c=evaluate(m,p,footprint,isRoad,road,preview);bool s=m.kind==Kind::Stop;
   if(c.coverage>0&&((s&&!stop)||((s==stop)&&(c.coverage>out.coverage||(c.coverage==out.coverage&&c.id<out.id))))){out=c;stop=s;}}
  return out;
 }
};
}
