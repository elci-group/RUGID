#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-sensory.hpp"
#include <cassert>
#include <cstdio>
void Frame::lensBand(int,int){}
void equal(const SensorWalker&a,const SensorWalker&b){
 auto&x=a.sample().state;auto&y=b.sample().state;assert((x.root-y.root).len()==0&&x.phase==y.phase&&x.steps==y.steps&&x.yaw==y.yaw&&x.pelvis==y.pelvis);
 for(int i=0;i<2;i++)assert((x.feet[i].p-y.feet[i].p).len()==0&&x.feet[i].heading==y.feet[i].heading&&x.feet[i].planted==y.feet[i].planted);
 auto u=a.catalogue(),v=b.catalogue();for(size_t j=0;j<u.size();j++){auto p=u[j].signal,q=v[j].signal;assert(p.known==q.known&&p.confidence==q.confidence&&p.age==q.age&&p.value==q.value&&p.velocity==q.velocity);}
 assert(a.advice().residual==b.advice().residual&&a.advice().headRoll==b.advice().headRoll&&a.advice().headPitch==b.advice().headPitch&&a.advice().gain==b.advice().gain);
}
int main(){
 assert(teef_human::load());auto floor=[](double,double){return 0.;};ri::GroundControl policy;policy.expected=floor;bool bad=false;std::function<float(V)> a=[&](V){return bad?NAN:0.f;},b=[](V){return 0.f;};SensorWalker A(8,0,floor,policy,a),B(8,0,floor,policy,b);
 for(int t=0;t<300;t++){ri::Intent i{{t>140?.6:0.,0,t<260?1.2:0.}};SenseAvailability mask;if(t%7==0)mask.enabled[unsigned(ri::SenseChannel::ObservedTerrain)]=false;
  if(t==65){int invalid=0;auto invalidInput=mask;invalidInput.age[0]=-1.;try{A.step(i,1./60.,invalidInput);}catch(const std::invalid_argument&){++invalid;}invalidInput=mask;invalidInput.terrainNoise=NAN;try{A.step(i,1./60.,invalidInput);}catch(const std::invalid_argument&){++invalid;}try{A.step(i,.1,mask);}catch(const std::invalid_argument&){++invalid;}assert(invalid==3);equal(A,B);
    bad=true;for(int j=0;j<9;j++){A.step(i,1./60.,mask);equal(A,B);}bad=false;assert(A.rejected==9);
  }
  A.step(i,1./60.,mask);B.step(i,1./60.,mask);equal(A,B);
 }
 auto r=ri::SenseFusion{};ri::SensoryFrame f{};f.channels[0].confidence=1.5;bool rejected=false;try{r.update(f,1./60.);}catch(const std::invalid_argument&){rejected=true;}assert(rejected);
 printf("PASS exact 300 accepted steps, 8,400 named packet comparisons, 3 malformed input checks, 9 invalid native surface rollbacks then resumed exact, out-of-range confidence rejected.\n");
}
