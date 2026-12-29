#include "luminar-dlt.hpp"
#include <cassert>
#include <iostream>
#include <random>
using namespace luminar_dlt;
double error(RGB a,RGB b){auto d=a-b;return std::max({std::abs(d.r),std::abs(d.g),std::abs(d.b)});}
double err(const Result&a,const Result&b){double e=0;assert(a.direct.size()==b.direct.size());for(unsigned i=0;i<a.direct.size();i++){e=std::max(e,error(a.direct[i],b.direct[i]));e=std::max(e,error(a.indirect[i],b.indirect[i]));}return e;}
int main(){
 unsigned checks=0;auto verify=[&](bool q){assert(q);++checks;};
 Material brick{{.72,.18,.12},{.02,.02,.02},{},.8,1.5};
 Collision c{};verify(collide(brick,{1,1,1},{0,-1,0},{0,1,0},false,c));verify(error(c.diffuse,{.72,.18,.12})<1e-15);verify(error(c.deltaDiffuse,{-.28,-.82,-.88})<1e-15);
 verify(collide(brick,{0,0,1},{0,-1,0},{0,1,0},false,c));verify(error(c.diffuse,{0,0,.12})<1e-15);verify(error(c.incident+c.delta,c.diffuse+c.specular+c.transmitted)<1e-15);
 Material glass=fromCooked({.85,.95,.98},.09,0,true);double residual=0;
 for(int j=0;j<1000;j++){double a=j*1.55/999;for(bool inside:{false,true}){
  RGB in{.1+double(j)/1000,.3,.9};verify(collide(glass,in,{sin(a),-cos(a),0},{0,1,0},inside,c));residual=std::max(residual,error(in,c.diffuse+c.specular+c.transmitted+c.absorbed));
  verify(c.absorbed.r>=-1e-12&&c.absorbed.g>=-1e-12&&c.absorbed.b>=-1e-12);
  verify(std::abs(c.reflected.dot(c.reflected)-1)<1e-12);
  if(!c.totalInternal)verify(std::abs(c.refracted.dot(c.refracted)-1)<1e-12);
 }}
 verify(residual<1e-12);verify(collide(glass,{1,1,1},{.9,-std::sqrt(.19),0},{0,1,0},true,c));verify(c.totalInternal&&c.transmitted.peak()==0);
 Material dry=fromCooked({.4,.35,.2},.8,0),wet=fromCooked({.4,.35,.2},.8,1);verify(wet.diffuse.peak()<dry.diffuse.peak()&&wet.specular.peak()>dry.specular.peak()&&wet.roughness<dry.roughness);
 Packed pack;std::vector<RGB> test{{0,0,0},{1,1,1},{.5,.5,.5},{1,.5,1},{1,.75,.5},{.1,.2,.3}};
 std::mt19937_64 rnd(73);for(int i=0;i<20000;i++)test.push_back({(rnd()%100000)/100000.,(rnd()%100000)/100000.,(rnd()%100000)/100000.});
 for(auto v:test){pack.add(v);auto o=pack.get(pack.offsets.size()-1);for(int j=0;j<3;j++)verify(Packed::bits(float(o[j]),float(v[j])));}
 for(unsigned i=0;i<5;i++)verify(pack.stats.records[i]>0);
 Material A{{.6,.2,.1},{},{},.7,1.5}, B{{.4,.7,.6},{},{},.6,1.5};std::vector<Patch> p{{{0,0,0},{1,0,0},1,A},{{4,0,0},{-1,0,0},1,B}};
 std::vector<Source>s{{{2,0,0},{},{7,11,13},false}};Config cfg;cfg.bounces=5;cfg.minDistance=.1;cfg.maxDistance=10;
 auto vis=[](Dir,Dir){return true;};Graph g;verify(g.bake(p,s,cfg,99,vis));
 double r=float(1/(4*3.14159265358979323846*4)),e=float(1/(3.14159265358979323846*16));
 RGB curA=s[0].flux*r,curB=s[0].flux*r;RGB ia{},ib{};
 for(unsigned j=0;j<cfg.bounces;j++){RGB na=curB.mul(B.diffuse)*e,nb=curA.mul(A.diffuse)*e;ia=ia+na;ib=ib+nb;curA=na;curB=nb;}
 double analytic=std::max(error(g.output().indirect[0],ia),error(g.output().indirect[1],ib));verify(analytic<1e-7);
 verify(error(g.output().direct[0],s[0].flux*r)<1e-12);
 auto initial=g.stats;double drift=0;
 for(int i=0;i<512;i++){RGB q{double(rnd()%10000)/100,double(rnd()%10000)/100,double(rnd()%10000)/100};verify(g.updateSource(0,q,99));s[0].flux=q;Graph ref;verify(ref.bake(p,s,cfg,99,vis));drift=std::max(drift,err(g.output(),ref.output()));}
 verify(drift<1e-10&&g.stats.rays==initial.rays&&g.stats.sourceBuilds==initial.sourceBuilds);
 verify(!g.updateSource(0,{-1,0,0},99));verify(!g.updateSource(0,{1,2,3},100));
 // Zero-valued source remains compiled; a dark material can become reflective with no stale paths.
 verify(g.updateSource(0,{},99));verify(g.output().direct[0].peak()<1e-12);verify(g.updateSource(0,{2,2,2},99));s[0].flux={2,2,2};
 p[0].m=Material{{0,0,0},{},{},.5,1.5};verify(g.editMaterial(0,p[0].m,99));Graph ref;verify(ref.bake(p,s,cfg,99,vis));verify(err(g.output(),ref.output())<1e-12);
 p[0].m=A;verify(g.editMaterial(0,A,99));verify(ref.bake(p,s,cfg,99,vis));verify(err(g.output(),ref.output())<1e-12);
 verify(g.stats.rays==initial.rays&&g.stats.maxEnergyResidual<1e-12);
 // Same patch graph but a disconnected region; edit only one source cache.
 p.push_back({{100,0,0},{1,0,0},1,A});p.push_back({{104,0,0},{-1,0,0},1,B});s.push_back({{102,0,0},{},{2,3,4},false});
 Graph local;verify(local.bake(p,s,cfg,100,vis));unsigned builds=local.stats.sourceBuilds;
 verify(local.editMaterial(0,wet,100));verify(local.stats.sourceBuilds==builds+1);
 auto blocked=[](Dir a,Dir b){return std::abs(a.x-b.x)<3;};Graph occluded;verify(occluded.bake(p,s,cfg,100,blocked));verify(occluded.stats.blocked>0);for(auto a:occluded.output().indirect)verify(a.peak()==0);
 cfg.maxRays=1;Graph exhausted;verify(!exhausted.bake(p,s,cfg,1,vis));verify(!exhausted.isReady(1));g.invalidate();verify(!g.updateSource(0,{1,1,1},99));
 std::cout.precision(16);std::cout<<"checks="<<checks<<" collision_energy_residual="<<residual<<" analytic_5_bounce_abs_error="<<analytic<<" source_delta_512_max_error="<<drift<<" codec_exact_input_f32_records="<<test.size()<<" localized_source_rebuilds=1 blocked_rays="<<occluded.stats.blocked<<" unit_pass\n";
}
