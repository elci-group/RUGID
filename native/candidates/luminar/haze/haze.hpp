#pragma once
// HAZE v0.1 — finite path radiance and extinction; SI metres, inverse metres, linear RGB.
// No screen-locked texture or stochastic frame noise. All density queries use world metres.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>
#include <stdexcept>
#include <thread>
namespace haze {
using RGB=std::array<float,3>;
struct Vec{double x=0,y=0,z=0;
 Vec operator+(Vec b)const{return{x+b.x,y+b.y,z+b.z};}
 Vec operator-(Vec b)const{return{x-b.x,y-b.y,z-b.z};}
 Vec operator*(double t)const{return{x*t,y*t,z*t};}
 double dot(Vec b)const{return x*b.x+y*b.y+z*b.z;}
 double len()const{return std::sqrt(dot(*this));}
 Vec norm()const{double l=len();return l>0?*this*(1/l):Vec{};}
};
inline bool finite(Vec v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}
inline double smooth(double x){x=std::clamp(x,0.,1.);return x*x*(3-2*x);}
inline double lerp(double a,double b,double t){return a+(b-a)*t;}
inline uint32_t hash(uint32_t x){x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;x^=x>>16;return x;}
inline double value(int64_t x,int64_t y,int64_t z,uint32_t seed){
 return (hash(uint32_t(x)*0x9e3779b9u ^ uint32_t(y)*0x85ebca6bu ^ uint32_t(z)*0xc2b2ae35u ^ seed)&0xffffffu)/16777215.;
}
inline double noise(Vec p,uint32_t seed){
 // Coordinates validated and bounded before the field is built. Period is defined on 32-bit lattice IDs.
 auto x=int64_t(std::floor(p.x)),y=int64_t(std::floor(p.y)),z=int64_t(std::floor(p.z));
 double u=smooth(p.x-x),v=smooth(p.y-y),w=smooth(p.z-z);
 double a=lerp(value(x,y,z,seed),value(x+1,y,z,seed),u),b=lerp(value(x,y+1,z,seed),value(x+1,y+1,z,seed),u);
 double c=lerp(value(x,y,z+1,seed),value(x+1,y,z+1,seed),u),d=lerp(value(x,y+1,z+1,seed),value(x+1,y+1,z+1,seed),u);
 return lerp(lerp(a,b,v),lerp(c,d,v),w);
}
struct Medium{
 float extinction=0,albedo=1,g=0;
 RGB wavelength{1,1,1};
};
struct Plume{
 Vec origin{},radius{1,1,1},velocity{};double birth=0,life=1;
 float peak=0; // m^-1, max at centre before lifetime decay
};
struct Weather{
 bool enabled=false;
 uint32_t seed=1057;
 double time=0,ground=0;Vec wind{};
 float visibilityM=50000,humidity=.55f,pm25=0,blackCarbonFraction=.08f;
 float fogStrength=0,fogScaleM=20,noiseStrength=.35f;
 float cloudCover=0,cloudBaseM=500,cloudDepthM=350,cloudExtinction=.025f;
 float smokeStrength=1; // global multiplier, no smoke unless a plume exists
 std::vector<Plume> plumes;
};
struct Light{
 RGB ambient{.34f,.39f,.45f}; // normalized incident diffuse radiance (linear display-reference domain)
 RGB directional{.025f,.023f,.018f}; // directional irradiance / 4pi in same exposure domain
 Vec towardSource{0,1,0};
};
struct PointLight{
 Vec pos{};RGB intensity{};float radius=1,range=40;
};
struct Config{
 int tile=32,slices=48,maxX=64,maxY=36,substeps=2,workers=6;
 float nearZ=.75f,farZ=4000; // camera-forward Z, not Euclidean length
 size_t maxBytes=4u*1024u*1024u;
};
struct Camera{
 Vec eye{},forward{0,0,1},right{1,0,0},up{0,1,0};
 int width=0,height=0;float cx=0,cy=0,focus=0;
};
struct Sample{RGB T{1,1,1},L{0,0,0};};
struct Stats{size_t bytes=0,cells=0,evaluations=0,pixels=0,changed=0,skyPixels=0,invalidDepth=0;int nx=0,ny=0,nz=0;};
inline bool in(double a,double lo,double hi){return std::isfinite(a)&&a>=lo&&a<=hi;}
inline bool vecbound(Vec a,double lim){return in(a.x,-lim,lim)&&in(a.y,-lim,lim)&&in(a.z,-lim,lim);}
inline bool validRGB(RGB v,float lim){return std::all_of(v.begin(),v.end(),[&](float f){return in(f,0,lim);});}
inline bool valid(const Weather&w,const Light&l,const std::vector<PointLight>&p){
 if(!in(w.time,-1e8,1e8)||!in(w.ground,-1e6,1e6)||!vecbound(w.wind,150)||!in(w.visibilityM,10,1e6)||!in(w.humidity,0,1)||!in(w.pm25,0,5000)||!in(w.blackCarbonFraction,0,1)||!in(w.fogStrength,0,1)||!in(w.fogScaleM,.5,500)||!in(w.noiseStrength,0,1)||!in(w.cloudCover,0,1)||!in(w.cloudBaseM,0,20000)||!in(w.cloudDepthM,1,4000)||!in(w.cloudExtinction,0,1)||!in(w.smokeStrength,0,4)||w.plumes.size()>32||p.size()>16)return false;
 if(!validRGB(l.ambient,10)||!validRGB(l.directional,10)||!finite(l.towardSource)||!in(l.towardSource.len(),.99,1.01))return false;
 for(auto&q:w.plumes)if(!vecbound(q.origin,1e8)||!vecbound(q.velocity,150)||!in(q.radius.x,.5,5000)||!in(q.radius.y,.5,5000)||!in(q.radius.z,.5,5000)||!in(q.birth,-1e8,1e8)||!in(q.life,.01,86400)||!in(q.peak,0,3))return false;
 for(auto&q:p)if(!vecbound(q.pos,1e8)||!validRGB(q.intensity,1e5)||!in(q.radius,.05,100)||!in(q.range,q.radius,500))return false;
 return true;
}
// MOR convention here explicitly uses 5% beam transmission, independent of human contrast threshold.
inline double betaFromVisibility(double metres){return -std::log(.05)/metres;}
inline double humidityGain(double rh){return 1.+2.7*std::pow(std::clamp((rh-.4)/.6,0.,1.),2.3);}
inline double phase(double g,double c){ // 4pi times normalized HG, g positive = forward scattering
 return (1-g*g)/std::pow(std::max(1e-8,1+g*g-2*g*std::clamp(c,-1.,1.)),1.5);
}
struct Coeff{RGB ext{},inScatter{};};
inline Coeff field(const Weather&w,const Light&l,const std::vector<PointLight>&lights,Vec pos,Vec ray){
 Coeff o{};const Vec adv=pos-w.wind*w.time;const double h=std::max(0.,pos.y-w.ground);
 double n=w.noiseStrength>0?(noise(adv*(1./48),w.seed)*.72+noise(adv*(1./13),w.seed^10939)*.28):.5;
 double variation=1+w.noiseStrength*(n-.5)*1.5;
 double fog=betaFromVisibility(w.visibilityM)*w.fogStrength*std::exp(-h/w.fogScaleM)*variation;
 double base=betaFromVisibility(w.visibilityM)*(1-w.fogStrength)*std::exp(-h/850.)*variation;
 // EPA IMPROVE-style mass extinction dimensions: µg/m³ × m²/g × 1e-6 = m^-1.
 // Bulk mixture coefficient assumptions not an air-quality model or London measurements.
 double pm=w.pm25*1e-6*std::exp(-h/90.)*variation;
 double aerosol=pm*(1-w.blackCarbonFraction)*4.*humidityGain(w.humidity);
 double soot=pm*w.blackCarbonFraction*10.;
 double cloud=0;
 if(w.cloudCover>0&&h>w.cloudBaseM&&h<w.cloudBaseM+w.cloudDepthM){
   double height=(h-w.cloudBaseM)/w.cloudDepthM;
   double f=smooth(height*8)*smooth((1-height)*8);
   double a=noise(adv*(1./220),w.seed^0x8ad89u);double mask=smooth((a-(1-w.cloudCover))/.22+.5);
   cloud=w.cloudExtinction*mask*f;
 }
 double smoke=0;
 for(const auto&p:w.plumes){
   double age=w.time-p.birth;if(age<0||age>=p.life)continue;
   Vec q=pos-(p.origin+(p.velocity+w.wind)*age);
   double inflate=1+.012*age;
   double r2=(q.x*q.x/(p.radius.x*p.radius.x)+q.y*q.y/(p.radius.y*p.radius.y)+q.z*q.z/(p.radius.z*p.radius.z))/(inflate*inflate);
   if(r2<1){double f=(1-r2);smoke+=p.peak*f*f*std::pow(1-age/p.life,2)*w.smokeStrength*(.7+.6*noise(adv*(1./6),w.seed^0x4451u));}
 }
 // Local light is a separate incident field, not emission smeared from the framebuffer.
 RGB local{};for(auto&p:lights){
  Vec v=p.pos-pos;double dis=v.len();if(dis>=p.range)continue;
  double cut=1-smooth((dis-p.range*.70)/(p.range*.30));
  double fac=cut/(dis*dis+p.radius*p.radius)*std::min(4.,phase(.35,ray.dot(v.norm())));
  for(int k=0;k<3;k++)local[k]+=float(p.intensity[k]*fac);
 }
 const double mu=ray.dot(l.towardSource);
 auto add=[&](double e,double albedo,double g,RGB wave){
   if(e<=0)return;
   double hg=std::min(12.,phase(g,mu)); // exposure guard; exact HG used within supported range
   for(int k=0;k<3;k++){double s=e*wave[k];o.ext[k]+=float(s);o.inScatter[k]+=float(s*albedo*(l.ambient[k]+l.directional[k]*hg+local[k]));}
 };
 add(base,.93,.48,{.92f,1,1.13f});
 add(fog,.995,.76,{1,1,1});
 add(aerosol,.97,.64,{.87f,1,1.16f});
 add(soot,.18,.40,{.96f,1,1.05f});
 add(smoke,.47,.5,{.91f,1,1.23f});
 add(cloud,.999,.81,{1,1,1});
 return o;
}
// Exact solution for constant coefficients over one segment, cumulative front-to-back.
inline Sample step(Sample in,const Coeff&c,double ds){
 for(int k=0;k<3;k++){
   double e=c.ext[k],q=std::max(0.,ds)*e;
   double t=std::exp(-q),one=-std::expm1(-q),s=e>1e-15?c.inScatter[k]/e*one:c.inScatter[k]*ds;
   in.L[k]+=float(in.T[k]*s);in.T[k]*=float(t);
 }return in;
}
inline Sample mix(const Sample&a,const Sample&b,float t){
 Sample r;for(int k=0;k<3;k++){
  r.T[k]=a.T[k]+(b.T[k]-a.T[k])*t;r.L[k]=a.L[k]+(b.L[k]-a.L[k])*t;
 }return r;
}
inline Sample depthMix(const Sample&a,const Sample&b,float f){
 Sample r;
 for(int k=0;k<3;k++){
  if(a.T[k]<1e-12f){r.T[k]=a.T[k]+(b.T[k]-a.T[k])*f;r.L[k]=a.L[k]+(b.L[k]-a.L[k])*f;continue;}
  double end=std::clamp(double(b.T[k]/a.T[k]),1e-20,1.);
  double t=(1-end<.035)?(1-(1-end)*f):std::pow(end,f);
  r.T[k]=float(a.T[k]*t);
  double one=1-end;double frac=one>1e-5?(1-t)/one:f;
  r.L[k]=float(a.L[k]+(b.L[k]-a.L[k])*frac);
 }return r;
}
inline float srgbDecode(unsigned c){double s=c/255.;return float(s<=.04045?s/12.92:std::pow((s+.055)/1.055,2.4));}
struct LUT{
 std::array<float,256> lin{};std::array<uint8_t,4097> srgb{};
 LUT(){for(unsigned i=0;i<256;i++)lin[i]=srgbDecode(i);for(unsigned i=0;i<=4096;i++){double x=i/4096.;srgb[i]=uint8_t(std::lround(255*(x<=.0031308?12.92*x:1.055*std::pow(x,1/2.4)-.055)));}}
 uint8_t encode(float a)const{return srgb[unsigned(std::clamp(a,0.f,1.f)*4096+.5f)];}
};
inline const LUT& lut(){static const LUT v;return v;}
inline uint32_t composite(uint32_t p,const Sample&s){
 if(s.T==RGB{1,1,1}&&s.L==RGB{0,0,0})return p;
 uint32_t q=p&0xff000000u;
 for(int k=0;k<3;k++)q|=uint32_t(lut().encode(lut().lin[(p>>(8*k))&255u]*s.T[k]+s.L[k]))<<(8*k);
 return q;
}
class Volume{
 Camera cam{};Config cfg{};int nx=0,ny=0,nz=0;
 std::vector<float> z;
 std::vector<Sample> cells;
 const Sample& at(int x,int y,int k)const{return cells[(size_t(y)*nx+x)*nz+k];}
 Vec rayAt(double x,double y)const{return cam.forward+cam.right*((x-cam.cx)/cam.focus)-cam.up*((y-cam.cy)/cam.focus);}
 static bool cameraValid(const Camera&c){
   return c.width>0&&c.height>0&&c.width<=8192&&c.height<=8192&&in(c.focus,.1,1e6)&&in(c.cx,-1e4,1e4)&&in(c.cy,-1e4,1e4)&&vecbound(c.eye,1e8)&&in(c.forward.len(),.999,1.001)&&in(c.right.len(),.999,1.001)&&in(c.up.len(),.999,1.001)&&std::abs(c.forward.dot(c.right))<.005&&std::abs(c.forward.dot(c.up))<.005&&std::abs(c.right.dot(c.up))<.005;
 }
public:
 Stats stats{};
 bool build(const Camera& c,const Weather&w,const Light&l,const std::vector<PointLight>&p,const Config&g={}){
  stats={};std::vector<Sample>().swap(cells);std::vector<float>().swap(z);nx=ny=nz=0;
  if(!w.enabled)return true;
  if(!cameraValid(c)||!valid(w,l,p)||g.tile<8||g.tile>128||g.slices<8||g.slices>96||g.maxX<2||g.maxY<2||g.maxX>128||g.maxY>128||g.substeps<1||g.substeps>8||g.workers<1||g.workers>8||!in(g.nearZ,.01,10)||!in(g.farZ,g.nearZ+1,20000))return false;
  int xx=std::min(g.maxX,(c.width+g.tile-1)/g.tile+1),yy=std::min(g.maxY,(c.height+g.tile-1)/g.tile+1),zz=g.slices+1;
  size_t bytes=size_t(xx)*yy*zz*sizeof(Sample)+zz*sizeof(float);
  if(bytes>g.maxBytes)return false;
  cam=c;cfg=g;nx=xx;ny=yy;nz=zz;z.resize(nz);cells.resize(size_t(nx)*ny*nz);
  z[0]=0;double factor=std::log(g.farZ/g.nearZ);for(int i=1;i<nz;i++)z[i]=float(g.nearZ*std::exp(factor*(i-1)/(nz-2)));z.back()=g.farZ;
  auto buildBand=[&](int y0,int y1){for(int y=y0;y<y1;y++)for(int x=0;x<nx;x++){
   Vec r=rayAt(double(x)*c.width/(nx-1),double(y)*c.height/(ny-1)),dir=r.norm();double stretch=r.len();Sample s;
   size_t off=(size_t(y)*nx+x)*nz;cells[off]=s;
   for(int k=1;k<nz;k++){
    double a=z[k-1],b=z[k],ds=(b-a)/g.substeps;
    for(int j=0;j<g.substeps;j++){Vec q=c.eye+r*(a+ds*(j+.5));s=step(s,field(w,l,p,q,dir),ds*stretch);}
    cells[off+k]=s;
   }
  }};
  {std::vector<std::thread> ts;for(int i=1;i<g.workers;i++)ts.emplace_back(buildBand,ny*i/g.workers,ny*(i+1)/g.workers);buildBand(0,ny/g.workers);for(auto& t:ts)t.join();}
  stats.evaluations=size_t(nx)*ny*(nz-1)*g.substeps;
  stats.bytes=cells.capacity()*sizeof(Sample)+z.capacity()*sizeof(float);if(stats.bytes>g.maxBytes){std::vector<Sample>().swap(cells);std::vector<float>().swap(z);stats={};return false;}stats.cells=cells.size();stats.nx=nx;stats.ny=ny;stats.nz=nz;return true;
 }
 Sample lookup(float x,float y,float depthZ)const{
  if(cells.empty()||depthZ<=0)return {};
  float gx=std::clamp(x/cam.width*(nx-1),0.f,float(nx-1)),gy=std::clamp(y/cam.height*(ny-1),0.f,float(ny-1));
  int ix=std::min(nx-2,int(gx)),iy=std::min(ny-2,int(gy));float u=gx-ix,v=gy-iy;
  float d=std::min(depthZ,z.back());
  int k=std::clamp(int(std::upper_bound(z.begin(),z.end(),d)-z.begin())-1,0,nz-2);
  float dz=(d-z[k])/(z[k+1]-z[k]);
  // Interpolate four integrated rays at matching physical depth; not blurred object colours.
  Sample a=mix(mix(at(ix,iy,k),at(ix+1,iy,k),u),mix(at(ix,iy+1,k),at(ix+1,iy+1,k),u),v);
  Sample b=mix(mix(at(ix,iy,k+1),at(ix+1,iy,k+1),u),mix(at(ix,iy+1,k+1),at(ix+1,iy+1,k+1),u),v);
  return depthMix(a,b,dz);
 }
 // Geometry buffer convention: reciprocal forward-Z in metres, depth 0 is Astral sky.
 // Sky path clipped to farZ; extra haze only, not atmospheric baseline model.
 bool apply(uint32_t* rgba,const float* invZ,size_t len){
  if(cells.empty())return true;
  if(!rgba||!invZ||len!=size_t(cam.width)*cam.height)return false;
  stats.pixels=stats.changed=stats.skyPixels=stats.invalidDepth=0;
  std::array<Stats,8> band{};auto composeBand=[&](int i){auto &b=band[i];for(int y=cam.height*i/cfg.workers;y<cam.height*(i+1)/cfg.workers;y++)for(int x=0;x<cam.width;x++){
   size_t k=size_t(y)*cam.width+x;float d=invZ[k],depthZ;
   if(d==0){depthZ=cfg.farZ;b.skyPixels++;}
   else if(d>0&&std::isfinite(d))depthZ=1/d;
   else{b.invalidDepth++;continue;}
   Sample s=lookup(x+.5f,y+.5f,depthZ);
   uint32_t old=rgba[k],v=composite(old,s);rgba[k]=v;b.pixels++;b.changed+=v!=old;
  }};
  {std::vector<std::thread> ts;for(int i=1;i<cfg.workers;i++)ts.emplace_back(composeBand,i);composeBand(0);for(auto&t:ts)t.join();}
  for(int i=0;i<cfg.workers;i++){stats.pixels+=band[i].pixels;stats.changed+=band[i].changed;stats.skyPixels+=band[i].skyPixels;stats.invalidDepth+=band[i].invalidDepth;}return true;
 }
 const std::vector<Sample>& data()const{return cells;}
 const std::vector<float>& sliceDepths()const{return z;}
};
} // namespace haze
