#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-adapter.hpp"
#include "fixtures.hpp"
#include <cassert>
#include <cstdio>
void Frame::lensBand(int,int){}
struct Stat{
 unsigned long long n=0,plant=0,oldBad=0,oldStanceBad=0,newBad=0,shoes=0,below=0,stancePairs=0,invalid=0;
 double oldWorst=0,newMin=1e6,newMinDir=1.,flexMin=999,flexMax=0,lateralMax=0,legDelta=0,ankleDelta=0,hipDelta=0,minOldSole=0,minSole=1e6,minSupport=1e6,weightErr=0,maxPelvisTick=0,maxKneeTick=0;
 int oldActor=-1,oldTick=-1,oldKind=-1,oldLeg=-1;
};
struct Measure{double dir,offset,flex,side;};
Measure measure(teef_human::KneePoint j,V fw){V a=(j.e-j.a).normal(),m=j.m-j.a;V f=(fw-a*fw.dot(a)).normal(),side=cross(a,f).normal(),bend=m-a*m.dot(a);
 return {bend.normal().dot(f),bend.dot(f),acos(std::clamp(double((j.m-j.a).normal().dot((j.e-j.m).normal())),-1.,1.))*180/ri::pi,atan2(bend.dot(side),bend.dot(f))*180/ri::pi};}
