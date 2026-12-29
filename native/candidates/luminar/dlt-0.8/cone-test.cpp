#include "luminar-view.hpp"
#include <cassert>
#include <iostream>
#include <iomanip>
using namespace luminar_unified;
static constexpr double PI=3.14159265358979323846;
double err(RGB a,RGB b){return std::max({std::abs(a.r-b.r),std::abs(a.g-b.g),std::abs(a.b-b.b)});}
RGB total(const Field& f,unsigned panel,uint64_t g,unsigned branch=0){RGB a{};auto&p=f.viewPanels(g).at(panel);for(unsigned y=0;y<=p.grid;y++)for(unsigned x=0;x<=p.grid;x++)a=a+f.flux(panel,x,y,branch,g);return a;}
// Independent receiver-area x source-area radiometric quadrature; geometry parallel to z.
double reference(Beam b,Panel p,unsigned N,double theta){
 Dir axis;unit(b.d,axis);double L=1/(len(cross(b.u,b.v))*PI*std::pow(std::sin(theta),2)*std::abs(axis.z)),sum=0;
 for(unsigned i=0;i<N;i++)for(unsigned j=0;j<N;j++){
  Dir a=b.p+b.u*((i+.5)/N)+b.v*((j+.5)/N);
  for(unsigned k=0;k<N;k++)for(unsigned m=0;m<N;m++){
   Dir z=p.p+p.u*((k+.5)/N)+p.v*((m+.5)/N)-a;double r2=z.dot(z);Dir d=z*(1/std::sqrt(r2));
   if(d.dot(axis)>=std::cos(theta))sum+=L*d.z*d.z/r2;
  }
 }
 return sum*len(cross(b.u,b.v))*len(cross(p.u,p.v))/double(N*N*N*N);
}
int main(){
 Material dark{{},{},{},1,1.45},white{{.7,.7,.7},{},{},1,1.45};
 Panel p{{-.5,-.5,2},{1,0,0},{0,1,0},dark,0,16};
 Beam b{{-.5,-.5,0},{1,0,0},{0,1,0},{0,0,1},{1,2,3},64};const double theta=.48;
 Config c;c.depth=2;c.diffuseSamples=4;c.apertureHalfAngle=theta;c.angularSamples=32;c.maxRays=8000000;
 uint64_t checks=0;double maxsum=0;
 for(Dir d:{Dir{0,0,1},Dir{0,.3,1},Dir{-.35,.25,1}}){
  b.d=d;Dir axis,normal;unit(d,axis);unit(cross(b.u,b.v),normal);
  for(unsigned cell=0;cell<4096;cell++){double sum=0;for(unsigned k=0;k<c.angularSamples;k++){auto q=coneSample(b,theta,c.angularSamples,cell,k);assert(q.share>0&&q.d.dot(axis)>=std::cos(theta)-1e-12&&q.d.dot(normal)>0&&std::abs(len(q.d)-1)<1e-13);checks+=4;sum+=q.share;}maxsum=std::max(maxsum,std::abs(sum-1));assert(std::abs(sum-1)<1e-13);++checks;}
  Field field;assert(field.bake({p},{b},c,1));auto T=total(field,0,1);double ref=reference(b,p,36,theta),delta=std::abs(T.r-ref);
  assert(delta<.005);assert(err(T,b.flux*T.r)<1e-10);auto& l=field.responses(1)[0].ledger;assert(err(l.escaped+l.absorbed+l.truncated+l.diffuse,{1,1,1})<1e-10);
  assert(l.absorbed.r>0&&l.escaped.r>0);
  std::cout<<"axis "<<d.x<<","<<d.y<<","<<d.z<<" reference "<<ref<<" actual "<<T.r<<" abs_error "<<delta<<" rays "<<field.traceRays<<" flux_bound "<<err(l.escaped+l.absorbed+l.diffuse+l.truncated,{1,1,1})<<"\n";
  // Matching camera and source definitions are required when source angular solve is active.
  luminar_view::Config vc;vc.apertureHalfAngle=theta;luminar_view::Snapshot snap(field,1,vc);luminar_view::Stats s;
  double rad=1/(PI*std::pow(std::sin(theta),2)*axis.z);auto L=snap.trace(axis*.5,axis*(-1),s);assert(s.apertureHits==1&&err(L,b.flux*rad)<1e-12);
  try{auto x=vc;x.apertureHalfAngle=.2;luminar_view::Snapshot mismatch(field,1,x);assert(false);}catch(const std::invalid_argument&){}
  auto prior=field.output(1);auto rays=field.traceRays;assert(field.cue(0,{2,4,6},1));assert(err(total(field,0,1),T*2)<1e-10&&field.traceRays==rays);
  auto updated=luminar_view::Snapshot(field,1,vc);assert(err(updated.trace(axis*.5,axis*(-1),s),L*2)<1e-12&&err(snap.trace(axis*.5,axis*(-1),s),L)==0);
  assert(field.cue(0,b.flux,1));assert(err(total(field,0,1),T)<1e-10);
 }
 // Broad catcher intercepts all cone rays. Blocker and source cache invalidation/rebuild.
 b.d={0,0,1};Panel all{{-4,-4,2},{8,0,0},{0,8,0},dark,0,16};Field catchall;assert(catchall.bake({all},{b},c,4));assert(err(total(catchall,0,4),b.flux)<1e-11);
 Panel blocker{{-3,-3,1},{6,0,0},{0,6,0},dark,0,8};Field blocked;assert(blocked.bake({p,blocker},{b},c,5));assert(total(blocked,0,5).peak()==0);
 auto moving=blocker;moving.p.x=20;assert(blocked.movePanel(1,moving.p,6));Field fresh;assert(fresh.bake({p,moving},{b},c,6));assert(blocked.output(6).size()==fresh.output(6).size());
 for(size_t i=0;i<fresh.output(6).size();i++)assert(err(blocked.output(6)[i],fresh.output(6)[i])==0);
 assert(total(blocked,0,6).peak()>0);assert(blocked.movePanel(1,blocker.p,7));assert(total(blocked,0,7).peak()==0);
 auto bad=c;bad.apertureHalfAngle=1.56;b.d={.8,0,1};Field no;assert(!no.bake({p},{b},bad,1));assert(!no.isReady(1));
 bad=c;bad.angularSamples=3;assert(!no.bake({p},{b},bad,1));bad=c;bad.maxRays=20;assert(!no.bake({p},{b},bad,1));
 std::cout<<"angular_checks "<<checks<<" projected_weight_error "<<maxsum<<" broad_catcher "<<total(catchall,0,4).r<<" blocked_move_reverse exact; cue snapshot exact; mismatch/budget/cone rejected\n";
}
