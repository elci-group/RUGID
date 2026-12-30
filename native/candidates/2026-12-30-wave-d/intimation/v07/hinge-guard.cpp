#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-adapter.hpp"
#include <cassert>
#include <cstdio>
void Frame::lensBand(int,int){}
int main(){
 assert(teef_human::load());double worst=0;unsigned n=0;
 for(int s=0;s<41;s++)for(int h=0;h<73;h++){
  double flex=(6.2+s*2.8)*ri::pi/180.;double len=0;
  float u=.4123105626f,l=.4f;auto range=teef_human::WalkHinge::range(u,l);len=sqrt(u*u+l*l+2.*u*l*cos(flex));assert(len>=range.first&&len<=range.second);
  V hip{0,.9f,0},end{float(.12*sin(h*.13)),0,float(.18*cos(h*.13))};V ax=(end-hip).normal();end=hip+ax*float(len);
  V hint=hip+V{float(.3*cos(h*.21)), -.4f,float(.3*sin(h*.21))};auto mid=teef_human::WalkHinge::solve(hip,end,hint,u,l);
  V z={0,0,1};V b=(mid-hip)-ax*(mid-hip).dot(ax),forward=(z-ax*z.dot(ax)).normal();assert(b.dot(forward)>.001f);
  worst=std::max({worst,double(fabs((mid-hip).length()-u)),double(fabs((end-mid).length()-l))});++n;
 }
 assert(worst<3e-6);ri::Floor floor=[](double,double){return 0.;};ri::GroundControl control;control.expected=floor;std::function<float(V)> terrain=[](V){return 0.f;};
 GroundWalker walk(8,0,floor,control,terrain);auto pose=walk.pose();teef_human::GroundReport report;assert(teef_human::resolveGround(pose,8,0,report));
 const auto&S=teef_human::population[8].seg;double up=1e6;
 for(int si=0;si<2;si++){int j=1+si*21,k=S[j].a.x<0?0:1,b=j+3;V d=pose.legs[k][0]-pose.legs[k][2];auto r=teef_human::WalkHinge::range((S[b+1].a-S[b].a).length(),(S[b+2].a-S[b+1].a).length());up=std::min(up,sqrt(r.second*r.second-d.x*d.x-d.z*d.z)-d.y);}
 teef_human::shiftRootForReach(pose,Y*float(up+.012));auto before=pose;assert(teef_human::WalkHinge::fit(pose,8));assert(before.pelvis.y-pose.pelvis.y>.010);
 for(int k=0;k<2;k++)assert((pose.legs[k][2]-before.legs[k][2]).length()==0);
 auto bad=pose;bad.legs[0][2]=bad.legs[0][2]+bad.right*2.f;assert(!teef_human::WalkHinge::fit(bad,8));bad=pose;teef_human::shiftRootForReach(bad,Y*-.55f);assert(!teef_human::WalkHinge::fit(bad,8));
 printf("PASS %u independent knee direction solutions; max bone error %.9g m; near-extension shared pelvis resolve %.6g m, both ankle anchors fixed; impossible lateral and folded candidates rejected.\n",n,worst,before.pelvis.y-pose.pelvis.y);
}
