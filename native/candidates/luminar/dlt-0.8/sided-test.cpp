#include "luminar-view.hpp"
#include <cassert>
#include <iostream>
#include <iomanip>
using namespace luminar_unified;
using luminar_view::Snapshot;using luminar_view::Stats;
double err(RGB a,RGB b){return std::max({std::abs(a.r-b.r),std::abs(a.g-b.g),std::abs(a.b-b.b)});}
int main(){
 const double PI=3.14159265358979323846;Material diffuse{{.63,.63,.63},{},{},.7,1.45},black{{},{},{},1,1.45};
 Panel p{{-1,-1,0},{2,0,0},{0,2,0},diffuse,0,16};
 Beam front{{-1,-1,2},{2,0,0},{0,2,0},{0,0,-1},{8,0,0},48},back{{-1,-1,-2},{2,0,0},{0,2,0},{0,0,1},{0,0,6},48};
 Config c;c.depth=2;c.diffuseSamples=0;c.maxRays=100000;c.maxRecords=100000;
 Config sc=c;sc.sidedIncident=true;
 Field legacy,sided;assert(legacy.bake({p},{front,back},c,1)&&sided.bake({p},{front,back},sc,1));assert(legacy.traceRays==sided.traceRays);
 double maxDiff=0;uint64_t checks=0;RGB total0{},total1{};
 for(unsigned i=0;i<=p.grid;i++)for(unsigned j=0;j<=p.grid;j++)for(unsigned k=0;k<8;k++){
  RGB a=sided.fluxSide(0,i,j,k,0,1),b=sided.fluxSide(0,i,j,k,1,1),l=legacy.flux(0,i,j,k,1);
  assert(a.g==0&&a.b==0&&b.r==0&&b.g==0);checks+=4;
  assert(err(sided.flux(0,i,j,k,1),a+b)==0);maxDiff=std::max(maxDiff,err(a+b,l));assert(err(a+b,l)<1e-13);checks+=2;total0=total0+a;total1=total1+b;
 }
 assert(err(total0,front.flux)<1e-12&&err(total1,back.flux)<1e-12);
 Snapshot orig(legacy,1),now(sided,1);Stats q;auto f=now.trace({0,0,1},{0,0,-1},q),b=now.trace({0,0,-1},{0,0,1},q);
 auto before=orig.trace({0,0,1},{0,0,-1},q),beforeB=orig.trace({0,0,-1},{0,0,1},q);
 assert(f.r>0&&f.g==0&&f.b==0&&b.b>0&&b.r==0&&b.g==0&&err(before,beforeB)==0&&err(f+b,before)<1e-12);
 auto a=now.at(0,1,1,{0,0,1},q),z=now.at(0,1,1,{0,0,-1},q);assert(err(f,a)==0&&err(b,z)==0);
 Field one;assert(one.bake({p},{front},sc,3));Snapshot only(one,3);assert(err(only.trace({0,0,1},{0,0,-1},q),f)==0&&only.trace({0,0,-1},{0,0,1},q).peak()==0);
 assert(only.incidentBytes()==orig.incidentBytes());assert(now.incidentBytes()==2*orig.incidentBytes());
 // Geometry orientation change must swap internal sides, but not physical visible colours.
 Panel flipped=p;flipped.p.x+=2;flipped.u=flipped.u*(-1);Field mirror;assert(mirror.bake({flipped},{front,back},sc,5));Snapshot ms(mirror,5);
 assert(err(ms.trace({0,0,1},{0,0,-1},q),f)<1e-12&&err(ms.trace({0,0,-1},{0,0,1},q),b)<1e-12);
 // Receiver-side illumination cannot leak across side through a cue.
 auto rays=sided.traceRays;assert(sided.cue(0,{0,8,0},1));Snapshot green(sided,1);auto g=green.trace({0,0,1},{0,0,-1},q);
 assert(g.r==0&&g.g>0&&g.b==0&&err(g,{0,f.r,0})<1e-12&&err(green.trace({0,0,-1},{0,0,1},q),b)==0&&err(now.trace({0,0,1},{0,0,-1},q),f)==0&&sided.traceRays==rays);
 // Actual movable blocker on +normal side leaves back side invariant; exact fresh solve and reversal.
 Panel block{{-1.1,-1.1,1},{2.2,0,0},{0,2.2,0},black,0,4};Field ob;assert(ob.bake({p,block},{front,back},sc,7));Snapshot blk(ob,7);
 assert(blk.trace({0,0,.5},{0,0,-1},q).peak()==0&&err(blk.trace({0,0,-1},{0,0,1},q),b)<1e-12);
 Panel moved=block;moved.p.x=10;assert(ob.movePanel(1,moved.p,8));Field fresh;assert(fresh.bake({p,moved},{front,back},sc,8));assert(ob.output(8).size()==fresh.output(8).size());for(size_t i=0;i<fresh.output(8).size();i++){assert(err(ob.output(8)[i],fresh.output(8)[i])==0);++checks;}
 Snapshot unblk(ob,8);assert(err(unblk.trace({0,0,.5},{0,0,-1},q),f)<1e-12);assert(ob.movePanel(1,block.p,9));Snapshot blk2(ob,9);assert(blk2.trace({0,0,.5},{0,0,-1},q).peak()==0);
 try{legacy.fluxSide(0,0,0,0,0,1);assert(false);}catch(const std::logic_error&){}
 try{ob.fluxSide(0,0,0,0,0,7);assert(false);}catch(const std::logic_error&){}
 std::cout<<std::setprecision(12)<<"front_total "<<total0.r<<" back_total "<<total1.b<<" front_diffuse "<<f.r<<" back_diffuse "<<b.b<<" legacy_back_red "<<beforeB.r<<" legacy_front_blue "<<before.b<<" max_combined_difference "<<maxDiff<<" legacy_snapshot_bytes "<<orig.incidentBytes()<<" sided_bytes "<<now.incidentBytes()<<" one_lit_side_bytes "<<only.incidentBytes()<<" source_rays "<<rays<<" checked "<<checks<<" orientation/cue/blocked/move/reverse/stale/same_source PASS\n";
}
