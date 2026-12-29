#pragma once
// TexMat Differential Light Transport V0.1. Linear RGB, no display encoding in transport.
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <vector>
#include <stdexcept>
namespace texmat_dlt {
struct RGB {
 double r=0,g=0,b=0;
 double& operator[](size_t i){return i==0?r:i==1?g:b;}
 double operator[](size_t i)const{return i==0?r:i==1?g:b;}
 RGB operator+(RGB x)const{return {r+x.r,g+x.g,b+x.b};}
 RGB operator-(RGB x)const{return {r-x.r,g-x.g,b-x.b};}
 RGB operator*(double x)const{return {r*x,g*x,b*x};}
 RGB mul(RGB x)const{return {r*x.r,g*x.g,b*x.b};}
 double peak()const{return std::max({r,g,b});}
};
inline bool dltFinite(double x){uint64_t a;std::memcpy(&a,&x,8);return ((a>>52)&2047)!=2047;}
inline bool valid(RGB x,double ceiling=1){return dltFinite(x.r)&&dltFinite(x.g)&&dltFinite(x.b)&&x.r>=0&&x.g>=0&&x.b>=0&&x.peak()<=ceiling;}
inline double srgb(double u){return u<=.04045?u/12.92:std::pow((u+.055)/1.055,2.4);}
inline double linearDisplay(double u){return u<=.0031308?u*12.92:1.055*std::pow(u,1/2.4)-.055;}
struct Dir {double x=0,y=0,z=0;Dir operator+(Dir a)const{return {x+a.x,y+a.y,z+a.z};}Dir operator-(Dir a)const{return {x-a.x,y-a.y,z-a.z};}Dir operator*(double v)const{return {x*v,y*v,z*v};}double dot(Dir a)const{return x*a.x+y*a.y+z*a.z;}};
inline bool unit(Dir v,Dir& n){double l=v.dot(v);if(!dltFinite(l)||l<1e-18)return false;n=v*(1/std::sqrt(l));return true;}
struct Material {
 RGB diffuse{},specular{},transmitted{}; // normal-incidence energy fractions; sum <= 1 per channel
 double roughness=.5,ior=1.5;
 bool sane()const{
  if(!valid(diffuse)||!valid(specular)||!valid(transmitted)||!dltFinite(roughness)||roughness<0||roughness>1||!dltFinite(ior)||ior<1||ior>3)return false;
  for(int i=0;i<3;i++)if(diffuse[i]+specular[i]+transmitted[i]>1+1e-12)return false;
  return true;
 }
};
inline Material fromCooked(RGB albedo,double roughness,double wet,bool glass=false){
 if(!valid(albedo)||!dltFinite(roughness)||roughness<0||roughness>1||!dltFinite(wet)||wet<0||wet>1)throw std::invalid_argument("material");
 // A bounded, artistic optical calibration, not an OEM/spectral measurement.
 // Rain reduces diffuse return and lifts directional reflection; direct source unchanged.
 const double s=glass?.045:(.035+.085*wet)*(.55+.45*(1-roughness));
 Material m;
 m.roughness=std::max(.025,roughness*(1-.68*wet));m.ior=glass?1.52:1.45;
 m.specular={s,s,s};m.transmitted=glass?albedo*.72:RGB{};
 m.diffuse=albedo*(glass?.09:(1-s)*(1-.22*wet));
 if(!m.sane())throw std::logic_error("energy partition");
 return m;
}
struct Collision {RGB incident,diffuse,specular,transmitted,absorbed,delta,deltaDiffuse;Dir reflected,refracted;double roughness=0;bool totalInternal=false;};
inline bool collide(const Material& m, RGB in,Dir travel,Dir normal,bool fromInside,Collision& c){
 Dir I,N;if(!m.sane()||!valid(in,1e12)||!unit(travel,I)||!unit(normal,N))return false;
 if(I.dot(N)>0)N=N*(-1);
 double cosine=std::clamp(-I.dot(N),0.,1.);
 double eta=fromInside?m.ior:1/m.ior;
 double k=1-eta*eta*(1-cosine*cosine);
 const double grazing=std::pow(1-cosine,5);
 // Schlick redistribution of the transmissible component (not creation of energy).
 RGB s=m.specular+m.transmitted*(k<0?1:grazing),t=m.transmitted*(k<0?0:1-grazing);
 c={};c.incident=in;c.diffuse=in.mul(m.diffuse);c.specular=in.mul(s);c.transmitted=in.mul(t);
 c.absorbed=in-c.diffuse-c.specular-c.transmitted;
 c.delta=c.diffuse+c.specular+c.transmitted-in;c.deltaDiffuse=c.diffuse-in;
 c.reflected=I+N*(2*cosine);if(k>=0)c.refracted=I*eta+N*(eta*cosine-std::sqrt(k));
 c.roughness=m.roughness;c.totalInternal=k<0;return true;
}
// Exact IEEE binary32 cache storage. Relative deltas win only if decoding
// reproduces original bits at no greater cost; no error introduced by codec.
enum Code:uint8_t{Zero=0,Identity=1,Scalar=2,RGBAbsolute=3,SparseDelta=4};
struct CodecStats {std::array<size_t,5> records{};size_t bytes=0;};
struct Packed {
 std::vector<uint8_t> bytes;
 std::vector<uint32_t> offsets;
 CodecStats stats;
 static bool bits(float a,float b){uint32_t x,y;std::memcpy(&x,&a,4);std::memcpy(&y,&b,4);return x==y;}
 void pushFloat(float v){uint32_t x;std::memcpy(&x,&v,4);for(int i=0;i<4;i++)bytes.push_back(uint8_t(x>>(8*i)));}
 float getFloat(size_t& p)const{uint32_t x=0;for(int i=0;i<4;i++)x|=uint32_t(bytes.at(p++))<<(8*i);float v;std::memcpy(&v,&x,4);return v;}
 void add(RGB a){
  if(!valid(a,1.000000001))throw std::invalid_argument("coefficient");
  float v[3]={float(a.r),float(a.g),float(a.b)}; for(float& x:v)if(x==0)x=0;
  uint8_t mode=RGBAbsolute,mask=0;float d[3];bool exact=true;unsigned n=0;
  for(int i=0;i<3;i++){d[i]=v[i]-1.f;if(!bits(v[i],1.f)){mask|=1u<<i;n++;exact&=bits(1.f+d[i],v[i]);}}
  if(v[0]==0&&v[1]==0&&v[2]==0)mode=Zero;
  else if(n==0)mode=Identity;
  else if(bits(v[0],v[1])&&bits(v[0],v[2]))mode=Scalar;
  else if(exact&&n<=2)mode=SparseDelta;
  offsets.push_back(uint32_t(bytes.size()));bytes.push_back(mode);++stats.records[mode];
  if(mode==Scalar)pushFloat(v[0]);
  if(mode==RGBAbsolute)for(float x:v)pushFloat(x);
  if(mode==SparseDelta){bytes.push_back(mask);for(int i=0;i<3;i++)if(mask&(1<<i))pushFloat(d[i]);}
  stats.bytes=bytes.size()+offsets.size()*sizeof(uint32_t);
 }
 void seal(){std::vector<uint8_t>(bytes).swap(bytes);std::vector<uint32_t>(offsets).swap(offsets);}
 RGB get(size_t i)const{
  size_t p=offsets.at(i);unsigned mode=bytes.at(p++);
  if(mode==Zero)return {};if(mode==Identity)return {1,1,1};
  if(mode==Scalar){float v=getFloat(p);return {v,v,v};}
  if(mode==SparseDelta){unsigned mask=bytes.at(p++);RGB x{1,1,1};for(int j=0;j<3;j++)if(mask&(1<<j))x[j]=float(1.f+getFloat(p));return x;}
  RGB x;for(int j=0;j<3;j++)x[j]=getFloat(p);return x;
 }
};
}
