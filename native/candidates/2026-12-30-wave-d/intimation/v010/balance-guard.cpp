#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-sensory.hpp"
#include <cassert>
#include <cstdio>
void Frame::lensBand(int,int){}
void same(const BalanceWalker&a,const BalanceWalker&b){auto&x=a.sample().state;auto&y=b.sample().state;assert((x.root-y.root).len()==0&&(x.velocity-y.velocity).len()==0&&x.phase==y.phase&&x.steps==y.steps&&x.yaw==y.yaw&&x.balance.leanPitch==y.balance.leanPitch&&x.balance.leanRoll==y.balance.leanRoll&&(x.commandAcceleration-y.commandAcceleration).len()==0);for(int k=0;k<2;k++)assert((x.feet[k].p-y.feet[k].p).len()==0&&x.feet[k].heading==y.feet[k].heading);auto p=a.balancePhysical(),q=b.balancePhysical();assert((p.com-q.com).length()==0&&(p.cop-q.cop).length()==0&&p.mass==q.mass&&p.ix==q.ix&&p.iz==q.iz);}
int main(){
 assert(teef_human::load());ri::Floor ground=[](double,double){return 0.;};ri::GroundControl policy;policy.expected=ground;bool invalid=false;std::function<float(V)> a=[&](V){return invalid?NAN:0.f;},b=[](V){return 0.f;};
 BalanceWalker A(8,0,ground,policy,a,8.,true),B(8,0,ground,policy,b,8.,true);double maxForce=0;for(int t=0;t<360;t++){
  double y=std::clamp((t-160)*.009,0.,.9);ri::Intent i{t<20||t>=320?ri::P{}:ri::P{1.2*sin(y),0,1.2*cos(y)}};
  if(t==125){unsigned rejects=0;try{A.step(i,-1.);}catch(const std::invalid_argument&){rejects++;}try{A.step({{NAN,0,0}},1./60.);}catch(const std::invalid_argument&){rejects++;}assert(rejects==2);same(A,B);invalid=true;for(int j=0;j<8;j++){A.step(i,1./60.);same(A,B);}invalid=false;}
  auto&s=A.step(i,1./60.);B.step(i,1./60.);same(A,B);
  maxForce=std::max(maxForce,s.state.commandAcceleration.flat()*A.balancePhysical().mass);
 }
 assert(A.rejected==8&&maxForce<=165.0001);
 bool badPayload=false;try{BalanceWalker impossible(8,0,ground,policy,b,-1.,true);}catch(const std::invalid_argument&){badPayload=true;}assert(badPayload);
 std::vector<ri::P> p{{0,0,0},{1,0,0},{1,0,1},{0,0,1},{.5,0,.4}};auto h=convexSupport(p);assert(h.size()==4&&(projectSupport(h,{.5,0,.5})-ri::P{.5,0,.5}).flat()==0&&(projectSupport(h,{2,0,.5})-ri::P{1,0,.5}).flat()<1e-12);
 printf("PASS exact 360 accepted native model steps, 8 malformed surface rollbacks, invalid dt/intent and negative parcel input rejected, convex support projection checks, max commanded horizontal force %.9g N (authored budget, not measured ground force).\n",maxForce);
}
