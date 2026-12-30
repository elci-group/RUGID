#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-sensory.hpp"
#include "fixtures.hpp"
#include <cassert>
#include <cstdio>
void Frame::lensBand(int,int){}
struct Marker{std::array<unsigned,4> id{};V w{};};
Marker markers(unsigned who,int lod,int k){
 auto&m=teef_human::population[who].lod[lod];auto&ids=teef_human::auditShoe[who][lod][k];Marker a;for(unsigned i=0;i<ids.size();i++){if(m.v[ids[i]].p.z<m.v[ids[a.id[0]]].p.z)a.id[0]=i;if(m.v[ids[i]].p.z>m.v[ids[a.id[1]]].p.z)a.id[1]=i;}
 auto pos=[&](unsigned n){return m.v[ids[n]].p;};V o=pos(a.id[0]),z=pos(a.id[1])-o;for(unsigned i=0;i<ids.size();i++)if(cross(z,pos(i)-o).length()>cross(z,pos(a.id[2])-o).length())a.id[2]=i;
 V u=pos(a.id[2])-o,zn=cross(z,u);for(unsigned i=0;i<ids.size();i++)if(fabs(zn.dot(pos(i)-o))>fabs(zn.dot(pos(a.id[3])-o)))a.id[3]=i;
 V v=pos(a.id[3])-o;float det=zn.dot(v);assert(fabs(det)>.00005);a.w={cross(u,v).x/det,cross(v,z).x/det,zn.x/det};return a;
}
double shoeYaw(const Marker&m,const std::vector<V>&shoe){auto o=shoe[m.id[0]],x=(shoe[m.id[1]]-o)*m.w.x+(shoe[m.id[2]]-o)*m.w.y+(shoe[m.id[3]]-o)*m.w.z;return atan2(-x.z,x.x);}
struct Stats{
 uint64_t poses=0,locks=0,verts=0,frames=0,posterior=0,penetration=0,steps=0,innerN=0,outerN=0,rejected=0,effortOrder=0,leadOrder=0,headLead=0,active=0;
 double maxYawRate=0,maxYawStep=0,shoeYawSlip=0,bodyFootLag=0,maxLean=0,maxHead=0,maxTrunk=0,minClear=1e6,minForward=1e6,maxLoadErr=0,sourceFrameError=0,maxBoneError=0,innerLead=0,outerLead=0,innerStride=0,outerStride=0,innerDuration=0,outerDuration=0,maxEff=0,minInnerTravel=1.,maxOuterTravel=1.,maxThigh=0,maxTurnOffset=0,completionYaw=0,meanPath=0,meanForward=0;
};
int main(int argc,char**argv){
 int lod=argc>1?atoi(argv[1]):0;assert(lod>=0&&lod<3);assert(teef_human::load());assert(teef_human::orientationBankValid());teef_human::auditBuildShoe();
 auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});teef_human::contactAuditOnly=true;
 for(int mode:{0,1})for(int sign:{-1,1})for(int grade:{0,1}){
 if(argc>2&&atoi(argv[2])!=mode)continue;
 Stats a{};teef_human::walkAudit={};
 for(unsigned who=0;who<10;who++){
  ri::Floor ground=[=](double x,double z){return grade?.018*x+.025*z:0.;};ri::GroundControl policy;policy.expected=ground;std::function<float(V)> query=[&](V p){return float(ground(p.x,p.z));};
  SensorWalker walker(who,who%2,ground,policy,query,735.,mode!=0);std::array<Marker,2> marks{markers(who,lod,0),markers(who,lod,1)};double lastYaw[2]{};const int inn=sign>0?1:0,out=1-inn;
  for(int t=0;t<420;t++){
   double desired=sign*std::clamp((t-70)*.009,0.,1.70);ri::P drive=t<15||t>390?ri::P{}:ri::P{1.20*sin(desired),0,1.20*cos(desired)};
   auto old=walker.sample().state;auto&s=walker.step({drive},1./60.);auto p=walker.pose();f->eye=p.root+V{1,1,lod==0?2.f:lod==1?20.f:45.f};teef_human::draw(*f,p,who,(t%2)==0);assert(teef_human::groundAudit.valid);
   a.poses++;a.meanPath+=(s.state.root-old.root).flat();a.maxYawRate=std::max(a.maxYawRate,std::abs(ri::angle(s.state.yaw-old.yaw))*60.);a.maxLoadErr=std::max(a.maxLoadErr,std::abs(teef_human::groundAudit.total-735.));
   if(t==375)a.completionYaw+=s.state.yaw/10.;a.maxHead=std::max(a.maxHead,double(fabs(p.headYaw)));a.maxTrunk=std::max(a.maxTrunk,double(fabs(p.torsoYaw)));a.maxLean=std::max(a.maxLean,double(fabs(p.torsoRoll)));
   if(mode&&s.state.turn.enabled&&std::abs(s.state.turn.curvature)>.15&&s.state.velocity.flat()>.1){
    auto&z=s.state.turn;a.active++;a.maxEff=std::max(a.maxEff,std::abs(z.turnEffort[0]-z.turnEffort[1]));a.effortOrder+=z.turnEffort[inn]>z.turnEffort[out]&&z.travelEffort[inn]<z.travelEffort[out];a.leadOrder+=z.travel[inn]<z.travel[out]&&z.stance[inn]>z.stance[out];
    a.headLead+=std::abs(ri::angle(z.head-s.state.yaw))>=std::abs(ri::angle(z.trunk-s.state.yaw));a.minInnerTravel=std::min(a.minInnerTravel,z.travel[inn]);a.maxOuterTravel=std::max(a.maxOuterTravel,z.travel[out]);
   }
   if(s.planned&&s.state.swing>=0&&t>90&&t<250){
    int k=s.state.swing;double travel=(s.state.end-s.state.start).flat();if(k==inn){a.innerN++;a.innerStride+=travel;a.innerLead+=s.state.selectedTurnLead;a.innerDuration+=s.state.duration;}else{a.outerN++;a.outerStride+=travel;a.outerLead+=s.state.selectedTurnLead;a.outerDuration+=s.state.duration;}
   }
   for(int k=0;k<2;k++){
    auto points=teef_human::kneeActual[k];V d=(points.e-points.a).normal(),b=(points.m-points.a)-d*(points.m-points.a).dot(d),fw=(p.forward-d*p.forward.dot(d)).normal();
    double bend=b.dot(fw);a.minForward=std::min(a.minForward,bend);a.posterior+=bend<-.000001;
    auto&shoe=teef_human::emittedShoe[k];double yaw=shoeYaw(marks[k],shoe);double min=1e6;for(auto q:shoe){a.verts++;min=std::min(min,double(q.y-query(q)));}a.minClear=std::min(a.minClear,min);a.penetration+=min<-.00001;
    if(t>0&&s.state.feet[k].planted&&old.feet[k].planted){assert(s.state.feet[k].heading==old.feet[k].heading&&(s.state.feet[k].p-old.feet[k].p).len()==0);a.locks++;a.shoeYawSlip=std::max(a.shoeYawSlip,std::abs(ri::angle(yaw-lastYaw[k])));a.bodyFootLag=std::max(a.bodyFootLag,std::abs(ri::angle(s.state.yaw-s.state.feet[k].heading)));}
    lastYaw[k]=yaw;a.maxYawStep=std::max(a.maxYawStep,std::abs(ri::angle(s.state.feet[k].heading-old.feet[k].heading))*60.);a.maxThigh=std::max(a.maxThigh,double(fabs(p.thighTwist[k])));
   }
   if(mode)for(const auto&z:teef_human::orientationFrames[who]){
     const auto&link=teef_human::turnActualLinks[z.slot];V x=link.q.apply(z.x),y=link.q.apply(z.y),v=link.q.apply(z.z);
     double err=std::max({double(fabs(x.length()-1)),double(fabs(y.length()-1)),double(fabs(v.length()-1)),double(fabs(x.dot(y))),double(fabs(x.dot(v))),double(fabs(y.dot(v))),double(fabs(cross(x,y).dot(v)-1))});
     a.sourceFrameError=std::max(a.sourceFrameError,err);a.maxBoneError=std::max(a.maxBoneError,double(fabs((link.at(z.b)-link.at(z.a)).length()-(z.b-z.a).length())));a.frames++;
   }
  }
  a.steps+=walker.sample().state.steps;a.rejected+=walker.rejected;assert(walker.sample().state.steps>=6);
 }
 auto&w=teef_human::walkAudit;printf("mode=%d sign=%d grade=%d lod=%d poses=%llu steps=%llu locks=%llu sourceVertices=%llu rotationChecks=%llu posterior=%llu minForward=%.9g below10um=%llu minClear=%.9g shoeYawSlip=%.9g maxYawRate=%.9g maxFootYawRate=%.9g bodyFootLag=%.9g maxHead=%.9g maxTrunk=%.9g maxLean=%.9g maxThighTwist=%.9g innerN=%llu outerN=%llu innerLead=%.9g outerLead=%.9g innerStride=%.9g outerStride=%.9g innerDuration=%.9g outerDuration=%.9g effortDiff=%.9g effortOrder=%llu leadOrder=%llu active=%llu headLead=%llu innerScale=%.9g outerScale=%.9g completionYaw=%.9g avgPathDistance=%.9g frameErr=%.9g frameBoneErr=%.9g lengthErr=%.9g lengthChecks=%llu loadError=%.9g rejected=%llu\n",mode,sign,grade,lod,(unsigned long long)a.poses,(unsigned long long)a.steps,(unsigned long long)a.locks,(unsigned long long)a.verts,(unsigned long long)a.frames,(unsigned long long)a.posterior,a.minForward,(unsigned long long)a.penetration,a.minClear,a.shoeYawSlip,a.maxYawRate,a.maxYawStep,a.bodyFootLag,a.maxHead,a.maxTrunk,a.maxLean,a.maxThigh,(unsigned long long)a.innerN,(unsigned long long)a.outerN,a.innerLead/a.innerN,a.outerLead/a.outerN,a.innerStride/a.innerN,a.outerStride/a.outerN,a.innerDuration/a.innerN,a.outerDuration/a.outerN,a.maxEff,(unsigned long long)a.effortOrder,(unsigned long long)a.leadOrder,(unsigned long long)a.active,(unsigned long long)a.headLead,a.minInnerTravel,a.maxOuterTravel,a.completionYaw,a.meanPath/10.,a.sourceFrameError,a.maxBoneError,w.maxLengthError,(unsigned long long)w.lengthChecks,a.maxLoadErr,(unsigned long long)a.rejected);fflush(stdout);
 assert(a.poses==4200&&a.rejected==0&&a.posterior==0&&a.penetration==0&&a.minForward>.001&&a.shoeYawSlip<3e-5&&a.maxLoadErr<1e-5&&w.maxLengthError<6e-6&&a.completionYaw*sign>1.3);
 if(mode)assert(a.frames==4200*42&&a.maxYawRate<.95&&a.maxYawStep<=1.7001&&a.maxThigh<=.120001&&a.sourceFrameError<4e-6&&a.maxBoneError<6e-6&&a.effortOrder>0&&a.leadOrder>0&&a.maxHead>.11&&a.maxTrunk>.07);
 }
}
