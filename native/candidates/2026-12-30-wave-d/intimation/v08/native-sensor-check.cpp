#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-sensory.hpp"
#include "fixtures.hpp"
#include <cassert>
#include <cstdio>
void Frame::lensBand(int,int){}
int main(int argc,char**argv){
 int lod=argc>1?atoi(argv[1]):0;assert(lod>=0&&lod<3);assert(teef_human::load());auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});teef_human::contactAuditOnly=true;
 for(int kind=0;kind<4;kind++){uint64_t poses=0,shoeVerts=0,knownRegion=0,allRegion=0,stancePairs=0,detected=0,ready=0,response=0,invalid=0,unknownFoot=0;
  double minClear=1e6,minForward=1e6,maxHead=0,maxShift=0,maxForce=0,maxPoseDiff=0,maxConf=0;
  teef_human::walkAudit={};
  for(unsigned who=0;who<10;who++){
   GroundFixture terrain{kind};ri::Floor ground=[&](double x,double z){return terrain.h(x,z);};ri::GroundControl policy;policy.expected=[&](double x,double z){return kind==3?0.:ground(x,z);};std::function<float(V)> query=[&](V p){return float(ground(p.x,p.z));};SensorWalker walker(who,who%2,ground,policy,query,735.);
   int start=-1,trigger=-1;ri::P plan{};double ph=0;uint64_t nStep=0;
   for(int t=0;t<240;t++){
    auto prior=walker.sample().state;double yaw=t<100?0:std::min(1.1,(t-100)*.016);ri::P cmd=t<12||t>215?ri::P{}:ri::P{1.2*sin(yaw),0,1.2*cos(yaw)};
    auto&s=walker.step({cmd},1./60.);auto&a=walker.advice();auto&obs=walker.observations();
    if(kind==3&&s.planned&&start<0&&s.state.swing>=0){start=t;plan=s.state.end;ph=s.state.headingEnd;nStep=s.state.steps;}
    if(kind==3&&trigger<0&&start>=0&&t>=start+3&&s.state.swing>=0&&s.state.steps==nStep){terrain.active=true;terrain.centre=plan+ri::rotate({.008,0,.04},ph);terrain.yaw=ph;trigger=t;}
    auto p=walker.pose();f->eye=p.root+V{1,1,lod==0?2.f:lod==1?20.f:45.f};teef_human::draw(*f,p,who,(t%2)==0);auto&r=teef_human::groundAudit;assert(r.valid);
    ++poses;detected+=a.detected;ready+=a.ready;response+=s.state.response;maxConf=std::max(maxConf,a.reliability);maxHead=std::max(maxHead,std::max(std::abs(a.headRoll),std::abs(a.headPitch)));maxShift=std::max(maxShift,(s.state.end-s.state.originalEnd).flat());maxForce=std::max(maxForce,std::abs(r.total-735.));
    auto packets=walker.catalogue();for(auto&v:obs.regions){allRegion++;knownRegion+=v.known;}
    for(int k=0;k<2;k++){
     if(s.state.swing==k){assert(!packets[5+k].signal.known&&r.vertical[k]==0);unknownFoot++;}
     if(prior.feet[k].planted&&s.state.feet[k].planted){assert((prior.feet[k].p-s.state.feet[k].p).len()==0&&prior.feet[k].heading==s.state.feet[k].heading);stancePairs++;}
     auto j=teef_human::kneeActual[k];V d=(j.e-j.a).normal(),b=(j.m-j.a)-d*(j.m-j.a).dot(d),fw=(p.forward-d*p.forward.dot(d)).normal();minForward=std::min(minForward,double(b.dot(fw)));
     if(lod==0){const auto&snap=walker.physical();int q=k?unsigned(ri::Region::RightKnee):unsigned(ri::Region::LeftKnee);maxPoseDiff=std::max(maxPoseDiff,double((snap.points[q]-j.m).length()));}
     for(auto shoe:teef_human::emittedShoe[k]){shoeVerts++;minClear=std::min(minClear,double(shoe.y-query(shoe)));}
    }
   }invalid+=walker.rejected;assert(walker.sample().state.steps>=4);
  }
  const auto&w=teef_human::walkAudit;
  printf("kind=%d lod=%d poses=%llu sourceVertices=%llu regionsKnown=%llu regionsTotal=%llu stancePairs=%llu unknownAirborneContact=%llu detected=%llu ready=%llu response=%llu peakTargetShift=%.9g peakConfidence=%.9g peakHeadCorrection=%.9g minKneeForward=%.9g minClear=%.9g forceError=%.9g nearKneeSnapshotVsNative=%.9g boneChecks=%llu boneError=%.9g nonfinite=%llu rejected=%llu\n",kind,lod,(unsigned long long)poses,(unsigned long long)shoeVerts,(unsigned long long)knownRegion,(unsigned long long)allRegion,(unsigned long long)stancePairs,(unsigned long long)unknownFoot,(unsigned long long)detected,(unsigned long long)ready,(unsigned long long)response,maxShift,maxConf,maxHead,minForward,minClear,maxForce,maxPoseDiff,(unsigned long long)w.lengthChecks,w.maxLengthError,(unsigned long long)w.nonfinite,(unsigned long long)invalid);
  fflush(stdout);assert(poses==2400&&invalid==0&&minClear>-.00001&&minForward>.001&&maxForce<1e-5&&maxPoseDiff<.0002&&w.maxLengthError<5e-6&&w.nonfinite==0);
  if(kind<3)assert(response==0);else assert(response>0);
 }
}
