#pragma once
#include "roadkill.hpp"
namespace teef_roadlife {
using Bytes=std::vector<uint8_t>;
inline void put(Bytes&b,uint64_t x,unsigned n){for(unsigned i=0;i<n;i++)b.push_back(uint8_t(x>>(8*i)));}
inline void fput(Bytes&b,double x){uint64_t u;static_assert(sizeof x==sizeof u);memcpy(&u,&x,8);put(b,u,8);}
inline void vput(Bytes&b,Vec x){fput(b,x.x);fput(b,x.y);fput(b,x.z);}
inline uint64_t fingerprint(const Bytes& b){uint64_t h=14695981039346656037ull;for(auto x:b){h^=x;h*=1099511628211ull;}return h;}
struct Read{
 const Bytes&b;size_t at=0;
 uint64_t get(unsigned n){if(n>8||at+n>b.size())throw std::runtime_error("truncated");uint64_t x=0;for(unsigned i=0;i<n;i++)x|=uint64_t(b[at++])<<(8*i);return x;}
 double f(){uint64_t u=get(8);double x;memcpy(&x,&u,8);if(!std::isfinite(x))throw std::runtime_error("non-finite");return x;}
 Vec v(){return {f(),f(),f()};}
};
inline Bytes encodeAnimal(const Animal&a){
 Bytes b;for(uint64_t n:{a.id,a.birth,a.event,a.impactTick,a.clearTick,a.lastTick,a.lastContactTick})put(b,n,8);put(b,a.cell,4);put(b,unsigned(a.kind),1);put(b,unsigned(a.life),1);for(Vec v:{a.p,a.v,a.compressionAxis})vput(b,v);for(double n:{a.yaw,a.roll,a.rollSpeed,a.compression,a.compressSpeed,a.settledEnergy})fput(b,n);return b;
}
inline Animal decodeAnimal(Read&r){Animal a;a.id=r.get(8);a.birth=r.get(8);a.event=r.get(8);a.impactTick=r.get(8);a.clearTick=r.get(8);a.lastTick=r.get(8);a.lastContactTick=r.get(8);a.cell=r.get(4);a.kind=Species(r.get(1));a.life=Life(r.get(1));a.p=r.v();a.v=r.v();a.compressionAxis=r.v();a.yaw=r.f();a.roll=r.f();a.rollSpeed=r.f();a.compression=r.f();a.compressSpeed=r.f();a.settledEnergy=r.f();return a;}
inline Bytes encodeCell(const Cell&c){Bytes b;put(b,c.id,4);vput(b,c.roadCenter);fput(b,c.trafficPerHour);for(double v:c.habitat)fput(b,v);fput(b,c.exposure);fput(b,c.cleanupFactor);put(b,unsigned(c.mode),1);return b;}
inline Cell decodeCell(Read&r){Cell c;c.id=r.get(4);c.roadCenter=r.v();c.trafficPerHour=r.f();for(auto&v:c.habitat)v=r.f();c.exposure=r.f();c.cleanupFactor=r.f();c.mode=Authority(r.get(1));return c;}
inline Bytes encodeEvent(const Event&e){Bytes b;for(uint64_t n:{e.id,e.animal,e.vehicle,e.tick})put(b,n,8);put(b,e.cell,4);put(b,unsigned(e.kind),1);put(b,unsigned(e.source),1);for(Vec v:{e.position,e.normal,e.impulseOnVehicle})vput(b,v);fput(b,e.energyBefore);fput(b,e.energyAfter);return b;}
inline Event decodeEvent(Read&r){Event e;e.id=r.get(8);e.animal=r.get(8);e.vehicle=r.get(8);e.tick=r.get(8);e.cell=r.get(4);e.kind=Species(r.get(1));e.source=Authority(r.get(1));e.position=r.v();e.normal=r.v();e.impulseOnVehicle=r.v();e.energyBefore=r.f();e.energyAfter=r.f();return e;}
inline void append(Bytes&b,const Bytes&a){b.insert(b.end(),a.begin(),a.end());}
inline Bytes snapshot(const World&w){
 Bytes b;for(char c:"RKCAN002")if(c)b.push_back(uint8_t(c));put(b,w.seed,8);put(b,w.now,8);put(b,w.lastMinute,8);put(b,w.cells.size(),4);put(b,w.animals.size(),4);put(b,w.events.size(),4);
 for(auto&v:w.cells)append(b,encodeCell(v.second));for(auto&v:w.animals)append(b,encodeAnimal(v.second));for(auto&e:w.events)append(b,encodeEvent(e));put(b,fingerprint(b),8);return b;
}
inline bool validate(const World&w){
 if(w.now>100ull*365*Day||w.animals.size()>100000||w.cells.size()>16384||w.events.size()>w.animals.size()||w.lastMinute!=~uint64_t(0)&&w.lastMinute>w.now/Minute)return false;
 std::map<uint64_t,const Event*> incident;std::map<uint64_t,uint64_t> ids;
 uint64_t prior=0;for(auto&e:w.events){
  if(!e.id||!e.vehicle||e.tick>w.now||e.tick<prior||unsigned(e.kind)>2||unsigned(e.source)>1||!finite(e.position)||!finite(e.normal)||!finite(e.impulseOnVehicle)||e.energyBefore<0||e.energyAfter<0||e.energyAfter>e.energyBefore+1e-7*std::max(1.,e.energyBefore)||!incident.emplace(e.animal,&e).second||!ids.emplace(e.id,e.animal).second)return false;
  prior=e.tick;
 }
 for(auto&v:w.animals){auto&a=v.second;if(!a.id||a.id!=v.first||unsigned(a.kind)>2||unsigned(a.life)>3||!w.cells.count(a.cell)||!finite(a.p)||!finite(a.v)||!finite(a.compressionAxis)||a.lastTick>w.now||(a.lastContactTick!=~uint64_t(0)&&a.lastContactTick>w.now)||a.compression<0||a.compression>.07001||fabs(a.roll)>1.15001||a.birth>w.now)return false;
  auto i=incident.find(a.id);if(a.life==Life::Living){if(a.event||i!=incident.end())return false;}else if(i==incident.end()||i->second->id!=a.event||i->second->kind!=a.kind||i->second->cell!=a.cell||i->second->tick!=a.impactTick||a.clearTick<=a.impactTick||a.lastTick<a.impactTick)return false;
  if(a.life==Life::Cleared&&w.now<a.clearTick)return false;
 }return true;
}
inline bool restore(World&w,const Bytes&b){
 try{if(b.size()<52||memcmp(b.data(),"RKCAN002",8))return false;Read tail{b,b.size()-8};if(fingerprint(Bytes(b.begin(),b.end()-8))!=tail.get(8))return false;
  Read r{b,8};World n;n.assets=w.assets;n.seed=r.get(8);n.now=r.get(8);n.lastMinute=r.get(8);auto nc=r.get(4),na=r.get(4),ne=r.get(4);if(nc>16384||na>100000||ne>na)return false;
  for(uint64_t j=0;j<nc;j++){auto c=decodeCell(r);if(unsigned(c.mode)>1||!n.add(c))return false;}
  for(uint64_t j=0;j<na;j++){auto a=decodeAnimal(r);if(!n.animals.emplace(a.id,a).second)return false;}
  for(uint64_t j=0;j<ne;j++)n.events.push_back(decodeEvent(r));if(r.at!=b.size()-8||!validate(n)||snapshot(n)!=b)return false;w=std::move(n);return true;
 }catch(...){return false;}
}
// Compact sparse replacement records for changed entities. The ledger is append only;
// immutable event prefix and immutable environmental definitions are verified.
struct Delta{uint64_t base=0,next=0,now=0,lastMinute=0;std::vector<Animal> changed;std::vector<Event> appended;bool valid=false;};
inline Delta difference(const World&a,const World&b){
 Delta d;d.base=fingerprint(snapshot(a));d.next=fingerprint(snapshot(b));d.now=b.now;d.lastMinute=b.lastMinute;
 if(a.seed!=b.seed||a.cells.size()!=b.cells.size()||a.animals.size()>b.animals.size()||a.events.size()>b.events.size()||a.now>b.now)return d;
 for(auto&v:a.cells){auto q=b.cells.find(v.first);if(q==b.cells.end()||encodeCell(v.second)!=encodeCell(q->second))return d;}
 for(auto&v:a.animals)if(!b.animals.count(v.first))return d;
 for(size_t j=0;j<a.events.size();j++)if(encodeEvent(a.events[j])!=encodeEvent(b.events[j]))return d;
 for(auto&v:b.animals){auto q=a.animals.find(v.first);if(q==a.animals.end()||encodeAnimal(v.second)!=encodeAnimal(q->second))d.changed.push_back(v.second);}
 for(size_t j=a.events.size();j<b.events.size();j++)d.appended.push_back(b.events[j]);d.valid=true;return d;
}
inline bool apply(World&w,const Delta&d){
 if(!d.valid||fingerprint(snapshot(w))!=d.base||d.now<w.now||d.changed.size()>100000||d.appended.size()>100000)return false;World n=w;n.now=d.now;n.lastMinute=d.lastMinute;
 uint64_t last=0;for(auto&a:d.changed){if(a.id<=last)return false;last=a.id;n.animals[a.id]=a;}
 n.events.insert(n.events.end(),d.appended.begin(),d.appended.end());if(!validate(n)||fingerprint(snapshot(n))!=d.next)return false;w=std::move(n);return true;
}
}
