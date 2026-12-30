#include "profiles.hpp"
#include <iostream>
#include <iomanip>
#include <vector>
#include <cassert>
#include <future>
#include <fstream>
#include <cstring>
using namespace ri;
static P desired(int t,int fixture){
 if(t<60||t>=480)return {};
 if(fixture==0)return {0,0,1.25};
 if(fixture==1){if(t<200)return {0,0,1.05};if(t<340)return {.85,0,.6};return {1.,0,0};}
 if(fixture==2)return {0,0,1.1};
 if(fixture==3)return {0,0,1.1}; // inaccessible step, must stop rather than cross
 return {};
}
static double floorAt(int fixture,double x,double z){(void)x;if(fixture==2)return .032*std::sin(z*2.0)+.015*z;if(fixture==3)return z>=1.35?.45:0.;return 0.;}
struct Trace{std::vector<Sample> q;double slip=0,minClear=1e9,maxReachError=0,maxPelvisStep=0,maxSwingDelta=0,distance=0,endSpeed=0;int stanceChecks=0,steps=0,limited=0,blocked=0;};
Trace run(unsigned who,int fixture){
 Gait g(profiles[who],[fixture](double x,double z){return floorAt(fixture,x,z);});
 g.reset();Trace out;auto last=g.sample();
 for(int t=0;t<600;t++){
  auto s=g.step({desired(t,fixture)},1./60.);
  for(int k=0;k<2;k++){
   const auto &f=s.state.feet[k],&p=last.state.feet[k];const auto&leg=profiles[who].leg[k];
   if(f.planted&&p.planted){assert(f.heading==p.heading);out.slip=std::max(out.slip,(f.p-p.p).len());out.stanceChecks++;}
   assert(s.groundNormal[k].finite()&&std::abs(s.groundNormal[k].len()-1)<1e-9);if(f.planted)assert((f.p-f.anchor).len()<1e-12);
   double clear=f.p.y-floorAt(fixture,f.p.x,f.p.z)-leg.sole;out.minClear=std::min(out.minClear,clear);
   double length=(s.hips[k]-f.p).len();out.maxReachError=std::max(out.maxReachError,length-(leg.upper+leg.lower-.001999));
   out.maxSwingDelta=std::max(out.maxSwingDelta,(f.p-p.p).len());
  }
  out.maxPelvisStep=std::max(out.maxPelvisStep,std::abs(s.state.pelvis-last.state.pelvis));out.q.push_back(s);last=s;
 }
 out.steps=last.state.steps;out.distance=last.state.root.flat();out.endSpeed=last.state.velocity.flat();out.limited=last.state.limitedTicks;out.blocked=last.state.blockedTicks;
 assert(out.slip<1e-12&&out.minClear>=-1e-9&&out.maxReachError<1e-8&&out.maxPelvisStep<=.01000001&&out.endSpeed<.065);
 if(fixture==3){assert(last.state.root.z<=1.18+1e-8&&last.state.root.z>0.75&&out.blocked>0&&out.steps>=2);}else{assert(out.distance>4.0&&out.steps>=11);} 
 return out;
}
static void negatives(){
 Gait g(profiles[0],[](double,double){return 0.;});g.reset();auto a=g.state();
 int rejected=0;for(auto arg:std::array<double,4>{{0.,-.02,.1,NAN}}){try{g.step({{0,0,1}},arg);}catch(const std::invalid_argument&){++rejected;}}
 try{g.step({{0,1,1}},1./60.);}catch(const std::invalid_argument&){++rejected;}
 try{g.step({{NAN,0,1}},1./60.);}catch(const std::invalid_argument&){++rejected;}
 assert(rejected==6&&(g.state().root-a.root).len()==0&&g.state().steps==a.steps);
 auto x=std::async(std::launch::async,[]{return run(0,0);});auto y=std::async(std::launch::async,[]{return run(9,2);});
 auto xx=x.get(),yy=y.get();auto refx=run(0,0),refy=run(9,2);
 for(size_t i=0;i<600;i++){assert((xx.q[i].state.root-refx.q[i].state.root).len()==0&&(yy.q[i].state.root-refy.q[i].state.root).len()==0);for(int k=0;k<2;k++){assert((xx.q[i].state.feet[k].p-refx.q[i].state.feet[k].p).len()==0&&(yy.q[i].state.feet[k].p-refy.q[i].state.feet[k].p).len()==0);}}
 std::cerr<<"Six invalid inputs rejected without root state change; parallel independent replay exact.\n";
}
int main(int argc,char**argv){negatives();
 const char*path=argc>1?argv[1]:"trace.csv";std::ofstream o(path);o<<std::setprecision(12)<<"actor,fixture,tick,root_x,root_y,root_z,pelvis,yaw,left_x,left_y,left_z,left_planted,right_x,right_y,right_z,right_planted,steps,constrained,planned,landed,phase,motion_weight,settling\n";
 for(unsigned k=0;k<10;k++)for(int i=0;i<4;i++){
  auto a=run(k,i);auto b=run(k,i);assert(a.q.size()==b.q.size());
  for(size_t t=0;t<a.q.size();t++){auto&x=a.q[t].state;auto&y=b.q[t].state;assert((x.root-y.root).len()==0&&x.pelvis==y.pelvis&&x.yaw==y.yaw&&x.phase==y.phase&&x.steps==y.steps&&x.dual==y.dual&&x.motionWeight==y.motionWeight&&x.settling==y.settling);
   for(int j=0;j<2;j++)assert((x.feet[j].p-y.feet[j].p).len()==0&&x.feet[j].planted==y.feet[j].planted&&x.feet[j].heading==y.feet[j].heading&&(a.q[t].groundNormal[j]-b.q[t].groundNormal[j]).len()==0);
   o<<k<<","<<i<<","<<t<<","<<x.root.x<<","<<x.root.y<<","<<x.root.z<<","<<x.pelvis<<","<<x.yaw;
   for(int j=0;j<2;j++){auto p=x.feet[j].p;o<<","<<p.x<<","<<p.y<<","<<p.z<<","<<x.feet[j].planted;}
   auto&s=a.q[t];o<<","<<x.steps<<","<<s.constrained<<","<<s.planned<<","<<s.landed<<","<<phaseOf(x)<<","<<x.motionWeight<<","<<x.settling<<"\n";
  }
  std::cout<<k<<" "<<i<<" distance "<<a.distance<<" steps "<<a.steps<<" blocked "<<a.blocked<<" limited "<<a.limited<<" slip "<<a.slip<<" minClear "<<a.minClear<<" maxReachError "<<a.maxReachError<<" maxPelvisStep "<<a.maxPelvisStep<<" maxFootStep "<<a.maxSwingDelta<<" stanceChecks "<<a.stanceChecks<<"\n";
 }
}
