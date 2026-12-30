#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-sensory.hpp"
#include "work-task.hpp"
#include <cassert>
#include <cstring>
#include <cstdio>
void Frame::lensBand(int,int){}
uint64_t digest(uint64_t h,const void*p,size_t n){for(auto *b=(const unsigned char*)p;n--;b++)h=(h^*b)*1099511628211ull;return h;}
uint64_t snapshot(const work011::Task&t){auto&s=t.state();auto&p=t.pose();uint64_t h=14695981039346656037ull;
 for(auto d:{double(s.tick),double(int(s.stage)),s.elapsed,double(s.latched[0]),double(s.latched[1]),p.workLoadFraction,p.workKg,p.bodyWeight,p.supportShare[0],double(p.workPitch),double(p.workTwist),double(p.workGaze),double(p.headYaw),double(p.workAim[0]),double(p.workAim[1]),double(p.workCurl[0]),double(p.workCurl[1])})h=digest(h,&d,sizeof(d));
 for(auto v:{p.pelvis,p.neck,p.root,p.workCentre,p.workHalf,p.workRight,p.workForward})h=digest(h,&v,sizeof(v));return h;}
int main(){using namespace work011;using namespace teef_human;assert(load());uint64_t round=0,denied=0,frames=0,aggregate=0,badStation=0;
 for(int who:{0,3,6,9})for(int mir:{0,1}){ri::Floor ground=[](double,double){return 0.;};std::function<float(V)> query=[](V){return 0.f;},unknown=[](V){return NAN;};ri::GroundControl gp;gp.expected=ground;BalanceWalker w(who,who%2,ground,gp,query);for(int i=0;i<30;i++)w.step({},1./60.);auto base=w.pose();auto st=fixture(base,who,mir);Task clean(who,st,base),dirty(who,st,base);
 for(int fc=0;fc<12;fc++){auto bad=st;switch(fc){case 0:bad.half.x=-.1;break;case 1:bad.right=bad.forward;break;case 2:bad.lift=NAN;break;case 3:bad.dest.x+=.80;break;case 4:bad.start.y-=.1;break;case 5:bad.half.z=NAN;break;case 6:bad.forward.y=.2;break;case 7:bad.start.z=INFINITY;break;case 8:bad.parcelKg=-.01;break;case 9:bad.parcelKg=NAN;break;case 10:bad.start.z+=4;bad.dest.z+=4;break;case 11:bad.start.y+=2;bad.dest.y+=2;}
  try{Task failure(who,bad,base);assert(false);}catch(std::invalid_argument const&){badStation++;}}
 for(int i=0;i<480;i++){auto ev=i==30?Event::Take:i==210?Event::Place:Event::Tick;
  if(i%41==0){auto id=snapshot(dirty);for(int f=0;f<8;f++){auto p=base;auto e=ev;double dt=1./60.;switch(f){case 0:e=Event(99);break;case 1:dt=0;break;case 2:dt=NAN;break;case 3:dt=.25;break;case 4:p.floorQuery=&unknown;break;case 5:p.soleLift[0]=.1f;break;case 6:p.right={0,0,1};break;case 7:p.root.z=NAN;break;}
   assert(!dirty.step(e,dt,p));assert(snapshot(dirty)==id);denied++;}}
  assert(clean.step(ev,1./60.,base)&&dirty.step(ev,1./60.,base)&&snapshot(clean)==snapshot(dirty));round++;
  if(i%6==0)for(int l=0;l<3;l++){auto qa=clean.pose(),qb=dirty.pose();for(auto*p:{&qa,&qb}){GroundReport rep;if(l)fitShoeLod(*p,who,l);assert(resolveGround(*p,who,l,rep)&&WalkHinge::fit(*p,who)&&taskNativeSolve(*p,who,l));}assert(!memcmp(qa.arms,qb.arms,sizeof(qa.arms)));aggregate=digest(aggregate,&qa.arms,sizeof(qa.arms));frames++;}
 }assert(clean.state().stage==Stage::Done&&!clean.rejected);}
 printf("deterministic accepted state pairs %llu source-LOD fitted arm pairs %llu digest %016llx rejected-injected candidates %llu invalid stations %llu\n",(unsigned long long)round,(unsigned long long)frames,(unsigned long long)aggregate,(unsigned long long)denied,(unsigned long long)badStation);}
