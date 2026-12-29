#pragma once
#include "elements.hpp"
#include <array>
#include <vector>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <optional>
#include <cmath>
#include <algorithm>
#include <zlib.h>
namespace rugid_atom {
// Isolated immutable atom-ICON optical bank. No atomic/material optical
// constants or actual microscopic surfaces are implied by these art pages.
struct Sample{uint8_t nx,ny,rough,ao;};
inline constexpr const Element* element(unsigned z){return z>=1&&z<=118?&elements[z-1]:nullptr;}
inline constexpr unsigned Mips=5,Side=16,Texels=341,Payload=118*Texels*4;
inline constexpr unsigned offset(unsigned m){unsigned r=0;for(unsigned i=0;i<m;i++)r+=(Side>>i)*(Side>>i);return r;}
class Bank{
 std::vector<uint8_t> data_;
 static uint32_t u32(const uint8_t*p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
public:
 bool load(const char*path){
  std::ifstream f(path,std::ios::binary);if(!f)return false;
  std::array<uint8_t,28> h{};if(!f.read(reinterpret_cast<char*>(h.data()),h.size())||std::memcmp(h.data(),"RATEX1\0\0",8)||u32(h.data()+8)!=Side||u32(h.data()+12)!=118||u32(h.data()+16)!=Mips||u32(h.data()+20)!=Payload)return false;
  std::vector<uint8_t> v(Payload);if(!f.read(reinterpret_cast<char*>(v.data()),v.size())||f.peek()!=std::char_traits<char>::eof()||u32(h.data()+24)!=uint32_t(crc32(0,v.data(),v.size())))return false;
  data_.swap(v);return true;
 }
 size_t bytes()const{return data_.size();}
 bool live()const{return data_.size()==Payload;}
 std::optional<Sample> sample(unsigned z,unsigned x,unsigned y,unsigned mip)const{
  if(!live()||!element(z)||mip>=Mips)return std::nullopt;
  unsigned n=Side>>mip,at=((z-1)*Texels+offset(mip)+(y&(n-1))*n+(x&(n-1)))*4;
  return Sample{data_[at],data_[at+1],data_[at+2],data_[at+3]};
 }
};
// Educational identity and explicit nonreactive molecular graph.
// No reactions, bond formation/breakage inference, nuclear processes, physical
// energies, chemical kinetics, synthesis or atomistic prediction.
struct Atom{uint8_t z=0;int8_t authoredCharge=0;bool valid()const{return element(z)&&authoredCharge>=-3&&authoredCharge<=3&&int(z)-authoredCharge>=0;} unsigned electrons()const{return valid()?unsigned(int(z)-authoredCharge):0;}};
struct Bond{uint8_t a=0,b=0,order=1;};
struct Graph{
 std::vector<Atom> atoms; std::vector<Bond> bonds;
 bool valid()const{
  if(atoms.empty()||atoms.size()>64||bonds.size()>192)return false;
  for(auto a:atoms)if(!a.valid())return false;
  std::array<std::array<bool,64>,64> used{};
  for(auto b:bonds){if(b.a>=atoms.size()||b.b>=atoms.size()||b.a==b.b||b.order<1||b.order>3||used[b.a][b.b])return false;used[b.a][b.b]=used[b.b][b.a]=true;}return true;
 }
 std::optional<std::array<uint16_t,118>> composition()const{
  if(!valid())return std::nullopt;std::array<uint16_t,118> a{};for(auto x:atoms)a[x.z-1]++;return a;
 }
 std::optional<int> charge()const{if(!valid())return std::nullopt;int q=0;for(auto a:atoms)q+=a.authoredCharge;return q;}
 std::optional<double> standardFormulaWeight()const{if(!valid())return std::nullopt;double s=0;for(auto a:atoms){auto e=element(a.z);if(!e->weightKnown)return std::nullopt;s+=e->abridgedWeight;}return s;}
};
struct Vec {double x=0,y=0,z=0;Vec operator+(Vec b)const{return{x+b.x,y+b.y,z+b.z};}Vec operator-(Vec b)const{return{x-b.x,y-b.y,z-b.z};}Vec operator*(double s)const{return{x*s,y*s,z*s};}};
inline double len(Vec v){return std::sqrt(v.x*v.x+v.y*v.y+v.z*v.z);}
inline bool finite(Vec v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z)&&std::max({std::abs(v.x),std::abs(v.y),std::abs(v.z)})<=10000.;}
// Nonreactive authored display-space distance constraints, not a physical
// force field. Never changes graph/identity/charge. No bond inference.
struct Link{unsigned a,b;double rest;};
struct Pose{
 std::vector<Vec> v;std::vector<Link> constraints;
 bool valid()const{if(v.empty()||v.size()>64||constraints.size()>256)return false;for(auto x:v)if(!finite(x))return false;for(auto x:constraints)if(x.a>=v.size()||x.b>=v.size()||x.a==x.b||!std::isfinite(x.rest)||x.rest<.001||x.rest>100.)return false;return true;}
 double error()const{if(!valid())return -1;double r=0;for(auto l:constraints)r=std::max(r,std::abs(len(v[l.b]-v[l.a])-l.rest));return r;}
 Vec centroid()const{Vec p{};for(auto x:v)p=p+x;return p*(1./std::max<size_t>(1,v.size()));}
 bool relax(unsigned steps){if(!valid()||steps>128)return false;auto next=*this;for(unsigned i=0;i<steps;i++)for(auto c:constraints){auto d=next.v[c.b]-next.v[c.a];double l=len(d);if(!std::isfinite(l)||l<1e-12)return false;auto q=d*((l-c.rest)/l*.5);next.v[c.a]=next.v[c.a]+q;next.v[c.b]=next.v[c.b]-q;}if(!next.valid())return false;v.swap(next.v);return true;}
};
// Generic animation-space spring integration over explicitly authored fixed
// constraints: dimensionless unit masses, no true interatomic potentials,
// no chemical/physical energy or reaction prediction. Bounded steps.
struct ElasticDisplay {
 Pose shape;std::vector<Vec> velocity;
 bool valid()const{if(!shape.valid()||velocity.size()!=shape.v.size())return false;for(auto v:velocity)if(!finite(v))return false;return true;}
 bool acceleration(std::vector<Vec>& a)const{
  if(!valid())return false;a.assign(shape.v.size(),{});
  for(auto l:shape.constraints){auto d=shape.v[l.b]-shape.v[l.a];double r=len(d);if(r<1e-12||!std::isfinite(r))return false;auto force=d*((r-l.rest)/r*.5);a[l.a]=a[l.a]+force;a[l.b]=a[l.b]-force;}return true;
 }
 bool step(double dt){if(!valid()||!std::isfinite(dt)||dt<=0||dt>.05)return false;
  auto candidate=*this;std::vector<Vec>a,b;
  if(!candidate.acceleration(a))return false;
  for(size_t i=0;i<a.size();i++){candidate.velocity[i]=candidate.velocity[i]+a[i]*(dt*.5);candidate.shape.v[i]=candidate.shape.v[i]+candidate.velocity[i]*dt;}
  if(!candidate.acceleration(b))return false;
  for(size_t i=0;i<b.size();i++)candidate.velocity[i]=candidate.velocity[i]+b[i]*(dt*.5);
  if(!candidate.valid())return false;*this=std::move(candidate);return true;
 }
 double energy()const{if(!valid())return -1;double s=0;for(auto v:velocity){double r=len(v);s+=.5*r*r;}for(auto l:shape.constraints){double x=len(shape.v[l.b]-shape.v[l.a])-l.rest;s+=.25*x*x;}return s;}
 Vec momentum()const{Vec s{};for(auto v:velocity)s=s+v;return s;}
};

}
