#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-sensory.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>
void Frame::lensBand(int,int){}
int main(){
 assert(teef_human::load());auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});teef_human::contactAuditOnly=true;
 std::ofstream trace("matched-trace.csv");trace.precision(10);trace<<"actor,payload,mode,tick,root_x,root_z,speed,straight_path,com_x,com_z,cop_x,cop_z,filtered_com_speed,contact_demand_error,capture_error,grip_error,torso_pitch,load_right,load_left,stance_right,stance_left\n";
 for(unsigned who:{3u,8u})for(double payload:{0.,8.})for(int mode:{0,1}){
  ri::Floor ground=[](double,double){return 0.;};ri::GroundControl policy;policy.expected=ground;std::function<float(V)> query=[](V){return 0.f;};BalanceWalker w(who,who%2,ground,policy,query,payload,mode!=0);
  ri::P oldVel{},oldAcc{},prevCom{},filter{};bool warm=false;double path=0,acc2=0,jerk2=0,vMin=1e6,vMax=0,vSum=0,v2=0,comVel=0,comVel2=0,comDemand=0,comCapture=0,stopGap=0;int first2m=-1,low=0,n=0,move=0;double peakJerk=0;
  for(int t=0;t<480;t++){
   auto old=w.sample().state;double y=std::clamp((t-240)*.009,0.,1.2);ri::P desire=t<60||t>=420?ri::P{}:ri::P{1.25*sin(y),0,1.25*cos(y)};
   auto&s=w.step({desire},1./60.);auto p=w.pose();f->eye=p.root+V{1,1,2};teef_human::draw(*f,p,who,true);auto&r=teef_human::groundAudit;assert(r.valid);
   auto actual=teef_human::resolvedNativePose;AcceptedSensorSample snap;assert(sampleAccepted(actual,r,s,who,snap));const auto&S=teef_human::population[who].seg;float hip=.5f*(S[4].a.y+S[25].a.y);V origin=actual.pelvis-Y*hip;auto world=[&](V v){return origin+actual.right*v.x+actual.up*v.y+actual.forward*v.z;};
   for(int si=0;si<2;si++){int j=1+21*si,k=S[j].a.x<0?0:1;auto&L=teef_human::turnActualLinks;actual.arms[k][0]=world(L[j].at(S[j].a));actual.arms[k][1]=world(L[j+1].at(S[j+1].a));actual.arms[k][2]=world(L[j+2].at(S[j+2].a));auto q=teef_human::kneeActual[k];unsigned z=k?unsigned(ri::Region::RightHip):unsigned(ri::Region::LeftHip);snap.points[z]=q.a;snap.points[z+1]=q.m;snap.points[z+2]=q.e;}
   auto m=measureBalance(actual,r,snap,who,735./9.81);assert(m.valid);
   ri::P com{m.com.x,0,m.com.z};if(!warm){prevCom=com;warm=true;}ri::P cv=(com-prevCom)*60.;prevCom=com;auto prev=filter;filter=ri::lerp(filter,cv,.25);ri::P ca=(filter-prev)*60.;ri::P req=com-ca*(m.height/9.81),cap=com+filter*sqrt(m.height/9.81);
   double demand=(req-projectSupport(m.hull,req)).flat(),capture=(cap-projectSupport(m.hull,cap)).flat();
   auto v=s.state.velocity,acc=(v-oldVel)*60.,jerk=(acc-oldAcc)*60.;oldVel=v;oldAcc=acc;
   if(t>=60&&t<240){path+=(s.state.root-old.root).flat();if(first2m<0&&path>=2.)first2m=t-60+1;}
   if(t>=120&&t<235){n++;vSum+=v.flat();v2+=v.flat()*v.flat();vMin=std::min(vMin,v.flat());vMax=std::max(vMax,v.flat());low+=v.flat()<.4;comVel+=filter.flat();comVel2+=filter.flat()*filter.flat();}
   if(t>=60&&t<420){move++;acc2+=acc.flat()*acc.flat();jerk2+=jerk.flat()*jerk.flat();peakJerk=std::max(peakJerk,jerk.flat());comDemand+=demand;comCapture+=capture;}
   if(t>=430)stopGap+=hypot(m.com.x-m.cop.x,m.com.z-m.cop.z);
   trace<<who<<','<<payload<<','<<mode<<','<<t<<','<<s.state.root.x<<','<<s.state.root.z<<','<<v.flat()<<','<<path<<','<<m.com.x<<','<<m.com.z<<','<<m.cop.x<<','<<m.cop.z<<','<<filter.flat()<<','<<demand<<','<<capture<<','<<m.gripError<<','<<actual.torsoPitch<<','<<r.vertical[0]<<','<<r.vertical[1]<<','<<s.state.feet[0].planted<<','<<s.state.feet[1].planted<<'\n';
  }
  double mean=vSum/n,cm=comVel/n;
  printf("actor=%u payload=%.0f mode=%d speedMean=%.9g speedStd=%.9g speedMin=%.9g speedMax=%.9g low=%d straightPath=%.9g timeTo2m=%.9g jerkRMS=%.9g jerkPeak=%.9g filteredCOMSpeedMean=%.9g filteredCOMSpeedStd=%.9g COMdemandError=%.9g COMcaptureError=%.9g staticCOMCOP=%.9g rejected=%llu\n",who,payload,mode,mean,sqrt(std::max(0.,v2/n-mean*mean)),vMin,vMax,low,path,first2m/60.,sqrt(jerk2/move),peakJerk,cm,sqrt(std::max(0.,comVel2/n-cm*cm)),comDemand/move,comCapture/move,stopGap/50.,(unsigned long long)w.rejected);fflush(stdout);assert(w.rejected==0&&first2m>0);
 }
}
