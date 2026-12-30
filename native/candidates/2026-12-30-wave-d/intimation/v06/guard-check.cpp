#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-adapter.hpp"
#include <cassert>
#include <cstdio>
void Frame::lensBand(int,int){}
int main(){assert(teef_human::load());const ri::Floor floor=[](double,double){return 0.;};ri::GroundControl control;control.expected=floor;
 bool malformed=false;std::function<float(V)> terrain=[&](V){return malformed?NAN:0.f;};GroundWalker walk(8,0,floor,control,terrain);
 for(int t=0;t<50;t++)walk.step({{0,0,1.2}},1./60.);
 auto before=walk.sample().state;malformed=true;
 for(int t=0;t<9;t++){auto s=walk.step({{0,0,1.2}},1./60.).state;assert((s.root-before.root).len()==0&&s.steps==before.steps&&s.phase==before.phase);for(int k=0;k<2;k++)assert((s.feet[k].p-before.feet[k].p).len()==0&&s.feet[k].heading==before.feet[k].heading);}
 assert(walk.rejected==9&&walk.lastError==3);malformed=false;
 for(int t=0;t<70;t++)walk.step({{0,0,1.2}},1./60.);
 assert(walk.sample().state.steps>before.steps&&walk.rejected==9);
 ri::GroundControl invalid;invalid.expected=[](double x,double){return .8*x;};ri::Gait g(ri::profiles[8],floor,&invalid);g.reset();
 for(int t=0;t<120;t++){auto s=g.step({{0,0,1.2}},1./60.);assert(s.state.steps==0&&s.state.swing==-1&&s.state.root.flat()==0&&s.state.feet[0].planted&&s.state.feet[1].planted);}
 int reject=0;auto bad=control;bad.delay=NAN;try{ri::Gait v(ri::profiles[8],floor,&bad);}catch(const std::invalid_argument&){reject++;}
 assert(reject==1);printf("PASS 9 malformed surface candidates rejected transactionally, recovered when valid; 120 unsuitable forecast ticks safely held both supports; invalid latency rejected.\n");
}
