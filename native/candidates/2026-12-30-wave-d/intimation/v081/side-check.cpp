#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-sensory.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
void Frame::lensBand(int,int){}
static uint64_t h=1469598103934665603ULL;
template<class T> void hashval(T v){auto*p=(unsigned char*)&v;for(size_t n=0;n<sizeof(T);n++){h^=p[n];h*=1099511628211ULL;}}
int main(){
 assert(teef_human::load());size_t checks=0,asymmetric=0;
 const auto f=[](double,double){return 0.;};ri::GroundControl ctl;ctl.expected=f;std::function<float(V)> terrain=[](V){return 0.f;};
 for(unsigned who=0;who<10;who++){
  auto&S=teef_human::population[who].seg;assert(S[1].a.x<0&&S[5].a.x<0&&S[22].a.x>0&&S[26].a.x>0);checks+=4;
  SensorWalker w(who,0,f,ctl,terrain);
  for(int i=0;i<90;i++){
   auto prior=w.physical();auto&s=w.step({{i>=50?.3:0.,0,i>8&&i<85?1.1:0.}},1./60.);
   auto&g=w.physical();auto packets=w.catalogue();
   auto get=[&](const char* id)->ri::Signal{for(auto&p:packets)if(strcmp(p.id,id)==0)return p.signal;throw std::logic_error("missing");};
   for(int k=0;k<2;k++){
#ifdef OLD_LABELS
    const char side=k==0?'L':'R';
#else
    const char side=k==1?'L':'R';
#endif
    const auto lookup=[&](const char* base){std::string id=std::string(base)+side;return get(id.c_str());};
    auto v=lookup("leg.load.");assert(v.known&&v.value==g.soleLoad[k]);++checks;
    v=lookup("leg.pose.");assert(v.known&&v.value==g.flex[k]);++checks;
    v=lookup("leg.drive.");assert(v.known&&v.value==double(s.state.swing==k));++checks;
    v=lookup("foot.contact.");bool expected=g.planted[k]&&g.soleLoad[k]>1e-8;assert(v.known==expected);if(expected){assert(v.value==g.soleCop[k]&&v.velocity==g.soleLoad[k]);checks+=2;}++checks;
    auto wi=unsigned(k?ri::Region::RightWrist:ri::Region::LeftWrist),sh=unsigned(k?ri::Region::RightShoulder:ri::Region::LeftShoulder);
    v=lookup("arm.pose.");assert(v.known&&v.value==double(prior.points[wi].y));++checks;
    v=lookup("arm.drive.");assert(v.known&&v.value==double((g.points[wi]-g.points[sh]).dot(rv(ri::rotate({0,0,1},g.bodyYaw)))));++checks;
    hashval(s.state.feet[k].p.x);hashval(s.state.feet[k].p.y);hashval(s.state.feet[k].p.z);hashval(s.state.feet[k].heading);hashval(s.state.feet[k].planted);hashval(g.flex[k]);hashval(g.soleLoad[k]);hashval(g.soleCop[k]);
   }
   if(std::abs(g.soleLoad[0]-g.soleLoad[1])>1)asymmetric++;
   hashval(s.state.root.x);hashval(s.state.root.z);hashval(s.state.pelvis);hashval(s.state.yaw);hashval(s.state.phase);hashval(w.advice().gain);hashval(w.advice().residual);
  }
 }
 printf("PASS source side semantics for 10 actors, 900 native accepted sensor steps, %zu packet and source slot checks, %zu asymmetric load frames, exact geometry/fusion FNV %016llx\n",checks,asymmetric,(unsigned long long)h);
}
