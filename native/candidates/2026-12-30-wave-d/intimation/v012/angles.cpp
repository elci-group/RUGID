#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-sensory.hpp"
#include "work-task.hpp"
#include <cassert>
#include <cstdio>
void Frame::lensBand(int,int){}
using namespace teef_human;
double angle(V a,V b){return atan2(double(cross(a,b).length()),double(a.dot(b)))*180./M_PI;}
Quat inverse(Quat q){return {q.w,q.v*-1};}
Quat local(Quat parent,Quat child){return child.then(inverse(parent));}
double qang(Quat a,Quat b){Quat x=local(a,b);return 2*atan2(double(x.v.length()),fabs(double(x.w)))*180/M_PI;}
struct Metric{double mx=-1e9,mn=1e9;int who,lod,mir,k,tick;void add(double v,int w,int l,int m,int s,int t){if(v>mx){mx=v;who=w;lod=l;mir=m;k=s;tick=t;}mn=std::min(mn,v);}};
int main(int ac,char**av){using namespace work011;assert(load());auto pk=std::make_unique<Park>();auto f=std::make_unique<Frame>(*pk,Frame::DistrictProbeTag{});contactAuditOnly=true;
 int actors=ac>1?atoi(av[1]):10,lods=ac>2?atoi(av[2]):3;Metric metric[13];const char* names[]={"elbow_flex_deg","wrist_fore_to_hand_deg","elbow_plane_speed_deg_s","upper_roll_plus_swing_speed_deg_s","elbow_local_speed_deg_s","wrist_local_speed_deg_s","peak_wrist_local_twist_deg","peak_wrist_local_swing_deg","elbow_hinge_axis_drift_deg","elbow_lateral_outside_shoulder_m","forearm_world_speed_deg_s","hand_world_speed_deg_s","elbow_plane_flip_step_deg"};long n=0;
 for(int who=0;who<actors;who++)for(int lod=0;lod<lods;lod++)for(int mir=0;mir<2;mir++){
 ri::Floor ff=[=](double x,double z){return mir?.016*x+.021*z:0;};std::function<float(V)> field=[&](V p){return float(ff(p.x,p.z));};ri::GroundControl gp;gp.expected=ff;BalanceWalker w(who,who%2,ff,gp,field);for(int i=0;i<30;i++)w.step({},1./60.);auto base=w.pose();Task task(who,fixture(base,who,mir),base);f->eye=base.root+V{1,1,lod==0?2.f:lod==1?18.f:40.f};
 struct Prev{V normal,hinge;Quat shoulder,elbow,wrist,fore,hand;};Prev old[2]{};
 for(int t=0;t<480;t++){assert(task.step(t==30?Event::Take:t==210?Event::Place:Event::Tick,1./60.,base));auto p=task.pose();draw(*f,p,who,true);assert(groundAudit.valid);
 for(int si=0;si<2;si++){auto&S=population[who].seg;int j=1+21*si,k=S[j].a.x<0?0:1;auto&L=turnActualLinks;
 V s=L[j].at(S[j].a),e=L[j+1].at(S[j+1].a),w=L[j+2].at(S[j+2].a),hu=(e-s).normal(),fo=(w-e).normal(),ha=L[j+2].q.apply((S[j+2].b-S[j+2].a).normal()),norm=cross(hu,fo).normal();
 V sfo=(S[j+2].a-S[j+1].a).normal(),shu=(S[j+1].a-S[j].a).normal(),sn=cross(shu,sfo).normal();
 Quat qe=local(L[j].q,L[j+1].q),qw=local(L[j+1].q,L[j+2].q);
 Quat rel=qw;double tw=2.*atan2(fabs(rel.v.dot(sfo)),fabs(rel.w))*180/M_PI;V hinge=inverse(L[j].q).apply(norm);
 auto a=[&](int i,double v){metric[i].add(v,who,lod,mir,k,t);};a(0,angle(hu,fo));a(1,angle(fo,ha));a(6,tw);a(7,angle(sfo,qw.apply(sfo)));a(8,angle(sn,hinge));a(9,(k?1:-1)*(e.x-s.x));
 if(t){a(2,60*angle(old[k].normal,norm));a(3,60*qang(old[k].shoulder,L[j].q));a(4,60*qang(old[k].elbow,qe));a(5,60*qang(old[k].wrist,qw));a(10,60*qang(old[k].fore,L[j+1].q));a(11,60*qang(old[k].hand,L[j+2].q));a(12,angle(old[k].normal,norm));}old[k]={norm,hinge,L[j].q,qe,qw,L[j+1].q,L[j+2].q};n++;
 if(ac>3 && who==0&&lod==0&&mir==0&&k==0&&t%5==0){printf("tick %d w %.3f sh %.3f %.3f %.3f el %.3f %.3f %.3f wr %.3f %.3f %.3f ha %.3f %.3f %.3f plane %.2f %.2f %.2f bend %.1f wrist %.1f twist %.1f hinge %.1f\n",t,p.workAim[k],s.x,s.y,s.z,e.x,e.y,e.z,w.x,w.y,w.z,ha.x,ha.y,ha.z,norm.x,norm.y,norm.z,angle(hu,fo),angle(fo,ha),tw,angle(sn,hinge));}
 }}}
 for(int i=0;i<13;i++){auto&m=metric[i];printf("%s min %.6f max %.6f actor %d lod %d mirror %d side %d tick %d\n",names[i],m.mn,m.mx,m.who,m.lod,m.mir,m.k,m.tick);}printf("arm_poses %ld\n",n);}
