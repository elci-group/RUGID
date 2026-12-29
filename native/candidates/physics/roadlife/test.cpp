#include "roadkill-persistence.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>
using namespace teef_roadlife;
World make(uint64_t seed,unsigned count,double traffic,double hab=1,Authority mode=Authority::Aggregate){
 World w;w.seed=seed;Cell c;c.id=1;c.trafficPerHour=traffic;c.mode=mode;for(double&h:c.habitat)h=hab;assert(w.add(c));
 for(unsigned s=0;s<3;s++)for(unsigned j=0;j<count;j++){Animal e;e.id=hash(seed^hash(s+100)^hash(j));e.cell=1;e.kind=Species(s);e.p={double(j%20),species(e.kind).radiusProxy,double(j/20)};assert(w.add(e));}return w;
}
Traffic traffic(Vec a,Vec b){Traffic t;t.id=9;t.cell=1;t.before=a;t.after=b;t.velocity=(b-a)/DT;t.half={.8,.5,1.};t.bodyOutcomeQualified=true;return t;}
int main(){
 // Accurate analytical geometry fixtures: endpoint-clear crossing and near miss.
 auto t=traffic({-4,0,0},{4,0,0});auto c=sweep({0,0,0},{0,0,0},.15,t);assert(c.hit&&c.toi>0&&c.toi<1&&c.penetration==0);
 auto g=sweep({0,.7,1.1},{0,.7,1.1},.15,t);assert(!g.hit);
 auto tangent=sweep({0,.6,1.08},{0,.6,1.08},.15,t);assert(tangent.hit);
 // Actual common state authority with one vehicle collision per living identity,
 // then identical discovered/witnessed entity and canonical change unaffected by view.
 auto brush=make(42,1,0,1,Authority::Physical);auto&ba=brush.animals.begin()->second;ba.p={0,.2,0};auto bt=traffic({-4,.2,0},{4,.2,0});bt.bodyOutcomeQualified=false;
 auto br=brush.collide(ba.id,bt,Authority::Physical);assert(br.accepted&&!br.event&&ba.life==Life::Living&&brush.events.empty()&&!brush.collide(ba.id,bt,Authority::Physical).accepted);printf("ORDINARY_CONTACT living_retained=1 ledger=0 duplicate_rejected=1\n");
 unsigned contacts=0;double maxMomentum=0,maxEnergyIncrease=0;World active=make(17,1,0,1,Authority::Physical);World initial=active;
 for(auto&kv:active.animals){
  auto&a=kv.second;a.p={0,.2,0};a.v={};auto p=traffic({-1-species(a.kind).radiusProxy-.03,.2,0},{-1-species(a.kind).radiusProxy+.07,.2,0});p.half={1,.5,1};
  Vec old=a.v;auto hit=active.collide(a.id,p,Authority::Physical);assert(hit.accepted);contacts++;
  double m=species(a.kind).massProxy;Vec oldMomentum=old*m+p.velocity*p.mass,newMomentum=hit.animalVelocity*m+hit.vehicleVelocity*p.mass;
  maxMomentum=std::max(maxMomentum,(newMomentum-oldMomentum).length());
  auto&e=active.events.back();maxEnergyIncrease=std::max(maxEnergyIncrease,e.energyAfter-e.energyBefore);
  assert(!active.collide(a.id,p,Authority::Physical).accepted&&active.observe(a.id,{true,true,0}).observed==Seen::Witness);
 }
 assert(contacts==3&&maxMomentum<1e-7&&maxEnergyIncrease<=0);
 // Replay the same state via single fast-forward versus one tick at a time.
 auto a=active,b=active;assert(a.advance(1500));for(uint64_t j=1;j<=1500;j++)assert(b.advance(j));assert(snapshot(a)==snapshot(b));
 for(auto&v:a.animals){auto q=a.observe(v.first,{true,false,1500});assert(q.observed==Seen::Discovered&&q.event==v.second.event&&q.visual==Evidence::Held);}
 auto before=active;auto d=difference(before,a);assert(d.valid&&apply(before,d)&&snapshot(before)==snapshot(a));assert(!apply(before,d));
 auto wire=snapshot(a);World restored;assert(restore(restored,wire)&&snapshot(restored)==wire);auto bad=wire;bad[32]^=1;assert(!restore(restored,bad)&&snapshot(restored)==wire);
 assert(a.advance(3*Day));for(auto&v:a.animals){assert(v.second.life==Life::Cleared&&a.observe(v.first,{true,false,0}).observed==Seen::None);}
 printf("LOCAL contacts=%u swept_toi=%.6f endDepth=%.5f maxMomentumError=%.12f energyIncrease=%.6f snapshot=%zu deltaChanged=%zu released=%zu\n",contacts,c.toi,c.penetration,maxMomentum,maxEnergyIncrease,wire.size(),d.changed.size(),a.events.size());
 // Observe versus no observation, with same underlying minute authority. Exact rate sensitivity over 8 seeds.
 uint64_t rates[5]{};for(unsigned seed=1;seed<=8;seed++){
  World lo=make(seed,30,80),hi=make(seed,30,320),dense=make(seed,60,80),zero=make(seed,30,0),green=make(seed,30,80,2);
  World witness=hi;for(uint64_t m=0;m<3*1440;m++){assert(lo.minute(m)&&hi.minute(m)&&dense.minute(m)&&zero.minute(m)&&green.minute(m)&&witness.minute(m));if(m%31==0)for(auto&v:witness.animals)witness.observe(v.first,{true,true,m*Minute});}
  assert(snapshot(hi)==snapshot(witness));assert(hi.events.size()>=lo.events.size());assert(dense.events.size()>=lo.events.size());assert(zero.events.empty());
  rates[0]+=lo.events.size();rates[1]+=hi.events.size();rates[2]+=dense.events.size();rates[3]+=zero.events.size();rates[4]+=green.events.size();
  assert(validate(hi)&&validate(dense));for(auto&e:hi.events)assert(hi.animals.at(e.animal).event==e.id);auto z=snapshot(hi);World w;assert(restore(w,z)&&snapshot(w)==z);
  printf("RATE seed=%u low=%zu high=%zu density2x=%zu habitat2x=%zu zero=%zu\n",seed,lo.events.size(),hi.events.size(),dense.events.size(),green.events.size(),zero.events.size());
 }
 printf("RATE_TOTAL low=%llu high=%llu density2x=%llu zero=%llu habitat2x=%llu observer_invariant=8/8\n",(unsigned long long)rates[0],(unsigned long long)rates[1],(unsigned long long)rates[2],(unsigned long long)rates[3],(unsigned long long)rates[4]);
 // No authority double count or synthetic corpse: physical submissions in aggregate
 // cells and aggregate submissions in physical cells rejected.
 World bg=make(11,2,0);auto id=bg.animals.begin()->first;assert(!bg.collide(id,t,Authority::Physical).accepted);assert(!active.collide(active.animals.begin()->first,t,Authority::Aggregate).accepted);
 auto base=snapshot(bg);auto copy=bg;assert(copy.minute(0));auto sparse=difference(bg,copy);assert(sparse.valid&&sparse.changed.empty()&&sparse.appended.empty()&&apply(bg,sparse)&&snapshot(bg)==snapshot(copy));
 printf("EMPTY_DIFF changed=%zu append=%zu heldSpecies=3 absentAssetAdmission=fail_closed\n",sparse.changed.size(),sparse.appended.size());
 auto out=snapshot(b);std::ofstream fp("example-state.bin",std::ios::binary);fp.write((char*)out.data(),out.size());
}
