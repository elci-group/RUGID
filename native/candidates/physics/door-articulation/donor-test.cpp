#include "rugid-door-adapter.hpp"
#include "nissan-source.hpp"
#include <iostream>
#include <iomanip>
using namespace teef_door;
uint64_t checks=0;
void check(bool v,const char*s){++checks;if(!v){std::cerr<<"FAIL "<<checks<<" "<<s<<"\n";abort();}}
inline double side(const teef_door::Spec&s){return s.axis.y;}
int main(){
 std::cout<<std::fixed<<std::setprecision(12);
 auto specs=nissan_pinned::rear();check(specs.size()==2,"source leaves");
 for(auto&s:specs){
  check(s.valid()&&s.leaves.size()==5,"source proxy count");
  auto orig=initial(s),st=orig;Output o;
  ChassisFrame f;f.origin={135.2f,.3f,-92.9f};f.forward=dir(.25f);f.side=f.forward.side();
  for(int t=0;t<60;t++)check(nativeTick(s,st,f,.32,true,{0,0,0},{0,-9.80665f,0},{},{},o),"open partial native");
  for(int t=0;t<250&&st.v>.003;t++)check(nativeTick(s,st,f,-.15,false,{0,0,0},{0,-9.80665f,0},{},{},o),"gentle brake");
  for(int t=0;t<200;t++)check(nativeTick(s,st,f,0,false,{0,0,0},{0,-9.80665f,0},{},{},o),"release handle");
  check(st.q>.05&&st.q<s.maxQ-.05&&st.v==0,"hold intermediate");
  auto saved=encode(s,st);double mid=st.q;
  for(int t=0;t<600;t++)check(nativeTick(s,st,f,0,false,{0,0,0},{0,-9.80665f,0},{},{},o),"hold intermediate native");
  check(st.q==mid&&st.v==0,"no idle drift");
  State rehydrated=orig;check(decode(s,saved,rehydrated)&&encode(s,rehydrated)==saved,"native checkpoint restore");
  auto before=st;check(before.id==rehydrated.id&&before.q==rehydrated.q,"checkpoint pose");
  // Authoring coordinates have true signed Y hinge; independently compute each of
  // the five source OBB corners at four different nonzero poses using a scalar XZ formula.
  double maxErr=0;
  for(int j=0;j<5;j++)for(double dx:{-1.,1.})for(double dy:{-1.,1.})for(double dz:{-1.,1.}){
   auto&b=s.leaves[j];Vec src=b.c+Vec{dx*b.h.x,dy*b.h.y,dz*b.h.z};
   for(double a:{0.,.25*s.maxQ,.5*s.maxQ,.75*s.maxQ,s.maxQ}){
    double x=src.x-s.pivot.x,z=src.z-s.pivot.z,q=a*side(s);
    Vec want{s.pivot.x+x*cos(q)+z*sin(q),src.y,s.pivot.z-x*sin(q)+z*cos(q)};
    auto got=pose(s,a,src);double err=(got-want).norm();maxErr=std::max(maxErr,err);check(err<1e-12,"independent source pivot");
   }
  }
  // Use source body rear corner travelling through a thin external obstacle.
  auto body=s.leaves.back();Vec tip=body.c+Vec{-body.h.x+.02,0,side(s)*.10};
  const auto contact=pose(s,.65,tip);Obstacle obstacle{9101,Box{contact,{.006,.12,.006}}};
  auto clear=[&](double q){for(auto leaf:s.leaves)if(gap(poseBox(s,q,leaf),obstacle.box)<=0)return false;return true;};
  check(clear(0)&&clear(s.maxQ),"external obstacle endpoints clear");
  auto closed=initial(s);
  auto ob=obstacle;ob.box.c=fromRugid(f.world(ob.box.c));for(auto&v:ob.box.axis)v=fromRugid(f.forward)*v.x+fromRugid(f.up)*v.y+fromRugid(f.side)*v.z;
  for(int t=0;t<600;t++)check(nativeTick(s,closed,f,1,true,{0,0,0},{0,-9.80665f,0},{ob},{},o),"native source box collision");
  check(closed.q>0&&closed.q<s.maxQ&&closed.contacts>0&&closed.v==0&&clear(closed.q),"actual proxy blocked outside");
  double blocked=closed.q;auto contactCount=closed.contacts;
  for(int t=0;t<600;t++)check(nativeTick(s,closed,f,-1,true,{0,0,0},{0,-9.80665f,0},{ob},{},o),"native source box reversal");
  check(closed.q==0&&closed.latched,"door recloses");
  // Cosmetic event only: outside panel point inside source body box. Hinge still works.
  std::vector<Impact> damage{{Zone::Skin,85,0,body.c,{0,0,-side(s)}}};
  check(nativeTick(s,closed,f,0,false,{0,0,0},{0,-9.80665f,0},{},damage,o),"native panel damage");
  check(closed.latched&&!closed.jammed&&closed.dent>0&&closed.guide==0,"cosmetic distinct");
  check((dentVertex(closed,body.c)-body.c).norm()>.005,"persistent visual dent output");
  for(int t=0;t<240;t++)check(nativeTick(s,closed,f,1,true,{0,0,0},{0,-9.80665f,0},{},{},o),"native damaged but opens");
  check(closed.q==s.maxQ&&!closed.latched,"full travel");
  check(nativeTick(s,closed,f,0,false,{0,0,0},{0,-9.80665f,0},{},{{Zone::HingeOrGuide,500,0,s.pivot,{0,0,-side(s)}}},o),"native functional damage");
  check(closed.jammed&&closed.guide==1&&closed.v==0,"jam from damaged hinge");
  double jam=closed.q;
  for(int t=0;t<120;t++)check(nativeTick(s,closed,f,-1,true,{0,0,0},{0,-9.80665f,0},{},{},o),"native jam hold");
  check(jam==closed.q,"functional hold");
  auto final=encode(s,closed);State copy=initial(s);check(decode(s,final,copy)&&encode(s,copy)==final,"damage persists exactly");
  std::cout<<"donor_id="<<s.id<<" source_proxies="<<s.leaves.size()<<" hinge_sign="<<side(s)<<" max_q_rad="<<s.maxQ<<" source_corner_error_m="<<maxErr<<" mid_q_rad="<<mid<<" block_q_rad="<<blocked<<" contacts="<<contactCount<<" dent_mm="<<closed.dent*1000<<" jam_q_rad="<<jam<<" damage_snapshot_hash="<<hash(final)<<"\n";
 }
 std::cout<<"PASS donor checks="<<checks<<"\n";
}
