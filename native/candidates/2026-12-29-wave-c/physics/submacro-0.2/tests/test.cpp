#include "rugid/submacro.hpp"
#include <cassert>
#include <chrono>
#include <fstream>
#include <iostream>
#include <random>
using namespace rugid_submacro;
static Event ev(U t,U id,Key p,Kind k,I a,I temp=0){return{t,id,p,k,a,temp};}
static void check(World&w,I baseline){auto a=w.totals();assert(a.first==w.externalWater());assert(a.second-baseline==w.externalEnergy());}
static void q(World&w,Event e){assert(w.submit(e)==Admission::Queued);}
int main(){
 assert(floor8(-1)==-1&&floor8(-8)==-1&&floor8(-9)==-2&&floor8(7)==0&&floor8(8)==1);
 Profile p; p.waterQ=Q;p.heatQ=Q;assert(p.valid());
 // Four adjacent tiles and 48 far-separated unobserved domains; U coordinate crossing 0.
 World w;assert(w.addTile({-1,0,0},p));assert(w.addTile({0,0,0},p));assert(w.addTile({0,0,1},p));assert(w.addTile({0,-1,0},p));
 for(int k=1;k<=48;++k)assert(w.addTile({k*4,2,1},p));
 const auto initial=w.totals();assert(initial.first==0);assert(w.dirty()==0);
 auto idle=w.step(8);assert(!idle.edges&&!idle.activeTiles&&!idle.dirty);
 Key A{-1,7,3};q(w,ev(2,10,A,Kind::WaterIn,180000,15000));q(w,ev(2,11,A,Kind::WaterIn,180000,15000));
 auto before=w.checkpoint();bool failed=false;try{w.step(8);}catch(std::domain_error&){failed=true;}assert(failed&&before==w.checkpoint());
 assert(w.cancel(11));assert(w.submit(ev(2,10,A,Kind::WaterIn,180000,15000))==Admission::Duplicate);
 assert(w.submit(ev(2,10,A,Kind::WaterIn,170000,15000))==Admission::Conflict);
 assert(w.submit(ev(3,12,{1,1,1},Kind::WaterIn,1000,20000))==Admission::Invalid);
 assert(w.submit(ev(1,12,A,Kind::Energy,100))==Admission::Stale);
 auto budgetBefore=w.checkpoint();failed=false;try{w.step(4,{1,100000,MaxNotices});}catch(const BudgetExceeded&){failed=true;}assert(failed&&budgetBefore==w.checkpoint());
 failed=false;try{w.step(4,{300000,100000,0});}catch(const BudgetExceeded&){failed=true;}assert(failed&&budgetBefore==w.checkpoint());
 StepReport first=w.step(4);assert(first.notices>0);assert(first.eventCount==1&&first.activeTiles<=2&&first.edges<=6&&first.dirty>0);check(w,initial.second);
 assert(w.submit(ev(2,10,A,Kind::WaterIn,180000,15000))==Admission::Duplicate);assert(!w.cancel(10));
 // Independent events, insertion order cannot change result. Headless far-field dormant.
 auto v=World::restore(w.checkpoint());auto z=World::restore(w.checkpoint());assert(v.checkpoint()==w.checkpoint());
 std::vector<Event> E;
 for(int i=1;i<9;++i){E.push_back(ev(5+i*4,100+i*3,{-1+(i%3),7,i%7},Kind::WaterIn,10000+i*1100,2000*i));E.push_back(ev(5+i*4,101+i*3,{0,6,i%7},Kind::Energy,-100000-i*13000));}
 for(auto e:E){q(w,e);} for(auto i=E.rbegin();i!=E.rend();++i){q(v,*i);} for(auto e:E){q(z,e);}
 assert(w.checkpoint()==v.checkpoint()&&v.checkpoint()==z.checkpoint());
 std::size_t maxEdges=0,maxActive=0,maxDirty=0,steps=120;I maxFar=0;
 std::ofstream csv("proof/trace.csv");csv<<"tick,dirty_cells,active_tiles,edges,total_water_ug,surface_wet_q16,adjacent_water_ug,mean_temp_mK,external_e_uJ\n";
 for(std::size_t i=0;i<steps;++i){
   auto a=w.step(1),b=v.step(4),c=z.step(8);check(w,initial.second);check(v,initial.second);check(z,initial.second);
   assert(w.checkpoint()==v.checkpoint()&&v.checkpoint()==z.checkpoint());assert(a.edges==b.edges&&b.edges==c.edges);
   maxEdges=std::max(maxEdges,a.edges);maxActive=std::max(maxActive,a.activeTiles);maxDirty=std::max(maxDirty,a.dirty);
   auto m=w.macro({-1,0,0}),n=w.macro({0,0,0});auto far=w.macro({192,2,1});maxFar=std::max(maxFar,far.water);
   assert(far.water==0&&far.meanTemp==Ambient&&far.surfaceWetQ==0&&far.surfaceIceQ==0);
   csv<<w.tick()<<","<<w.dirty()<<","<<a.activeTiles<<","<<a.edges<<","<<w.totals().first<<","<<m.surfaceWetQ<<","<<n.water<<","<<m.meanTemp<<","<<w.externalEnergy()<<"\n";
 }
 assert(w.macro({0,0,0}).water>0&&maxFar==0&&maxActive<=4&&maxDirty<4*512);
 auto durableNotices=w.notices().size();assert(durableNotices>0);
 for(auto&n:w.notices()){assert(n.tick<=w.tick());assert(transition(w.material(n.pos),n.before,n.after)==n.flags);}
 auto unacked=w.checkpoint();auto ack=World::restore(unacked);assert(ack.notices().size()==durableNotices);
 assert(!ack.acknowledgeThrough(ack.tick()+1));assert(ack.acknowledgeThrough(ack.tick()));assert(ack.notices().empty());
 auto ack2=World::restore(ack.checkpoint());assert(ack2.acknowledgedThrough()==ack.tick()&&ack2.notices().empty());
 // Checkpoint/replay at arbitrary commit, corrupted/truncated/trailing invalid.
 auto bytes=w.checkpoint();auto recovered=World::restore(bytes);assert(recovered.checkpoint()==bytes);
 for(auto bad:{std::vector<uint8_t>(bytes.begin(),bytes.end()-1),std::vector<uint8_t>(bytes.begin(),bytes.end()-8)}){failed=false;try{World::restore(bad);}catch(std::invalid_argument&){failed=true;}assert(failed);}
 bytes[bytes.size()/2]^=1;failed=false;try{World::restore(bytes);}catch(std::invalid_argument&){failed=true;}assert(failed);
 for(int i=0;i<40;++i){w.step(1);recovered.step(3);assert(w.checkpoint()==recovered.checkpoint());}
 // Phase equilibrium / freeze and thaw in a physically isolated conduction fixture.
 World f;Profile closed=p;closed.waterQ=closed.heatQ=0;assert(f.addTile({0,0,0},closed));auto start=f.totals().second;Key surface{4,7,4};q(f,ev(1,1,surface,Kind::WaterIn,100000,20000));f.step();check(f,start);
 auto wet=f.state(surface);auto ph=phase(closed,wet);assert(ph.T==20000&&ph.liquid==100000&&ph.ice==0);
 auto o=f.top({0,0,0},4,4);assert(o.albedoQ<Q&&o.roughQ<Q&&o.frostQ==0);
 I target=L*50000; q(f,ev(2,2,surface,Kind::Energy,target-wet.E));f.step(4);check(f,start);
 auto mid=f.phases(surface);assert(mid.T==0&&mid.liquid==50000&&mid.ice==50000);auto frost=f.top({0,0,0},4,4);assert(frost.frostQ>0);assert(f.notices().back().flags&IceOn);
 q(f,ev(3,3,surface,Kind::Energy,-target-1000000));f.step(2);check(f,start);
 auto ice=f.phases(surface);assert(ice.ice==100000&&ice.liquid==0&&ice.T<0);
 q(f,ev(4,4,surface,Kind::WaterOut,1));auto frozen=f.checkpoint();failed=false;try{f.step(2);}catch(std::domain_error&){failed=true;}assert(failed&&f.checkpoint()==frozen);assert(f.cancel(4));
 auto energy=f.state(surface).E;q(f,ev(4,5,surface,Kind::Energy,wet.E-energy));f.step();assert(f.state(surface)==wet);assert(f.notices().back().flags&IceOff);check(f,start);
 q(f,ev(5,6,surface,Kind::WaterOut,100000));f.step();check(f,start);assert(f.dirty()==0&&f.totals().first==0);
 // Actual dry quiescent fast-forward equivalence, pending event fence.
 World x,y;assert(x.addTile({0,0,0},closed));assert(y.addTile({0,0,0},closed));q(x,ev(100,1,surface,Kind::Energy,123));q(y,ev(100,1,surface,Kind::Energy,123));
 for(int i=0;i<120;++i){x.step();} y.runTo(120,8);assert(x.checkpoint()==y.checkpoint());
 // Asymmetric profile conservation/near capacity checks.
 World near;assert(near.addTile({0,0,0},{200000,1400000,Q,Q}));assert(near.addTile({1,0,0},{300000,1800000,Q/2,Q/3}));
 auto ne=near.totals().second;for(int i=0;i<8;++i)q(near,ev(1,1000+i,{7,7,i},Kind::WaterIn,199999,2000));near.step(8);check(near,ne);
 for(int i=0;i<40;++i){near.step(4);check(near,ne);}assert(near.macro({1,0,0}).water>0);
 // Wrong worker count cannot mutate.
 auto prev=near.checkpoint();failed=false;try{near.step(0);}catch(std::invalid_argument&){failed=true;}assert(failed&&prev==near.checkpoint());
 std::cout<<"PASS ticks_exact_1_4_8="<<steps<<" replay_ticks=40 full_cells="<<w.tileCount()*512<<" max_dirty="<<maxDirty<<" max_active_tiles="<<maxActive<<" max_edges="<<maxEdges<<" cross_tile_water_ug="<<w.macro({0,0,0}).water<<" total_water_ug="<<w.totals().first<<" ledger_water_residual="<<w.totals().first-w.externalWater()<<" ledger_energy_residual="<<w.totals().second-initial.second-w.externalEnergy()<<" far_water_ug="<<maxFar<<" snapshot_bytes="<<w.checkpoint().size()<<" phase_mass_ug="<<mid.ice<<" phase_melt_exact=1 dry_optics_identity=1 transactional_reject=1 budget_reject_exact=1 durable_notices="<<durableNotices<<" ack_replay_exact=1\n";
}
