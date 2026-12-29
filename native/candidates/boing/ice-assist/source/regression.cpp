#include <cassert>
#include "render.hpp"
#include "east_terrain.hpp"
#include "route-surfaces.hpp"
#include "race.hpp"
#include <chrono>
#include <iostream>
#include <iomanip>
double now(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
struct GroundSample{double h;int role;bool valid;};
int main(int argc,char**argv){
 teef_east::TerrainLayer terrain("assets/route-terrain.tld");RouteSurfaces surfaces;
 race::Course c;if(!terrain.ready||!surfaces.load("assets",terrain)||!c.load(argv[1]))return 2;
 auto ground=[&](V p){auto q=terrain.sample(p);int role=surfaces.roleAt(p);return GroundSample{q.valid?(role>=0?surfaces.level(p,role,terrain):q.h):0.,role,q.valid};};
 race::Vehicle v;v.setup(c,ground(c.p[0]).h);if(getenv("TEEF_NATIVE_GENERIC_ICE")&&!v.configureGenericIce())return 9;if(!v.initialise(ground))return 6;
 std::cout<<std::fixed<<std::setprecision(8)<<"t,x,z,u,w,yaw,pitch,roll,normal_FL,normal_FR,normal_RL,normal_RR,lap,off,barrier,invalid,dist,progress,cmdsteer,throttle,brake\n";
 for(int i=0;i<240*(argc>2?atoi(argv[2]):70);i++){auto u=v.autopilot(c);if(!v.advance(u,c,ground)){fprintf(stderr,"FAIL t=%.3f dist=%.3f off=%d barrier=%d rejected=%d\n",v.clock,c.nearest(v.pos()).d,v.off,v.barrier,v.rejected);return 3;}
 if(i%24==0)std::cout<<v.clock<<","<<v.X<<","<<v.Z<<","<<v.U<<","<<v.W<<","<<v.yaw<<","<<v.state.q[1]<<","<<v.state.q[2]<<","<<v.loads[0]<<","<<v.loads[1]<<","<<v.loads[2]<<","<<v.loads[3]<<","<<v.laps<<","<<v.off<<","<<v.barrier<<","<<v.invalid<<","<<c.nearest(v.pos()).d<<","<<v.progress<<","<<u.steer<<","<<u.throttle<<","<<u.brake<<"\n";
 if(v.laps>=2)break;}
 fprintf(stderr,"course %.3fm ticks %d laps %d best %.3fs speed %.3fm/s accel %.3fm/s² pitch %.5frad roll %.5frad minLoad %.2f maxLoad %.2f maxDist %.3f off=%d barrier=%d invalid=%d rejected=%d\n",c.length,v.ticks,v.laps,v.best,v.maxV,v.maxA,v.maxPitch,v.maxRoll,v.minLoad,v.maxLoad,v.maxDist,v.off,v.barrier,v.invalid,v.rejected);
 return v.laps>=2?0:4;
}
