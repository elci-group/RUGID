#include "luminar-view.hpp"
#include <cassert>
#include <cstring>
#include <iostream>
#include <chrono>
using namespace luminar_unified;
using luminar_view::Snapshot;
using luminar_view::Stats;
static uint64_t checks=0;
void chk(bool b){++checks;assert(b);}
bool eq(RGB a,RGB b){return a.r==b.r&&a.g==b.g&&a.b==b.b&&memcmp(&a,&b,sizeof(RGB))==0;}
void exact(const Field&a,const Field&b,uint64_t g){
 chk(a.viewPanels(g).size()==b.viewPanels(g).size());chk(a.sidedIncident(g)==b.sidedIncident(g));chk(a.sourceCone(g)==b.sourceCone(g));
 for(unsigned i=0;i<a.viewPanels(g).size();i++){unsigned n=a.viewPanels(g)[i].grid;
  for(unsigned x=0;x<=n;x++)for(unsigned y=0;y<=n;y++)for(unsigned k=0;k<8;k++){
   chk(eq(a.flux(i,x,y,k,g),b.flux(i,x,y,k,g)));
   chk(eq(a.irradiance(i,x,y,k,g),b.irradiance(i,x,y,k,g)));
   if(a.sidedIncident(g))for(unsigned s=0;s<2;s++){chk(eq(a.fluxSide(i,x,y,k,s,g),b.fluxSide(i,x,y,k,s,g)));chk(eq(a.irradianceSide(i,x,y,k,s,g),b.irradianceSide(i,x,y,k,s,g)));}
  }
 }
}
void snapshots(const Snapshot&a,const Snapshot&b){
 Stats q,r;chk(a.bound()==b.bound());
 for(int k=0;k<128;k++){
  double u=double(k%16)/15.,v=double(k/16)/7.;
  for(int side:{-1,1}){
   Dir eye{.3,.2,side*2.5};RGB x=a.at(0,u*2,v*2,eye,q),y=b.at(0,u*2,v*2,eye,r);chk(eq(x,y));chk(q.rays==r.rays&&q.first==r.first&&q.apertureHits==r.apertureHits&&q.skyHits==r.skyHits);
  }
 }
}
int main(){
 for(unsigned i=0;i<65536;i++){unsigned n=0;for(unsigned j=0;j<16;j++)n+=(i>>j)&1;chk(pop16(i)==n);}
 Material dif{{.63,.5,.7},{},{},.7,1.45},black{{},{},{},1,1.45},red{{.8,0,0},{},{},.4,1.45};
 Panel panel{{-1,-1,0},{2,0,0},{0,2,0},dif,0,16};Panel block{{-.4,-.4,1},{.8,0,0},{0,.8,0},black,0,8};Panel distant{{50,45,22},{1,0,0},{0,1,0},dif,0,32};
 Beam a{{-1,-1,2},{2,0,0},{0,2,0},{0,0,-1},{8,0,0},32},b{{-1,-1,-2},{2,0,0},{0,2,0},{0,0,1},{0,0,0},32};
 std::vector<Panel> panels{panel,block,distant};std::vector<Beam> beams{a,b};
 for(bool sided:{false,true}){
  Config c;c.depth=2;c.diffuseSamples=3;c.maxRays=1000000;c.maxRecords=150000;c.sidedIncident=sided;c.apertureHalfAngle=.15;c.angularSamples=4;
  Config sc=c;sc.sparseIncident=true;
  Field old,packed;chk(old.bake(panels,beams,c,1));chk(packed.bake(panels,beams,sc,1));chk(old.traceRays==packed.traceRays&&packed.packedIncident(1));chk(packed.activeIncidentRecords(1)<old.activeIncidentRecords(1));
  auto memoryOld=old.incidentBytes(1),memoryPacked=packed.incidentBytes(1);chk(memoryPacked<memoryOld);
  auto oldSnap=Snapshot(old,1,luminar_view::Config{5,3,1e-5,.15}),newSnap=Snapshot(packed,1,luminar_view::Config{5,3,1e-5,.15});
  snapshots(oldSnap,newSnap);exact(old,packed,1);chk(packed.debugExportBytes(1)==0);
  // Explicit old debug ABI exact, accounted, and releasable, including zero-to-colour cue.
  auto&exp=packed.output(1);chk(exp.size()==old.output(1).size());chk(!memcmp(exp.data(),old.output(1).data(),exp.size()*sizeof(RGB)));chk(packed.debugExportBytes(1)==exp.size()*sizeof(RGB));
  chk(old.cue(1,{0,5,4},1)&&packed.cue(1,{0,5,4},1));chk(!memcmp(packed.output(1).data(),old.output(1).data(),exp.size()*sizeof(RGB)));
  packed.releaseDenseExport(1);chk(packed.debugExportBytes(1)==0&&packed.incidentBytes(1)==memoryPacked);
  uint64_t rays=packed.traceRays;uint32_t seed=7;
  for(int i=0;i<132;i++){
   seed=1664525u*seed+1013904223u;unsigned id=seed%2;
   RGB flux{double((seed>>4)&31)*.14,double((seed>>11)&31)*.25,double((seed>>19)&31)*.1};
   if(i%17==0)flux={0,0,0};
   chk(old.cue(id,flux,1)&&packed.cue(id,flux,1));exact(old,packed,1);chk(packed.traceRays==rays);
   if(i%33==0){Snapshot x(old,1,{5,3,1e-5,.15}),y(packed,1,{5,3,1e-5,.15});snapshots(x,y);}
  }
  snapshots(oldSnap,newSnap); // previous immutable snapshot remains exact after all cues
  chk(packed.debugExportBytes(1)==0);
  chk(old.movePanel(1,{11,-.4,1},2)&&packed.movePanel(1,{11,-.4,1},2));exact(old,packed,2);
  chk(old.lastMoveRays==packed.lastMoveRays&&old.lastMoveSources==packed.lastMoveSources);
  chk(old.movePanel(1,block.p,3)&&packed.movePanel(1,block.p,3));exact(old,packed,3);
  chk(old.editOpaqueMaterial(1,red,4)&&packed.editOpaqueMaterial(1,red,4));exact(old,packed,4);
  chk(old.editOpaqueMaterial(1,black,5)&&packed.editOpaqueMaterial(1,black,5));exact(old,packed,5);
  chk(packed.lastMoveRays==old.lastMoveRays);
  chk(!packed.cue(0,{1,1,1},1));try{packed.incidentBytes(1);chk(false);}catch(const std::logic_error&){++checks;}
  chk(packed.invalidate(6));try{packed.output(5);chk(false);}catch(const std::logic_error&){++checks;}
  Config too=sc;too.maxRays=1;chk(!packed.bake(panels,beams,too,6));chk(!packed.isReady(6));
  std::cout<<"sided "<<sided<<" aggregate_old "<<memoryOld<<" aggregate_packed "<<memoryPacked<<" snapshot_old_allocated "<<oldSnap.incidentAllocatedBytes()<<" snapshot_new_allocated "<<newSnap.incidentAllocatedBytes()<<" packed_sides "<<newSnap.packedSides()<<" rays "<<rays<<" exact cues/moves/material/stale/zero-source/debug-export\n";
 }
 // Dense fallback: build synthetic support directly to exercise all sixteen-bit positions;
 // cost comparison and full support ranking independent of scene occupancy.
 IncidentGrid g;g.mask={0xffff,0x1001,0};g.base={0,16,18,18};chk(g.cheaper(18,48));chk(!g.cheaper(48,48));g.values.resize(18);for(unsigned i=0;i<18;i++)g.values[i]={double(i+1),0,0};for(unsigned i=0;i<16;i++)chk(g.index(i,16)==i);chk(g.index(16,16)==16&&g.index(28,16)==17&&g.index(32,16)==UINT32_MAX&&g.get(17,16).peak()==0);
 std::cout<<"checks "<<checks<<" PASS\n";
}
