#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-sensory.hpp"
#include "climb.hpp"
#include <cassert>
#include <cstdio>
void Frame::lensBand(int,int){}
int main(){using namespace climb;assert(teef_human::load());for(int i=0;i<10;i++)for(int miss:{-1,8})try{ri::Floor ff=[](double,double){return 0.;};std::function<float(V)> query=[](V){return 0.f;};ri::GroundControl gp;gp.expected=ff;BalanceWalker w(i,i%2,ff,gp,query);auto base=w.pose();Rungs r;r.missing=miss;Controller c(i,r,base);int t=0;for(;t<3000&&!c.done&&!c.blocked;t++)c.tick(1./60);auto L=c.levels();printf("rig %d missing %d ticks %d done %d stop %d trans %d skip %d rejects %d contacts %d %d %d %d pelvis %.4f\n",i,miss,t,c.done,c.blocked,c.transitions,c.skips,c.rejected,L[0],L[1],L[2],L[3],c.pose().pelvis.y);}catch(std::exception&e){printf("rig%d missing%d %s\n",i,miss,e.what());}}
