#include "luminar-view.hpp"
#include <chrono>
#include <cassert>
#include <iomanip>
#include <iostream>
#include <algorithm>
using namespace luminar_unified;
struct V{float x,y,z;};
#include "unified-room.hpp"
static double ms(){return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();}
struct Query{unsigned p,x,y,k,s;};
int main(){
 Room r;Config c;c.depth=4;c.diffuseSamples=4;c.cutoff=1e-9;c.maxRays=8000000;c.maxRecords=300000;c.apertureHalfAngle=.48;c.angularSamples=16;c.sidedIncident=true;
 Field dense,sparse;assert(dense.bake(r.panels,r.beams,c,1));c.sparseIncident=true;assert(sparse.bake(r.panels,r.beams,c,1));
 std::vector<Query> queries;queries.reserve(1000000);uint32_t seed=123;auto gen=[&](){seed=1664525u*seed+1013904223u;return seed>>8;};for(int i=0;i<1000000;i++){unsigned p=gen()%r.panels.size(),n=r.panels[p].grid+1;queries.push_back({p,gen()%n,gen()%n,gen()%8,gen()%2});}
 double sd=0,ss=0;std::vector<double> d,s;for(int i=0;i<7;i++)for(int pass=0;pass<2;pass++){bool packed=(i+pass)%2;const auto&f=packed?sparse:dense;double start=ms(),total=0;for(auto q:queries){auto a=f.fluxSide(q.p,q.x,q.y,q.k,q.s,1);total+=a.r+a.g+a.b;}double elapsed=ms()-start;(packed?s:d).push_back(elapsed);(packed?ss:sd)=total;}assert(sd==ss);
 auto med=[](std::vector<double>a){std::sort(a.begin(),a.end());return a[a.size()/2];};
 std::cout<<std::setprecision(8)<<"one million uniform side queries seven passes alternating dense/packed, median dense_ms "<<med(d)<<" packed_ms "<<med(s)<<" checksum "<<sd<<" ratio "<<med(s)/med(d)<<"\n";
 luminar_view::Config cfg;cfg.apertureHalfAngle=.48;cfg.skyHorizon={.10,.14,.20};cfg.skyZenith={.03,.08,.24};cfg.skyGround={.015,.018,.023};
 d.clear();s.clear();double checkd=0,checks=0;for(int i=0;i<7;i++)for(int pass=0;pass<2;pass++){bool packed=(i+pass)%2;const auto&f=packed?sparse:dense;double start=ms();luminar_view::Snapshot snap(f,1,cfg);double elapsed=ms()-start;(packed?s:d).push_back(elapsed);(packed?checks:checkd)=snap.bound();}assert(checkd==checks);
 std::cout<<"seven snapshot builds median dense_ms "<<med(d)<<" packed_ms "<<med(s)<<" checksum "<<checkd<<" ratio "<<med(s)/med(d)<<"\n";
}
