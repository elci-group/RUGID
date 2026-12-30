#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-sensory.hpp"
#include "work-task.hpp"
#include <cassert>
#include <cstdio>
void Frame::lensBand(int,int){}
teef_char::BodyPose locate(teef_char::BodyPose p,V t,float theta){auto A=[&](V q){return V{q.x*cosf(theta)+q.z*sinf(theta),q.y,q.z*cosf(theta)-q.x*sinf(theta)};};auto move=[&](V&q){q=A(q)+t;};
 move(p.root);move(p.pelvis);move(p.chest);move(p.neck);p.right=A(p.right);p.forward=A(p.forward);p.up=A(p.up);for(int k=0;k<2;k++){for(auto&a:p.arms[k])move(a);for(auto&a:p.legs[k])move(a);p.shoeUp[k]=A(p.shoeUp[k]);p.shoeForward[k]=A(p.shoeForward[k]);}return p;
}
int main(){using namespace work011;using namespace teef_human;assert(load());uint64_t n=0,fixed=0;float worst=0,move=0;double loadResidual=0;
 for(int who:{0,3,6,9})for(float theta:{-.72f,1.44f})for(float kg:{0.f,2.f,8.f}){
  ri::Floor ground=[](double,double){return 0.;};std::function<float(V)> field=[](V){return 0.f;};ri::GroundControl gp;gp.expected=ground;BalanceWalker w(who,who%2,ground,gp,field);for(int i=0;i<30;i++)w.step({},1./60.);auto base=w.pose();V worldOffset{17.5f,0,-32.25f};auto B=locate(base,worldOffset,theta);auto st=fixture(B,who,theta<0);st.parcelKg=kg;Task q(who,st,B);
  for(int i=0;i<480;i++){auto shifted=B;if(i>=192&&i<209){ // Independent body shift under held-object lock, not a slipping object. Fixed feet.
    float lateral=.009f*sinf((i-192)*pi/16);V d=B.right*lateral;shifted.pelvis=shifted.pelvis+d;shifted.neck=shifted.neck+d;shifted.chest=shifted.chest+d;for(int k=0;k<2;k++){for(auto&a:shifted.arms[k])a=a+d;for(int j=0;j<2;j++)shifted.legs[k][j]=shifted.legs[k][j]+d;}move=std::max(move,fabsf(lateral));
   }
   assert(q.step(i==30?Event::Take:i==210?Event::Place:Event::Tick,1./60.,shifted));auto p=q.pose();if(i>=192&&i<209){V expected=st.start+Y*st.lift-st.forward*st.retract;assert((p.workCentre-expected).length()<.00001f);fixed++;}
   if(i%4)continue;for(int lod=0;lod<3;lod++){auto a=p;if(lod)fitShoeLod(a,who,lod);GroundReport rep;assert(resolveGround(a,who,lod,rep)&&WalkHinge::fit(a,who)&&taskNativeSolve(a,who,lod));
     double residual=fabs(rep.total+(1-p.workLoadFraction)*kg*9.81-(735+kg*9.81));loadResidual=std::max(loadResidual,residual);assert(residual<1e-5);
     if(p.workAim[0]>=1&&p.workAim[1]>=1){for(int k=0;k<2;k++){auto&g=taskPoseCache().goal[who][lod][k];float ix=p.workCurl[k]*24/.28f;int z=std::min(23,int(ix));float inset=g.inset[z]+(g.inset[z+1]-g.inset[z])*(ix-z);float side=(a.arms[k][2]-p.workCentre).dot(st.right)*(k?1:-1)+inset-p.workHalf.x;worst=std::max(worst,fabsf(side));}}n++;}
  }assert(!q.rejected&&q.state().stage==Stage::Done);}
 printf("translated+rotated fixture qualified LOD poses %llu worldFixedHoldChecks %llu independent upper-body displacement %.8g m source-hand support equation world-roundtrip max %.8g m bench+soles residual %.9gN\n",(unsigned long long)n,(unsigned long long)fixed,move,worst,loadResidual);
}
