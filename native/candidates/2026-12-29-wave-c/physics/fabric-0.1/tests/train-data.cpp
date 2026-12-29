#include "rugid-fabric.hpp"
#include <fstream>
#include <random>
using namespace rugid_fabric;
int main(){
 std::mt19937 rng(993331);std::uniform_real_distribution<double> d(-1,1);
 std::ofstream out("neural/synthetic.bin",std::ios::binary);
 auto u=[&](uint32_t x){out.write((char*)&x,4);};auto f=[&](float x){out.write((char*)&x,4);};
 World base;base.addPanel(9,9,.6,.6,{-.3,0,-.3},preset(Weave::Plain),true);u(180);u(base.verts.size()+1);u(base.edges.size());
 for(auto&e:base.edges){u(e.a);u(e.b);}for(auto&v:base.verts)u(v.pin==1);u(0);
 for(int k=0;k<180;++k){World w;w.addPanel(9,9,.6,.6,{-.3,0,-.3},preset(Weave(k%4)),true);w.ball.p={d(rng)*.15,.12+.03*d(rng),d(rng)*.15};w.ball.dynamic=true;
  std::vector<Vec>q,p,prev;
  for(auto&v:w.verts){auto x=v.rest;if(v.pin<1)x+=Vec{d(rng)*.01,d(rng)*.025,d(rng)*.01};q.push_back(x);p.push_back(v.rest);prev.push_back(x+Vec{d(rng)*.001,d(rng)*.001,d(rng)*.001});}
  q.push_back(w.ball.p);p.push_back(w.ball.p+Vec{0,.002,0});prev.push_back(w.ball.p+Vec{0,.001,0});
  auto e=w.eval(q,p,1./240.,{}),last=w.eval(prev,p,1./240.,{});
  for(unsigned i=0;i<q.size();++i){for(auto x:{e.g[i].x,e.g[i].y,e.g[i].z,last.g[i].x,last.g[i].y,last.g[i].z,q[i].x-prev[i].x,q[i].y-prev[i].y,q[i].z-prev[i].z})f(x);}
 }
}
