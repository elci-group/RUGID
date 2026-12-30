#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-sensory.hpp"
#include <cassert>
#include <cstdio>
void Frame::lensBand(int,int){}
void same(const SensorWalker&a,const SensorWalker&b){auto&x=a.sample().state;auto&y=b.sample().state;assert((x.root-y.root).len()==0&&x.yaw==y.yaw&&x.phase==y.phase&&x.steps==y.steps&&x.turn.curvature==y.turn.curvature);for(int i=0;i<2;i++)assert((x.feet[i].p-y.feet[i].p).len()==0&&x.feet[i].heading==y.feet[i].heading);auto p=a.catalogue(),q=b.catalogue();for(size_t j=0;j<p.size();j++)assert(p[j].signal.value==q[j].signal.value&&p[j].signal.known==q[j].signal.known);}
int main(){
 assert(teef_human::load());assert(teef_human::orientationBankValid());const ri::Floor ground=[](double,double){return 0.;};ri::GroundControl policy;policy.expected=ground;bool malformed=false;std::function<float(V)> A=[&](V){return malformed?NAN:0.f;},B=[](V){return 0.f;};TurnWalker a(8,0,ground,policy,A),b(8,0,ground,policy,B);
 // No walking request, so no body spin or planted ankle-heading update.
 for(int t=0;t<120;t++){double q=t*.07;auto&s=a.step({{.01*sin(q),0,.01*cos(q)}},1./60.);assert(s.state.yaw==0&&s.state.root.flat()==0&&s.state.feet[0].heading==0&&s.state.feet[1].heading==0&&s.state.steps==0);b.step({{.01*sin(q),0,.01*cos(q)}},1./60.);}
 same(a,b);
 auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});teef_human::contactAuditOnly=true;double shaftChange=0,endpointError=0;uint64_t labels=0;
 for(int t=0;t<360;t++){
  double y=std::clamp((t-50)*.013,0.,1.7);ri::Intent intent{{1.25*sin(y),0,1.25*cos(y)}};
  if(t==120){try{a.step(intent,.1);}catch(const std::invalid_argument&){}same(a,b);malformed=true;for(int n=0;n<6;n++){a.step(intent,1./60.);same(a,b);}malformed=false;}
  a.step(intent,1./60.);b.step(intent,1./60.);same(a,b);auto packets=a.catalogue();const auto&phy=a.physical();
  assert(packets[17].signal.value==phy.soleLoad[1]&&packets[18].signal.value==phy.soleLoad[0]);labels+=2;
  auto&s=a.sample().state;if(s.swing>=0){int index=s.swing==1?5:6;assert(!packets[index].signal.known);labels++;}
  if(t%24==0){
   auto p=a.pose();f->eye=p.root+V{1,1,2};teef_human::draw(*f,p,8,true);assert(teef_human::groundAudit.valid);auto with=teef_human::turnActualLinks;auto j0=teef_human::kneeActual;
   p.turningWalk=false;teef_human::draw(*f,p,8,true);auto without=teef_human::turnActualLinks;auto j1=teef_human::kneeActual;
   for(int si=0;si<2;si++){int j=4+si*21,k=teef_human::population[8].seg[j].a.x<0?0:1;const auto&S=teef_human::population[8].seg;
    endpointError=std::max({endpointError,double((with[j].at(S[j].a)-without[j].at(S[j].a)).length()),double((with[j].at(S[j+1].a)-without[j].at(S[j+1].a)).length()),double((j0[k].m-j1[k].m).length())});
    shaftChange=std::max(shaftChange,double((with[j].q.apply(V{1,0,0})-without[j].q.apply(V{1,0,0})).length()));
   }
  }
 }
 assert(a.rejected==6&&a.sample().state.steps>4&&shaftChange>.02&&endpointError<6e-6);
 printf("PASS 120 static pivot-refusal ticks; exact 360 accepted duplicate turn ticks; 6 malformed-surface rollbacks; %llu native semantic L/R packet checks; independent actual thigh twist A/B changes shaft orientation %.7g with endpoint residual %.9g m.\n",(unsigned long long)labels,shaftChange,endpointError);
}
