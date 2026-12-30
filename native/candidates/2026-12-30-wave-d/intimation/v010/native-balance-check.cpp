#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-sensory.hpp"
#include <cassert>
#include <cstdio>
void Frame::lensBand(int,int){}
struct Metrics{uint64_t poses=0,locks=0,verts=0,bones=0,rejected=0,move=0,steady=0,low=0;double sourceCOMError=0,minClear=1e6,minKnee=1e6,loadErr=0,wristErr=0,gripErr=0,maxAccel=0,jerk2=0,peakJerk=0,velocity=0,velocity2=0,path=0,capError=0,copDemandError=0,stopCOMCOP=0,minSpeed=1e6,maxSpeed=0,loadShift=0;};
int main(int argc,char**argv){
 int lod=argc>1?atoi(argv[1]):0;assert(lod>=0&&lod<3&&teef_human::load());auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});teef_human::contactAuditOnly=true;
 for(double payload:{0.,8.})for(int grade:{0,1}){Metrics a{};teef_human::walkAudit={};
 for(unsigned who=0;who<10;who++){
  ri::Floor floor=[=](double x,double z){return grade?.018*x+.025*z:0.;};ri::GroundControl policy;policy.expected=floor;std::function<float(V)> query=[&](V p){return float(floor(p.x,p.z));};BalanceWalker w(who,who%2,floor,policy,query,payload,true);
  ri::P oldVel{},oldAcc{},comPrev{},comFiltered{},comAccPrev{};bool warm=false;
  for(int t=0;t<480;t++){
   auto prior=w.sample().state;double y=std::clamp((t-240)*.009,0.,1.2);ri::P desire=t<60||t>=420?ri::P{}:ri::P{1.25*sin(y),0,1.25*cos(y)};
   auto&s=w.step({desire},1./60.);auto p=w.pose();f->eye=p.root+V{1,1,lod==0?2.f:lod==1?20.f:45.f};teef_human::draw(*f,p,who,(t%2)==0);auto&r=teef_human::groundAudit;assert(r.valid);
   const auto&actual=teef_human::resolvedNativePose;AcceptedSensorSample snap;assert(sampleAccepted(actual,r,s,who,snap));
   // Independent actual near/far source kinematic endpoints, not the predicted knee pose.
   auto aPose=actual;const auto&S=teef_human::population[who].seg;float hip=.5f*(S[4].a.y+S[25].a.y);auto origin=actual.pelvis-actual.up*hip;auto world=[&](V v){return origin+actual.right*v.x+actual.up*v.y+actual.forward*v.z;};
   for(int si=0;si<2;si++){int j=1+21*si,k=S[j].a.x<0?0:1;auto&L=teef_human::turnActualLinks;
    aPose.arms[k][0]=world(L[j].at(S[j].a));aPose.arms[k][1]=world(L[j+1].at(S[j+1].a));aPose.arms[k][2]=world(L[j+2].at(S[j+2].a));
    auto q=teef_human::kneeActual[k];int z=k?unsigned(ri::Region::RightHip):unsigned(ri::Region::LeftHip);snap.points[z]=q.a;snap.points[z+1]=q.m;snap.points[z+2]=q.e;V d=(q.e-q.a).normal(),b=(q.m-q.a)-d*(q.m-q.a).dot(d),fw=(actual.forward-d*actual.forward.dot(d)).normal();a.minKnee=std::min(a.minKnee,double(b.dot(fw)));
    if(payload>0)a.gripErr=std::max(a.gripErr,double((aPose.arms[k][2]-actual.carryHandle[k]).length()));
    if(prior.feet[k].planted&&s.state.feet[k].planted){assert((prior.feet[k].p-s.state.feet[k].p).len()==0&&prior.feet[k].heading==s.state.feet[k].heading);a.locks++;}
    if(s.state.swing==k)assert(r.vertical[k]==0);
    for(auto v:teef_human::emittedShoe[k]){a.verts++;a.minClear=std::min(a.minClear,double(v.y-query(v)));}
   }
   auto bs=measureBalance(aPose,r,snap,who,735./9.81);assert(bs.valid);if(lod==0)a.sourceCOMError=std::max(a.sourceCOMError,double((bs.com-w.balancePhysical().com).length()));a.poses++;a.loadErr=std::max(a.loadErr,std::abs(r.total-(735+9.81*payload)));
   auto&n=s.state;auto vel=n.velocity,acc=(vel-oldVel)*60.,jerk=(acc-oldAcc)*60.;oldVel=vel;oldAcc=acc;
   if(t>=120&&t<235){a.steady++;a.velocity+=vel.flat();a.velocity2+=vel.flat()*vel.flat();a.minSpeed=std::min(a.minSpeed,vel.flat());a.maxSpeed=std::max(a.maxSpeed,vel.flat());a.low+=vel.flat()<.4;}
   if(t>=60&&t<240)a.path+=(n.root-prior.root).flat();if(t>=60&&t<420){a.move++;a.maxAccel=std::max(a.maxAccel,acc.flat());a.peakJerk=std::max(a.peakJerk,jerk.flat());a.jerk2+=jerk.flat()*jerk.flat();}
   ri::P com{bs.com.x,0,bs.com.z};if(!warm){comPrev=com;warm=true;}ri::P cv=(com-comPrev)*60.;comPrev=com;
   // Independent measured source-segment COM derivative, filtered with fixed
   // alpha for reporting. Same convention as all arms/legs including carry.
   auto prev=comFiltered;comFiltered=ri::lerp(comFiltered,cv,.25);auto ca=(comFiltered-prev)*60.;comAccPrev=ca;ri::P cp=com+comFiltered*sqrt(bs.height/9.81),want=com-ca*(bs.height/9.81);
   a.capError+=(cp-projectSupport(bs.hull,cp)).flat();a.copDemandError+=(want-projectSupport(bs.hull,want)).flat();
   if(t>=430)a.stopCOMCOP+=hypot(bs.com.x-bs.cop.x,bs.com.z-bs.cop.z);
  }
  a.rejected+=w.rejected;assert(w.sample().state.steps>=8);
 }
 auto&w=teef_human::walkAudit;double mean=a.velocity/a.steady;
 printf("payload=%.0f grade=%d lod=%d poses=%llu sourceVertices=%llu stancePairs=%llu boneChecks=%llu sourceLengthError=%.9g sourceCOMError=%.9g minKnee=%.9g minClear=%.9g loadError=%.9g gripError=%.9g wristError=%.9g speedMean=%.9g speedStd=%.9g speedMin=%.9g speedMax=%.9g belowPoint4=%llu meanPath=%.9g maxAccel=%.9g jerkRMS=%.9g jerkPeak=%.9g COMcaptureError=%.9g COMdemandError=%.9g staticCOMCOP=%.9g rejected=%llu\n",payload,grade,lod,(unsigned long long)a.poses,(unsigned long long)a.verts,(unsigned long long)a.locks,(unsigned long long)w.lengthChecks,w.maxLengthError,a.sourceCOMError,a.minKnee,a.minClear,a.loadErr,a.gripErr,w.maxWristError,mean,sqrt(std::max(0.,a.velocity2/a.steady-mean*mean)),a.minSpeed,a.maxSpeed,(unsigned long long)a.low,a.path/10.,a.maxAccel,sqrt(a.jerk2/a.move),a.peakJerk,a.capError/a.poses,a.copDemandError/a.poses,a.stopCOMCOP/500.,(unsigned long long)a.rejected);fflush(stdout);
 assert(a.poses==4800&&a.rejected==0&&a.minKnee>.001&&a.minClear>-.00001&&a.loadErr<1e-5&&a.gripErr<.002&&a.sourceCOMError<.0002&&w.maxLengthError<6e-6&&w.nonfinite==0);
 }
}
