#pragma once
#include <array>
#include <algorithm>
#include <queue>
#include <map>
#include <set>
#include <vector>
#include <cstdint>
#include <cmath>
#include <cstring>
#include <fstream>
#include <zlib.h>
namespace jeep_wave06 {
struct V { double x{},y{},z{}; V operator+(V b)const{return{x+b.x,y+b.y,z+b.z};} V operator-(V b)const{return{x-b.x,y-b.y,z-b.z};} };
inline V cross(V a,V b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline double dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline double norm(V a){return std::sqrt(dot(a,a));}
using Tri=std::array<uint16_t,3>;
struct D {V pivot; std::vector<V> v; std::vector<Tri> t; double volume{}; uint8_t admission=0; };
struct Set { std::array<D,2> doors; bool loaded=false; };
inline uint32_t U(const uint8_t*p){return uint32_t(p[0])|uint32_t(p[1])<<8|uint32_t(p[2])<<16|uint32_t(p[3])<<24;}
inline uint16_t H(const uint8_t*p){return uint16_t(p[0])|uint16_t(p[1])<<8;}
inline double F(const uint8_t*p){uint32_t n=U(p);float f;std::memcpy(&f,&n,sizeof(f));return f;}
inline bool hash(const uint8_t*p,const char*s){auto nib=[](char s){return uint8_t(s<='9'?s-'0':s-'a'+10);};for(size_t j=0;j<32;j++)if(p[j]!=(nib(s[j*2])<<4|nib(s[j*2+1])))return false;return true;}
inline constexpr const char* MASTER="3c43a6b0b754698429af398ff81fbe5a54c888552b0e766d6bd4411eca375897";
inline constexpr const char* SOURCE="ef59bd03b083803d3d04fb4f1ed19fe19200c4dee6da0de1147690fabed4928b";
inline constexpr uint32_t PAYLOAD_CRC=0x9e598cfau;
inline bool valid(D&d){
 if(d.admission!=0||d.v.size()!=48||d.t.size()!=92)return false;
 std::set<std::array<double,3>> pts;
 for(auto p:d.v)if(!std::isfinite(p.x)||!std::isfinite(p.y)||!std::isfinite(p.z)||!pts.insert({p.x,p.y,p.z}).second)return false;
 struct edge {int count{},orient{};};
 std::map<std::pair<uint16_t,uint16_t>,edge> es;
 std::set<Tri> ts;std::array<std::vector<uint16_t>,48> adjacency;
 d.volume=0;
 for(auto tr:d.t){
  for(auto i:tr)if(i>=48)return false;
  auto sorted=tr;std::sort(sorted.begin(),sorted.end());if(sorted[0]==sorted[1]||sorted[1]==sorted[2]||!ts.insert(sorted).second)return false;
  V a=d.v[tr[0]],b=d.v[tr[1]],c=d.v[tr[2]];if(norm(cross(b-a,c-a))<=2e-12)return false;
  d.volume+=dot(a,cross(b,c))/6;
  for(int i=0;i<3;i++){uint16_t a=tr[i],b=tr[(i+1)%3];auto&e=es[std::minmax(a,b)];++e.count;e.orient+=(a<b?1:-1);adjacency[a].push_back(b);adjacency[b].push_back(a);}
 }
 if(es.size()!=138||!(d.volume>.004&&d.volume<.005))return false;
 for(auto&v:es)if(v.second.count!=2||v.second.orient!=0)return false;
 std::set<uint16_t> seen{0};std::queue<uint16_t> q;q.push(0);while(!q.empty()){auto v=q.front();q.pop();for(auto w:adjacency[v])if(seen.insert(w).second)q.push(w);}
 return seen.size()==48;
}
inline bool load(Set&out,const std::vector<uint8_t>&bytes){
 constexpr size_t header=84, per=20+48*12+92*6, all=header+2*per;
 if(bytes.size()!=all||std::memcmp(bytes.data(),"JDCL001\0",8)||!hash(bytes.data()+8,MASTER)||!hash(bytes.data()+40,SOURCE)||U(bytes.data()+72)!=2||U(bytes.data()+76)!=2*per||U(bytes.data()+80)!=PAYLOAD_CRC||crc32(0,bytes.data()+header,2*per)!=PAYLOAD_CRC)return false;
 Set pending;
 for(uint16_t side=0;side<2;side++){
  const auto*p=bytes.data()+header+side*per;auto&d=pending.doors[side];
  if(p[0]!=side||p[1]!=0||H(p+2)!=48||H(p+4)!=92||H(p+6)!=0)return false;
  d.pivot={F(p+8),F(p+12),F(p+16)};d.admission=p[1];
  if(!(d.pivot.x>.39&&d.pivot.x<.41&&d.pivot.y>.76&&d.pivot.y<.78&&(side?d.pivot.z>.73:d.pivot.z<-.73)))return false;
  for(size_t i=0;i<48;i++){auto v=p+20+i*12;d.v.push_back({F(v),F(v+4),F(v+8)});}
  for(size_t i=0;i<92;i++){auto t=p+20+48*12+i*6;d.t.push_back({H(t),H(t+2),H(t+4)});}
  if(!valid(d))return false;
 }
 pending.loaded=true;out=std::move(pending);return true;
}
inline V preview(D const& d,size_t i,double positive,unsigned side){ // Pure geometry diagnostic; NOT operational actuation.
  const double a=side?-positive:positive,c=std::cos(a),s=std::sin(a);V p=d.v.at(i)-d.pivot;return d.pivot+V{p.x*c-p.z*s,p.y,p.x*s+p.z*c};
}
struct State{double q=0;};
inline bool tryOperational(State&state,const Set&asset,unsigned side,double q) {
 // This delivered sidecar intentionally has no admission state other than HOLD. It cannot open
 // a door in the title or authorize unknown body/occupant sweeps.
 if(!asset.loaded||side>1||!std::isfinite(q)||q<0||q>42*std::acos(-1.0)/180)return false;
 if(asset.doors[side].admission!=0||q!=0)return false;
 state.q=0;return true;
}
}
