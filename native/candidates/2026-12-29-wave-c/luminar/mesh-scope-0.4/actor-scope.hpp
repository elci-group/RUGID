#pragma once
#include "indexed-scope.hpp"
namespace meshscope {
// Local-space immutable non-glass donor. Glass faces are not admitted;
// clear means only clear of admitted non-glass geometry. This is obstruction and nearest donor colour,
// not a transmissive or lit vehicle material solver.
inline Digest trustedMiniDigest(){
 const char* hex="0a9dd9b604ad51e4c40f16630a1222c6fcd2b3202612df3372df9eb728d1f60c";Digest d{};auto nib=[](char c){return c<='9'?c-'0':c-'a'+10;};for(size_t i=0;i<d.size();++i)d[i]=uint8_t(16*nib(hex[2*i])+nib(hex[2*i+1]));return d;
}
inline std::shared_ptr<const Mesh> loadNonGlassMini(const char* path,const Digest& trusted=trustedMiniDigest()){
 std::ifstream f(path,std::ios::binary|std::ios::ate);auto n=f.tellg();if(n<20||n>(8<<20))throw std::runtime_error("mini input size");std::vector<unsigned char> b(size_t(n),0);f.seekg(0);f.read((char*)b.data(),n);
 auto u=[](const unsigned char*p){uint32_t q;memcpy(&q,p,4);return q;};auto fl=[](const unsigned char*p){float v;memcpy(&v,p,4);return v;};
 if(!f||sha(b.data(),b.size())!=trusted||memcmp(b.data(),"HATCHZ2",8)||u(b.data()+8)!=26804||u(b.data()+12)!=26804*92)throw std::runtime_error("mini format");
 std::vector<unsigned char> raw(u(b.data()+12));uLongf out=raw.size();uLong in=b.size()-20;
 if(uncompress2(raw.data(),&out,b.data()+20,&in)!=Z_OK||out!=raw.size()||in!=b.size()-20||crc32(0,raw.data(),out)!=u(b.data()+16))throw std::runtime_error("mini CRC");
 std::vector<Tri> t;Box bounds;
 for(size_t i=0;i<26804;i++){auto p=raw.data()+i*92;bool glass=(p[5]&3)==1;if(glass)continue;V q[3];for(int j=0;j<3;j++){auto v=p+8+j*28;q[j]=V{fl(v),fl(v+4),fl(v+8)};if(!finite(q[j]))throw std::runtime_error("invalid mini vertex");bounds.add(q[j]);}
 t.push_back({q[0],q[1],q[2],i+1,p[0],p[1],p[2],p[3]});}
 return std::make_shared<const Mesh>(std::move(t),bounds,1,2);
}
struct Pose { uint32_t actor; V position;double yaw;uint64_t tick;};
struct Actor {
 Pose p;std::shared_ptr<const Mesh> model;double c,s;Box worldBounds;
 V world(V v)const{return p.position+V{c*v.x-s*v.z,v.y,s*v.x+c*v.z};}
 V local(V v)const{v=v-p.position;return {c*v.x+s*v.z,v.y,-s*v.x+c*v.z};}
 static Actor make(Pose p,std::shared_ptr<const Mesh> m){
  if(!m||!p.actor||!p.tick||!finite(p.position)||!std::isfinite(p.yaw)||std::abs(p.yaw)>6.283185307179587)throw std::invalid_argument("invalid actor pose");
  Actor a{p,std::move(m),std::cos(p.yaw),std::sin(p.yaw),{}};
  for(int i=0;i<8;i++){auto b=a.model->coverage;V q=a.world({i&1?b.a.x:b.b.x,i&2?b.a.y:b.b.y,i&4?b.a.z:b.b.z});if(!finite(q))throw std::invalid_argument("invalid actor world bounds");a.worldBounds.add(q);}
  return a;
 }
};
struct ActorHit {Hit hit;const Tri* material=nullptr;uint32_t actor=0;};
// Snapshot's roster is an explicit trusted caller contract for the coverage
// volume. Unknown roster, missing/extra actor, or stale tick never supplies clear.
class ActorSnapshot {
 uint64_t tick_;Box known_;std::vector<Actor> actors_;
public:
 ActorSnapshot(uint64_t tick,Box known,const std::vector<uint32_t>& roster,const std::vector<Pose>& poses,std::shared_ptr<const Mesh> model,size_t maxActors):tick_(tick),known_(known){
  if(!tick||!known.valid()||roster.size()!=poses.size()||poses.size()>maxActors)throw std::invalid_argument("incomplete or unbudgeted roster");
  auto ids=roster;std::sort(ids.begin(),ids.end());if(std::adjacent_find(ids.begin(),ids.end())!=ids.end())throw std::invalid_argument("duplicate expected actor");
  std::vector<uint32_t> got;for(auto p:poses){if(p.tick!=tick)throw std::invalid_argument("stale actor pose");auto a=Actor::make(p,model);got.push_back(p.actor);actors_.push_back(std::move(a));}
  std::sort(got.begin(),got.end());if(ids!=got)throw std::invalid_argument("unexpected actor roster");
  std::sort(actors_.begin(),actors_.end(),[](const Actor&a,const Actor&b){return a.p.actor<b.p.actor;});
 }
 uint64_t tick()const{return tick_;}const std::vector<Actor>& actors()const{return actors_;}
 ActorHit trace(const Scope& stat,V a,V b,uint64_t expectedTick,uint64_t exclude=0)const{
  if(expectedTick!=tick_)return {{Code::Invalid,1,0,0}};
  if(!finite(a)||!finite(b)||len(b-a)<1e-8)return {{Code::Invalid,1,0,0}};
  if(!known_.has(a)||!known_.has(b))return {{Code::OutsideScope,1,0,0}};
  auto sh=stat.trace(a,b,exclude);if(sh.code!=Code::Hit&&sh.code!=Code::ClearSegment)return {sh};
  ActorHit out{sh,sh.code==Code::Hit?&stat.mesh->tri[sh.index]:nullptr,0};
  for(auto&actor:actors_){
   auto d=b-a;if(!actor.worldBounds.segment(a,d,std::min(1.,out.hit.t+1e-12)))continue;
   auto origin=actor.local(a),end=actor.local(b);V ld=end-origin;
   Hit h;h.t=out.hit.t;double min=std::min(.02,1e-4/len(d));uint32_t exActor=uint32_t(exclude>>32);uint64_t ex=exActor==actor.p.actor?uint32_t(exclude):0;
   // Local box segment can begin and end outside the actor, unlike world coverage.
   for(auto&ch:actor.model->chunks)if(ch.box.segment(origin,ld,std::min(1.,h.t+1e-12)))actor.model->scan(ch,0,origin,ld,min,ex,nullptr,h);
   if(h.code!=Code::Hit)continue;h.id=(uint64_t(actor.p.actor)<<32)|h.id;
   if(out.hit.id==0||h.t<out.hit.t-1e-12||(std::abs(h.t-out.hit.t)<=1e-12&&h.id<out.hit.id))out={h,&actor.model->tri[h.index],actor.p.actor};
  }
  return out;
 }
};
struct ActorPublisher {
 std::shared_ptr<const ActorSnapshot> active;
 void publish(std::shared_ptr<const ActorSnapshot> candidate){if(!candidate||(active&&candidate->tick()<=active->tick()))throw std::invalid_argument("non-monotonic actor generation");active=std::move(candidate);}
};
}
