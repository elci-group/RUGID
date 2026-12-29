#include "rugid/submacro.hpp"
#include "rugid/submacro_texmat.hpp"
#include <cassert>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
using namespace rugid_submacro;
int main(){
 // Signed coordinates, heterogeneous profile boundaries and far-disjoint work.
 World master;for(int z=0;z<4;++z)for(int x=0;x<4;++x)for(int j=0;j<2;++j){Key k{(x-2)*4+j,0,(z-2)*4};Profile p{200000+50000*j,1000000+250000*j,Q/(j+1),Q/(j+1)};assert(master.addTile(k,p));}
 I baseE=master.totals().second;U id=1;
 for(int z=0;z<4;++z)for(int x=0;x<4;++x){Key t{(x-2)*4,0,(z-2)*4};for(int q=0;q<8;++q){assert(master.submit({1,id++,cell(t,7,7,q),Kind::WaterIn,170000,20000})==Admission::Queued);assert(master.submit({2,id++,cell(t,7,7,q),Kind::Energy,-30000000,0})==Admission::Queued);}}
 auto seed=master.checkpoint();std::vector<uint8_t> expected;double baseMs=0;auto begin=std::chrono::steady_clock::now();std::ofstream f("proof/worker.csv");f<<"workers,ticks,elapsed_ms,mean_ms_per_tick,max_edges,max_active_tiles,max_dirty_cells,exact_checkpoint\n";
 for(unsigned workers:{1u,2u,4u,8u}){auto w=World::restore(seed);std::size_t edges=0,active=0,dirty=0;auto t=std::chrono::steady_clock::now();for(int k=0;k<24;++k){auto r=w.step(workers);edges=std::max(edges,r.edges);active=std::max(active,r.activeTiles);dirty=std::max(dirty,r.dirty);auto sum=w.totals();assert(sum.first==w.externalWater()&&sum.second-baseE==w.externalEnergy());if(k%4==0)w.acknowledgeThrough(w.tick());}auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count();auto s=w.checkpoint();if(expected.empty()){expected=s;baseMs=ms;}else assert(expected==s);assert(w.macro({-7,0,-8}).water>0);std::cout<<"workers="<<workers<<" elapsed_ms="<<ms<<" ratio_1worker="<<baseMs/ms<<" edges="<<edges<<" active="<<active<<" dirty="<<dirty<<"\n";f<<workers<<","<<24<<","<<std::fixed<<std::setprecision(3)<<ms<<","<<ms/24<<","<<edges<<","<<active<<","<<dirty<<",1\n";}
 // Camera/read path is observer-neutral: arbitrary reads on timeline A, none on B.
 World A=World::restore(seed),B=World::restore(seed);for(int k=0;k<30;++k){if(k<5||k>20){auto s=A.macro({-8,0,-8});auto c=Chart::capture(A,{-8,0,-8},123,9);assert(c.tick==A.tick());volatile auto z=s.water+c.at(.4f,.6f).albedoQ;(void)z;}A.step(4);B.step(1);assert(A.checkpoint()==B.checkpoint());}auto reacquire=Chart::capture(A,{-8,0,-8},123,9);auto ref=Chart::capture(B,{-8,0,-8},123,9);for(unsigned i=0;i<64;++i){assert(reacquire.values[i].albedoQ==ref.values[i].albedoQ&&reacquire.values[i].roughQ==ref.values[i].roughQ&&reacquire.values[i].frostQ==ref.values[i].frostQ);}
 // Extreme per-profile values, input capacity and energy range validation.
 World e;Profile P{2000000,20000000,0,0};assert(e.addTile({0,0,0},P));Key c{0,7,0};assert(e.submit({1,1,c,Kind::WaterIn,2000000,80000})==Admission::Queued);e.step(8);assert(e.state(c).water==P.capacity);assert(e.submit({2,2,c,Kind::WaterIn,1,20000})==Admission::Queued);auto b=e.checkpoint();bool fail=false;try{e.step(8);}catch(std::domain_error&){fail=true;}assert(fail&&e.checkpoint()==b);e.cancel(2);assert(e.submit({2,3,c,Kind::Energy,10000000000LL,0})==Admission::Queued);b=e.checkpoint();fail=false;try{e.step(1);}catch(std::domain_error&){fail=true;}assert(fail&&b==e.checkpoint());e.cancel(3);assert(e.submit({2,4,c,Kind::Energy,minE(P,P.capacity)-e.state(c).E,0})==Admission::Queued);e.step(4);assert(e.phases(c).T==Tmin&&e.phases(c).ice==P.capacity);
 // Receipt cap: exact duplicate at full still succeeds, new IDs fail closed.
 World cap;assert(cap.addTile({0,0,0},P));for(U q=1;q<=MaxEvents;++q)assert(cap.submit({2,q,c,Kind::Energy,1,0})==Admission::Queued);assert(cap.submit({2,1,c,Kind::Energy,1,0})==Admission::Duplicate);assert(cap.submit({2,MaxEvents+1,c,Kind::Energy,1,0})==Admission::Full);assert(cap.cancel(MaxEvents));assert(cap.submit({2,MaxEvents+1,c,Kind::Energy,1,0})==Admission::Queued);
 // No performance claim: timings include map planning/reduction, thread setup, ledger checks.
 std::cout<<"PASS observer_reentry_tiles=2 timelines_exact=30 max_capacity_ug="<<P.capacity<<" max_pending_events="<<cap.pending()<<" elapsed_total_ms="<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count()<<"\n";
}
