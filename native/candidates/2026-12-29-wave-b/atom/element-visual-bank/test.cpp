#include "atom-texmat.hpp"
#include <cassert>
#include <cstdio>
#include <set>
using namespace rugid_atom;
int main(){
 Bank b;assert(!b.live()&&!b.sample(1,0,0,0));assert(b.load("atom-texmat.bank"));assert(b.bytes()==Payload);
 std::set<std::string> symbols;uint64_t n=0;std::set<uint64_t> hashes;
 for(unsigned z=1;z<=118;z++){auto e=element(z);assert(e&&e->z==z&&symbols.insert(e->symbol).second&&e->period>=1&&e->period<=7);Atom a{uint8_t(z),0};assert(a.valid()&&a.electrons()==z);uint64_t h=1469598103934665603ull;
 for(unsigned m=0;m<5;m++)for(unsigned y=0;y<(16>>m);y++)for(unsigned x=0;x<(16>>m);x++){
 auto v=b.sample(z,x,y,m);auto t=b.sample(z,x+(16>>m),y+(16>>m),m);assert(v&&t&&v->nx==t->nx&&v->ny==t->ny&&v->rough==t->rough&&v->ao==t->ao);
 for(uint8_t k:{v->nx,v->ny,v->rough,v->ao})h=(h^k)*1099511628211ull;n++;
 }assert(hashes.insert(h).second);}
 assert(!element(0)&&!element(119)&&!b.sample(0,0,0,0)&&!b.sample(1,0,0,5));auto old=b.sample(8,2,3,0);assert(!b.load("corrupt.bank")&&b.live());auto keep=b.sample(8,2,3,0);assert(old->nx==keep->nx&&old->ny==keep->ny&&old->rough==keep->rough&&old->ao==keep->ao);
 Graph water{{Atom{8,0},Atom{1,0},Atom{1,0}},{{0,1,1},{0,2,1}}};assert(water.valid());auto comp=water.composition();assert(comp&&(*comp)[0]==2&&(*comp)[7]==1&&water.charge()==0);assert(std::abs(*water.standardFormulaWeight()-18.015)<1e-10);
 Graph co2{{Atom{6,0},Atom{8,0},Atom{8,0}},{{0,1,2},{0,2,2}}};assert(co2.valid()&&std::abs(*co2.standardFormulaWeight()-44.009)<1e-10);
 Graph bad=water;bad.bonds.push_back({1,0,1});assert(!bad.valid());bad=water;bad.bonds[0]={0,0,1};assert(!bad.valid());bad=water;bad.atoms[0]={0,0};assert(!bad.valid());Graph unknown{{Atom{118,0}}, {}};assert(!unknown.standardFormulaWeight());
 // Shape display constraint demonstration uses invented lengths, not chemistry.
 Pose pose{{{0,.3,0},{-1.5,0,0},{.7,-.3,0}},{{0,1,1},{0,2,1},{1,2,1.5}}};auto origin=pose.centroid();auto previous=pose.error();auto replay=pose;
 assert(pose.relax(80)&&replay.relax(80)&&pose.error()<1e-9&&pose.error()<previous&&len(pose.centroid()-origin)<1e-12);
 for(size_t i=0;i<pose.v.size();i++)assert(len(pose.v[i]-replay.v[i])==0);
 assert(water.composition()==comp&&water.charge()==0);
 ElasticDisplay oscillator{{{{-.6,0,0},{.6,0,0}},{{0,1,1}}},{{0,0,0},{0,0,0}}};auto oscReplay=oscillator;double E=oscillator.energy(),worst=0;
 for(int i=0;i<10000;i++){assert(oscillator.step(.01)&&oscReplay.step(.01));worst=std::max(worst,std::abs(oscillator.energy()-E)/E);assert(len(oscillator.momentum())<1e-12);}
 assert(worst<.0001&&len(oscillator.shape.v[0]-oscReplay.shape.v[0])==0&&len(oscillator.velocity[1]-oscReplay.velocity[1])==0);
 auto saved=oscillator;assert(!oscillator.step(.25)&&len(oscillator.shape.v[0]-saved.shape.v[0])==0);
 printf("synthetic_nonreactive_spring_steps=10000 max_relative_display_energy_drift=%.12g momentum_residual=%.12g exact_replay=yes invalid_step_transactional=yes\n",worst,len(oscillator.momentum()));
 printf("elements=%zu unique_pages=%zu native_channel_samples=%llu shared_bank_bytes=%zu corrupt_rejection_transactional=yes explicit_graph_identity_charge_preserved=yes bounded_display_constraints=%.12g centroid_residual=%.12g replay_exact=yes\n",symbols.size(),hashes.size(),(unsigned long long)n,b.bytes(),pose.error(),len(pose.centroid()-origin));
}