int main(int argc,char**argv){
 int lod=argc>1?atoi(argv[1]):0;assert(lod>=0&&lod<3);assert(teef_human::load());
 auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});teef_human::contactAuditOnly=true;
 double maxWrist=0;
 for(int kind=0;kind<4;kind++){Stat stats{};teef_human::walkAudit={};for(unsigned who=0;who<10;who++){
  GroundFixture terrain{kind};ri::Floor h=[&](double x,double z){return terrain.h(x,z);};ri::GroundControl policy;policy.expected=[&](double x,double z){return kind==3?0.:h(x,z);};std::function<float(V)> query=[&](V p){return float(h(p.x,p.z));};
  GroundWalker walker(who,who%2,h,policy,query,735.);
  int firstPlan=-1,trigger=-1;ri::P planned{};double ph=0;std::array<teef_human::KneePoint,2> last{};
  for(int t=0;t<240;t++){
   double yaw=t<100?0:std::min(1.35,(t-100)*.018);ri::P cmd=t<12||t>215?ri::P{}:ri::P{1.23*sin(yaw),0,1.23*cos(yaw)};
   auto prior=walker.sample().state;auto&s=walker.step({cmd},1./60.);
   if(kind==3&&s.planned&&firstPlan<0&&s.state.swing>=0){firstPlan=t;planned=s.state.end;ph=s.state.headingEnd;}
   if(kind==3&&trigger<0&&firstPlan>=0&&t>=firstPlan+3&&s.state.swing>=0){terrain.active=true;terrain.centre=planned+ri::rotate({.008,0,.04},ph);terrain.yaw=ph;trigger=t;}
   auto p=walker.pose(),old=p;old.walkingHinge=false;
   f->eye=p.root+V{1,1,lod==0?2.f:lod==1?20.f:45.f};auto qa=teef_human::walkAudit;
   teef_human::draw(*f,old,who,true);assert(teef_human::groundAudit.valid);auto keys=teef_human::kneeActual;auto shoes=teef_human::emittedShoe;teef_human::walkAudit=qa;
   teef_human::draw(*f,p,who,(t%2)==0);assert(teef_human::groundAudit.valid);
   stats.weightErr=std::max(stats.weightErr,std::abs(teef_human::groundAudit.total-735.));
   for(int k=0;k<2;k++){
    const auto j=teef_human::kneeActual[k];bool planted=s.state.feet[k].planted;
    auto a=measure(keys[k],p.forward),b=measure(j,p.forward);
    stats.n++;if(planted)stats.plant++;
    if(a.offset<-.001){stats.oldBad++;stats.oldStanceBad+=planted;if(a.offset<stats.oldWorst){stats.oldWorst=a.offset;stats.oldActor=who;stats.oldTick=t;stats.oldKind=kind;stats.oldLeg=k;}}
    if(b.offset<-.000001)stats.newBad++;
    stats.newMin=std::min(stats.newMin,b.offset);stats.newMinDir=std::min(stats.newMinDir,b.dir);stats.flexMin=std::min(stats.flexMin,b.flex);stats.flexMax=std::max(stats.flexMax,b.flex);stats.lateralMax=std::max(stats.lateralMax,std::abs(b.side));
    stats.ankleDelta=std::max(stats.ankleDelta,double((j.e-keys[k].e).length()));stats.hipDelta=std::max(stats.hipDelta,double((j.a-keys[k].a).length()));
    if(t>0){stats.maxPelvisTick=std::max(stats.maxPelvisTick,double((j.a-last[k].a).length()));stats.maxKneeTick=std::max(stats.maxKneeTick,double((j.m-last[k].m).length()));}
    last[k]=j;
    if(planted&&prior.feet[k].planted){stats.stancePairs++;assert((prior.feet[k].p-s.state.feet[k].p).len()==0&&prior.feet[k].heading==s.state.feet[k].heading);}
    auto&out=teef_human::emittedShoe[k];assert(out.size()==shoes[k].size());stats.shoes+=out.size();
    double min=1e6;for(size_t vi=0;vi<out.size();vi++){auto q=out[vi];double gap=q.y-query(q);min=std::min(min,gap);stats.legDelta=std::max(stats.legDelta,double((q-shoes[k][vi]).length()));stats.minOldSole=std::min(stats.minOldSole,double(shoes[k][vi].y-query(shoes[k][vi])));}
    stats.minSole=std::min(stats.minSole,min);if(min<-.00001)stats.below++;
    if(planted){for(auto cell:teef_human::groundAudit.cells[k])min=std::min(min,double(cell.gap));stats.minSupport=std::min(stats.minSupport,min);}
   }
  }stats.invalid+=walker.rejected;
  assert(walker.sample().state.steps>=4);
 }
 auto w=teef_human::walkAudit;maxWrist=std::max(maxWrist,w.maxWristError);
 printf("kind=%d lod=%d knees=%llu planted=%llu oldPosterior=%llu oldStancePosterior=%llu oldWorst=%.9g newPosterior=%llu newMinimumOffset=%.9g newMinimumDir=%.9g flexRange=%.6g:%.6g maxLateral=%.7g maxAnkleDelta=%.9g maxHipDelta=%.9g sourceShoeVertices=%llu maxShoeDelta=%.9g minSole=%.9g below10um=%llu minSupport=%.9g stancePairs=%llu forceError=%.9g sourceLengthChecks=%llu sourceLengthError=%.9g wristError=%.9g maxHipTick=%.9g maxKneeTick=%.9g rejected=%llu worstActor=%d worstTick=%d worstLeg=%d\n",kind,lod,stats.n,stats.plant,stats.oldBad,stats.oldStanceBad,stats.oldWorst,stats.newBad,stats.newMin,stats.newMinDir,stats.flexMin,stats.flexMax,stats.lateralMax,stats.ankleDelta,stats.hipDelta,stats.shoes,stats.legDelta,stats.minSole,stats.below,stats.minSupport,stats.stancePairs,stats.weightErr,(unsigned long long)w.lengthChecks,w.maxLengthError,w.maxWristError,stats.maxPelvisTick,stats.maxKneeTick,stats.invalid,stats.oldActor,stats.oldTick,stats.oldLeg);fflush(stdout);
 assert(stats.n==4800&&stats.newBad==0&&stats.newMin>0&&stats.newMinDir>.9780&&stats.flexMin>=5.98&&stats.flexMax<=120.01&&stats.lateralMax<12.02&&stats.ankleDelta<2e-5&&stats.legDelta<2e-5&&stats.below==0&&stats.weightErr<1e-5&&w.maxLengthError<6e-6&&w.nonfinite==0&&stats.invalid==0);
 }
}
