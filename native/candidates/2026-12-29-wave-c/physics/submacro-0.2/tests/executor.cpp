#include "rugid/submacro.hpp"
#define rugid_submacro oracle01
#include "../reference/submacro_01.hpp"
#undef rugid_submacro
#include <cassert>
#include <atomic>
#include <chrono>
#include <fstream>
#include <iostream>
#include <random>
using namespace rugid_submacro;
template<class A,class B>void report(const A&a,const B&b){
 assert(a.tick==b.tick&&a.activeTiles==b.activeTiles&&a.edges==b.edges&&a.movingEdges==b.movingEdges&&a.dirty==b.dirty&&a.eventCount==b.eventCount&&a.externalWater==b.externalWater&&a.externalE==b.externalE&&a.notices==b.notices);
}
static World stress(){
 World w;U id=1;
 for(int z=0;z<4;++z)for(int x=0;x<4;++x)for(int j=0;j<2;++j)assert(w.addTile({(x-2)*4+j,0,(z-2)*4},{200000+50000*j,1000000+250000*j,Q/(j+1),Q/(j+1)}));
 for(int z=0;z<4;++z)for(int x=0;x<4;++x)for(int q=0;q<8;++q){Key p=cell({(x-2)*4,0,(z-2)*4},7,7,q);assert(w.submit({1,id++,p,Kind::WaterIn,170000,20000})==Admission::Queued);assert(w.submit({2,id++,p,Kind::Energy,-30000000,0})==Admission::Queued);}
 return w;
}
static void checks(){
 // One negative-origin cube, all six neighbour seams and edges exposed, many far tiles.
 World w;for(auto k:dirs)assert(w.addTile(k,{300000+30000*k.x,1500000+100000*k.y,Q/2+4096*k.z,Q/2}));
 assert(w.addTile({0,0,0}));for(int i=0;i<45;++i)assert(w.addTile({10+i*4,1,-1}));
 U id=1;for(auto d:dirs){Key p{d.x<0?0:(d.x>0?7:3),d.y<0?0:(d.y>0?7:3),d.z<0?0:(d.z>0?7:3)};
 assert(w.submit({1,id++,p,Kind::Energy,4000000,0})==Admission::Queued);}
 assert(w.submit({2,id++,{0,7,7},Kind::WaterIn,150000,3000})==Admission::Invalid); // this face touches registered neighbours
 assert(w.submit({2,id++,{-1,7,7},Kind::WaterIn,180000,10000})==Admission::Queued);
 auto initial=w.checkpoint();auto r=oracle01::World::restore(initial);
 std::array<World,4> ws{{w,w,w,w}};Pool p1(1),p2(2),p4(4),p8(8);Pool* pools[]={&p1,&p2,&p4,&p8};std::size_t hi=0,dirty=0;auto E0=w.totals().second;
 for(int k=0;k<120;++k){
   auto rr=r.step(1);auto ref=r.checkpoint();
   for(int j=0;j<4;++j){auto &z=ws[j];auto a=z.step(*pools[j]);report(a,rr);assert(z.checkpoint()==ref);auto t=z.totals();assert(t.first==z.externalWater()&&t.second-E0==z.externalEnergy());
    if(k==59){z=World::restore(z.checkpoint());}if(k==89)assert(z.acknowledgeThrough(60));
   }
   if(k==89){assert(r.acknowledgeThrough(60));}hi=std::max(hi,rr.edges);dirty=std::max(dirty,rr.dirty);
 }
 for(auto d:dirs)assert(ws[0].macro(d).energy!=base(ws[0].material(cell(d,0,0,0))).E*512);
 auto z=World::restore(initial);auto snap=z.checkpoint();for(Limits l:{Limits{1,100000,MaxNotices,MaxTiles},Limits{300000,100000,MaxNotices,1},Limits{300000,1,MaxNotices,MaxTiles}}){bool threw=false;try{z.step(p8,l);}catch(const BudgetExceeded&){threw=true;}assert(threw&&z.checkpoint()==snap);}
 assert(z.submit({1,id++,{7,7,7},Kind::Energy,10000000000LL,0})==Admission::Queued);snap=z.checkpoint();bool fail=false;try{z.step(p8);}catch(std::domain_error&){fail=true;}assert(fail&&snap==z.checkpoint());assert(z.cancel(id-1));
 auto b=stress();auto y=b;assert(b.step(p8).notices>0);snap=y.checkpoint();fail=false;try{y.step(p8,{300000,100000,0});}catch(const BudgetExceeded&){fail=true;}assert(fail&&snap==y.checkpoint());y.step(p8);assert(y.checkpoint()==b.checkpoint());
 fail=false;try{p8.run(1024,[](std::size_t,std::size_t,unsigned j){if(j==3)throw std::runtime_error("test exception");});}catch(std::runtime_error&){fail=true;}assert(fail);
 std::array<unsigned,8> lanes{};p8.run(1024,[&](std::size_t a,std::size_t b,unsigned j){lanes[j]=unsigned(b-a);});for(auto v:lanes)assert(v==128);
 // Generic dispatch accepts full-size index ranges without overflowing n*lane.
 std::array<std::size_t,8> lo{},hi2{};const auto big=std::numeric_limits<std::size_t>::max();
 const auto bounds=[&](std::size_t a,std::size_t b,unsigned j){lo[j]=a;hi2[j]=b;};
 p8.run(big,bounds);assert(lo.front()==0&&hi2.back()==big);for(unsigned j=0;j<8;++j){assert(hi2[j]>=lo[j]);if(j)assert(lo[j]==hi2[j-1]);}
 // Small dispatch, reentrant work, and reuse after error.
 fail=false;try{p8.run(4,[&](std::size_t,std::size_t,unsigned){p8.run(1,[](std::size_t,std::size_t,unsigned){});});}catch(std::logic_error&){fail=true;}assert(fail);
 std::cout<<"PASS partition=1,2,4,8 oracle_checkpoints=480 matching_reports=480 restored_at=60 restored_continuation=60 ack_through=60 six_seams=6 max_edges="<<hi<<" max_dirty="<<dirty<<" state_and_ledger_rollback=1 pool_exception_reuse=1\n";
}
template<class W,class Step>static double timed(W&w,Step run,std::size_t& edges,std::size_t& dirty,I e0){
 auto start=std::chrono::steady_clock::now();
 for(int k=0;k<24;++k){auto r=run();edges=std::max(edges,r.edges);dirty=std::max(dirty,r.dirty);auto v=w.totals();assert(v.first==w.externalWater()&&v.second-e0==w.externalEnergy());if(k%4==0)w.acknowledgeThrough(w.tick());}
 return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
}
static void perf(){
 auto initial=stress();auto seed=initial.checkpoint();auto e0=initial.totals().second;
 std::array<std::vector<double>,5> results;std::vector<uint8_t> expected;
 std::ofstream csv("proof/bench.csv");csv<<"trial,variant,lanes,elapsed_ms,max_edges,max_dirty,checkpoint_exact\n";std::array<unsigned,5> order{{0,1,2,3,4}};unsigned lanes[]={1,1,2,4,8};std::mt19937 gen(104);
 for(int t=-1;t<5;++t){std::shuffle(order.begin(),order.end(),gen);for(unsigned kind:order){double ms=0;std::size_t e=0,d=0;std::vector<uint8_t> bytes;
 if(!kind){auto w=oracle01::World::restore(seed);ms=timed(w,[&]{return w.step(1);},e,d,e0);bytes=w.checkpoint();}
 else{Pool pool(lanes[kind]);auto w=World::restore(seed);ms=timed(w,[&]{return w.step(pool);},e,d,e0);bytes=w.checkpoint();}
 if(expected.empty())expected=bytes;else assert(expected==bytes);assert(e==43808&&d>16000);
 if(t>=0){results[kind].push_back(ms);csv<<t<<","<<(kind?"tile02":"oracle01")<<","<<lanes[kind]<<","<<ms<<","<<e<<","<<d<<",1\n";}
 }}
 for(auto&v:results){std::sort(v.begin(),v.end());}for(int k=0;k<5;++k)std::cout<<(k?"tile02":"oracle01")<<" lanes="<<lanes[k]<<" median_ms="<<results[k][2]<<" min="<<results[k][0]<<" max="<<results[k][4]<<" ratio_to_oracle="<<results[0][2]/results[k][2]<<"\n";
}
int main(int argc,char**argv){if(argc>1&&std::string(argv[1])=="bench")perf();else checks();}
