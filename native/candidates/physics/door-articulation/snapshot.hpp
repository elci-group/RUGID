#pragma once
#include "door.hpp"
#include <map>
namespace teef_door {
// Stable little-endian binary64 records. FNV-1a is a corruption/replay check,
// not cryptographic authenticity. Canonical version 1; validated before commit.
inline void put64(std::vector<uint8_t>&b,uint64_t v){for(int j=0;j<8;++j)b.push_back(uint8_t(v>>(8*j)));}
inline uint64_t get64(const std::vector<uint8_t>&b,size_t&off){if(off>b.size()||b.size()-off<8)throw std::runtime_error("short record");uint64_t n=0;for(int i=0;i<8;i++)n|=uint64_t(b[off++])<<(8*i);return n;}
inline void putD(std::vector<uint8_t>&b,double d){static_assert(sizeof(double)==8&&std::numeric_limits<double>::is_iec559);uint64_t n;std::memcpy(&n,&d,8);put64(b,n);}
inline double getD(const std::vector<uint8_t>&b,size_t&off){uint64_t n=get64(b,off);double d;std::memcpy(&d,&n,8);return d;}
inline void putV(std::vector<uint8_t>&b,Vec v){putD(b,v.x);putD(b,v.y);putD(b,v.z);}
inline Vec getV(const std::vector<uint8_t>&b,size_t&off){return{getD(b,off),getD(b,off),getD(b,off)};}
inline uint64_t hash(const std::vector<uint8_t>&b,size_t length=SIZE_MAX){uint64_t h=14695981039346656037ULL;for(size_t j=0;j<std::min(length,b.size());++j){h^=b[j];h*=1099511628211ULL;}return h;}
inline uint64_t specFingerprint(const Spec&s){
 std::vector<uint8_t>b;put64(b,s.id);put64(b,uint8_t(s.kind));putV(b,s.pivot);putV(b,s.axis);putV(b,s.plugAxis);putV(b,s.centerOfMass);
 for(double x:{s.maxQ,s.mass,s.inertia,s.actuation,s.staticResistance,s.dynamicResistance,s.damping,s.maxVelocity,s.plugOffset,s.plugDistance,s.latchWindow,s.latchSpeed,s.dentYieldJ,s.hingeYieldJ,s.latchYieldJ})putD(b,x);
 put64(b,s.detents.size());for(auto d:s.detents){putD(b,d.q);putD(b,d.hold);putD(b,d.width);}
 put64(b,s.leaves.size());for(auto l:s.leaves){putV(b,l.c);putV(b,l.h);for(auto v:l.axis)putV(b,v);}return hash(b);
}
inline constexpr uint64_t Magic=0x3152454554444f44ULL; // fixed LE marker, distinct from existing title snapshots.
inline std::vector<uint8_t> encode(const Spec&s,const State&st){
 if(!s.valid()||!st.valid(s))throw std::invalid_argument("bad door state");
 std::vector<uint8_t>b;put64(b,Magic);put64(b,specFingerprint(s));put64(b,st.id);put64(b,st.tick);put64(b,st.contacts);
 for(double x:{st.q,st.v,st.dent,st.paint,st.guide,st.latchDamage})putD(b,x);
 putV(b,st.dentPoint);putV(b,st.dentDir);put64(b,(st.latched?1:0)|(st.jammed?2:0));put64(b,hash(b));return b;
}
inline bool decode(const Spec&s,const std::vector<uint8_t>&b,State&st){
 try{
  if(!s.valid()||b.size()!=152)return false;
  size_t off=0;if(get64(b,off)!=Magic||get64(b,off)!=specFingerprint(s))return false;
  State p;p.id=get64(b,off);p.tick=get64(b,off);p.contacts=get64(b,off);
  p.q=getD(b,off);p.v=getD(b,off);p.dent=getD(b,off);p.paint=getD(b,off);p.guide=getD(b,off);p.latchDamage=getD(b,off);p.dentPoint=getV(b,off);p.dentDir=getV(b,off);
  auto flags=get64(b,off);if(flags>3)return false;p.latched=flags&1;p.jammed=flags&2;
  if(get64(b,off)!=hash(b,b.size()-8)||!p.valid(s)||off!=b.size())return false;
  st=p;return true;
 }catch(...){return false;}
}
// Sparse world delta. Only changed records included; stable base hash+target
// bytes authenticated at record level (corruption check). No silent ID changes.
using Registry=std::map<uint64_t,Spec>;
using World=std::map<uint64_t,State>;
struct Delta{uint64_t id,baseHash;std::vector<uint8_t> record;};
inline std::vector<Delta> diff(const Registry&r,const World&a,const World&b){
 if(r.size()!=a.size()||a.size()!=b.size())throw std::invalid_argument("world size");
 std::vector<Delta>d;for(auto&[id,s]:r){auto x=encode(s,a.at(id));auto y=encode(s,b.at(id));if(x!=y)d.push_back({id,hash(x),std::move(y)});}return d;
}
inline bool apply(const Registry&r,World&w,const std::vector<Delta>&d){
 if(r.size()!=w.size()||d.size()>r.size())return false;
 World p=w;uint64_t last=0;
 try{for(auto&[id,s]:r)if(!s.valid()||!p.at(id).valid(s))return false;
 for(auto&x:d){
  if(x.id<=last)return false;
  last=x.id;auto&s=r.at(x.id);auto&before=p.at(x.id);State after;
  if(hash(encode(s,before))!=x.baseHash||!decode(s,x.record,after)||after.tick<=before.tick)return false;
  before=after;
 }}catch(...){return false;}
 w=std::move(p);return true;
}
}
