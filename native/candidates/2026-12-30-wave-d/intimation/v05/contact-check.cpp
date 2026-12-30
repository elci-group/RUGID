#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-adapter.hpp"
#include "adapter04.inc"
#include <cassert>
#include <cstdio>
void Frame::lensBand(int,int){}
struct Stats{
 double minGap=1e5,maxGap=-1e5,gap2=0,contact2=0,worstSlide=0,topStep=0,pitchLo=9,pitchHi=-9,yawSlip=0,maxPelvisDown=0;
 unsigned feet=0,trans=0,matched=0,vertices=0,below=0,turn=0,nativeSteps=0;
};
struct Prev{std::vector<V> shoe;size_t low=0;double gap=0;bool planted=false;V p{};float heading=0;};
int main(int argc,char**argv){int lod=argc==2?atoi(argv[1]):0;assert(lod>=0&&lod<3);
 assert(teef_human::load());auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});
 teef_human::contactAuditOnly=true;
 for(int mode=0;mode<2;mode++)for(int grade=0;grade<2;grade++){
 Stats a{};teef_human::walkAudit={};auto floor=[=](double x,double z){return grade? .03*x+.045*z:0.;};
 for(unsigned who=0;who<10;who++){ri::Gait g(ri::profiles[who],floor);g.reset();std::array<Prev,2> last{};
 unsigned marker[2][4]{};V xweights[2]{};teef_human::auditBuildShoe();
 auto&mesh=teef_human::population[who].lod[lod];for(int k=0;k<2;k++){
 auto&ids=teef_human::auditShoe[who][lod][k];for(int n=0;n<(int)ids.size();n++){
 if(mesh.v[ids[n]].p.z<mesh.v[ids[marker[k][0]]].p.z)marker[k][0]=n;
 if(mesh.v[ids[n]].p.z>mesh.v[ids[marker[k][1]]].p.z)marker[k][1]=n;
 }
 // Reconstruct the rest-space right axis from four noncoplanar material vertices.
 // Unlike the inclined toe/heel vector, this axis is invariant under sole rocker pitch.
 auto pos=[&](unsigned n){return mesh.v[ids[n]].p;};V o=pos(marker[k][0]),z=pos(marker[k][1])-o;
 for(unsigned n=0;n<ids.size();n++){if(cross(z,pos(n)-o).length()>cross(z,pos(marker[k][2])-o).length())marker[k][2]=n;}
 V u=pos(marker[k][2])-o,zn=cross(z,u);
 for(unsigned n=0;n<ids.size();n++)if(fabsf(zn.dot(pos(n)-o))>fabsf(zn.dot(pos(marker[k][3])-o)))marker[k][3]=n;
 V v=pos(marker[k][3])-o;float det=zn.dot(v);assert(fabsf(det)>.00005f);
 xweights[k]={cross(u,v).x/det,cross(v,z).x/det,zn.x/det};
 }
 for(int t=0;t<276;t++){double yaw=t<80?0:std::min(1.35,(t-80)*.018);ri::P cmd=t<12||t>235?ri::P{}:ri::P{1.23*sin(yaw),0,1.23*cos(yaw)};
 auto s=g.step({cmd},1./60.);a.nativeSteps+=s.landed;
 auto p=mode?ordinaryPose(s,who,who%2):ordinaryPose04(s,who);a.maxPelvisDown=std::max(a.maxPelvisDown,s.state.pelvis-p.pelvis.y);f->eye=p.root+V{1,1,lod==0?2.f:lod==1?20.f:45.f};
 teef_human::draw(*f,p,who,true);
 for(int k=0;k<2;k++){auto&shoe=teef_human::emittedShoe[k];size_t low=0;double gap=1e9;bool plant=s.state.feet[k].planted;
 auto n=rv(s.groundNormal[k]);auto clearance=[&](V q){return double(n.y)*(q.y-floor(q.x,q.z));};
 for(size_t i=0;i<shoe.size();i++){double h=clearance(shoe[i]);if(h<gap){gap=h;low=i;}}
 a.vertices+=shoe.size();a.minGap=std::min(a.minGap,gap);if(gap<-.00001)a.below++;
 V o=shoe[marker[k][0]],ax=(shoe[marker[k][1]]-o)*xweights[k].x+(shoe[marker[k][2]]-o)*xweights[k].y+(shoe[marker[k][3]]-o)*xweights[k].z;float heading=atan2f(-ax.z,ax.x);
 auto&l=last[k];
 if(plant){a.feet++;a.maxGap=std::max(a.maxGap,gap);a.gap2+=gap*gap;
  if(t>45&&t<222){a.pitchLo=std::min(a.pitchLo,double(p.footPitch[k]));a.pitchHi=std::max(a.pitchHi,double(p.footPitch[k]));}
  if(l.planted){a.trans++;double dh=fabs(ri::angle(heading-l.heading));a.yawSlip=std::max(a.yawSlip,dh);if(t>80&&t<185)a.turn++;
   // Same physical tread vertex in neighboring ticks; permit contact exchange at hull edge.
   // Use previous minimum only when it remains near the current support.
   if(clearance(shoe[l.low])-gap<=.0005){
    auto d=shoe[l.low]-l.shoe[l.low];double slip=(d-n*d.dot(n)).length();
    a.matched++;a.contact2+=slip*slip;a.worstSlide=std::max(a.worstSlide,slip);
   }
  }}
 if(t>0){auto d=shoe[marker[k][0]]-l.p;a.topStep=std::max(a.topStep,double(d.length()));}
 l={shoe,low,gap,plant,shoe[marker[k][0]],heading};
 }}}
 auto &w=teef_human::walkAudit;
 printf("mode=%d grade=%d frames=%d steps=%u lengthChecks=%llu lenError=%.9g wristError=%.9g ankleError=%.9g headVertices=%llu nonfinite=%llu soles=%u planted=%u stancePairs=%u matched=%u turnPairs=%u minClear=%.9g maxStanceGap=%.9g rmsStanceGap=%.9g below10um=%u rmsSlip=%.9g maxSlip=%.9g maxSurfaceYawDelta=%.9g pitchLo=%.9g pitchHi=%.9g maxHeelStep=%.9g maxPelvisLower=%.9g\n",
 mode,grade,10*276,a.nativeSteps,(unsigned long long)w.lengthChecks,w.maxLengthError,w.maxWristError,w.maxFootError,(unsigned long long)w.headVertices,(unsigned long long)w.nonfinite,a.vertices,a.feet,a.trans,a.matched,a.turn,a.minGap,a.maxGap,sqrt(a.gap2/a.feet),a.below,sqrt(a.contact2/a.matched),a.worstSlide,a.yawSlip,a.pitchLo,a.pitchHi,a.topStep,a.maxPelvisDown);
 fflush(stdout);assert(w.nonfinite==0&&w.maxLengthError<3e-6&&a.matched>2500&&a.turn>750);
 if(mode){assert(a.minGap>-.00001&&a.maxGap<.0001&&w.maxFootError<.00002&&a.worstSlide<.0015);}
 }
}
