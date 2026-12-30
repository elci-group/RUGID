#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-sensory.hpp"
#include "work-task.hpp"
#include <cstdio>
#include <cassert>
#include <fstream>
void Frame::lensBand(int,int){}
double angle(V a,V b){double la=a.length(),lb=b.length();if(la<1e-7||lb<1e-7)return NAN;return acos(std::clamp(double(a.dot(b)/(la*lb)),-1.,1.))*180./3.141592653589793;}
double qangle(teef_human::Quat a,teef_human::Quat b){double d=a.w*b.w+a.v.dot(b.v);return 2*acos(std::clamp(fabs(d),0.,1.))*180./3.141592653589793;}
double projectRoll(V a,V b,V axis){a=a-axis*a.dot(axis);b=b-axis*b.dot(axis);if(a.length()<.0001||b.length()<.0001)return NAN;a=a.normal();b=b.normal();return atan2(axis.dot(cross(a,b)),a.dot(b))*180./3.141592653589793;}
int main(int argc,char**argv){using namespace work011;using namespace teef_human;assert(load());auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});contactAuditOnly=true;std::ofstream csv(argc>1?argv[1]:"joint-trace.csv");csv.precision(10);
 csv<<"actor,lod,side,tick,stage,aim,elbow_flex_deg,wrist_bend_deg,wrist_twist_deg,upper_hinge_alignment_deg,fore_hinge_alignment_deg,forearm_vs_upper_transform_delta_deg,palm_vs_forearm_transform_delta_deg,elbow_plane_step_deg,upper_rotation_step_deg,forearm_rotation_step_deg,palm_rotation_step_deg,source_rest_elbow_flex_deg,source_rest_wrist_bend_deg\n";
 for(int who:{3,8})for(int lod=0;lod<3;lod++){ri::Floor ff=[](double,double){return 0.;};std::function<float(V)> field=[](V){return 0.f;};ri::GroundControl gp;gp.expected=ff;BalanceWalker w(who,who%2,ff,gp,field);for(int i=0;i<30;i++)w.step({},1./60.);auto base=w.pose();Task task(who,fixture(base,who,who==3),base);f->eye=base.root+V{1,1,lod==0?2.f:lod==1?18.f:40.f};Quat prior[2][3]{};V planes[2]{};bool have[2]{false,false};
  for(int tick=0;tick<480;tick++){bool accepted=task.step(tick==30?Event::Take:tick==210?Event::Place:Event::Tick,1./60.,base);assert(accepted);auto p=task.pose();draw(*f,p,who,true);assert(groundAudit.valid);auto&S=population[who].seg;auto&L=turnActualLinks;
   for(int k=0;k<2;k++){int j=S[1].a.x<0?(1+21*k):(22-21*k);auto ra=S[j].a,rb=S[j+1].a,rc=S[j+2].a;V u0=(rb-ra).normal(),l0=(rc-rb).normal(),hand0=(S[j+2].b-rc).normal();V u=L[j].q.apply(u0),l=L[j+1].q.apply(l0),hand=L[j+2].q.apply(hand0);V n=cross(u,l).normal(),n0=cross(u0,l0).normal(),across=(S[j+9].a-S[j+18].a).normal();
    double flex=angle(u,l),bend=angle(l,hand),twist=projectRoll(L[j+1].q.apply(across),L[j+2].q.apply(across),l),ua=angle(L[j].q.apply(n0),n),fa=angle(L[j+1].q.apply(n0),n);
    double dp=have[k]?angle(planes[k],n):0,su=have[k]?qangle(prior[k][0],L[j].q):0,sf=have[k]?qangle(prior[k][1],L[j+1].q):0,sh=have[k]?qangle(prior[k][2],L[j+2].q):0;
    csv<<who<<','<<lod<<','<<k<<','<<tick<<','<<int(task.state().stage)<<','<<p.workAim[k]<<','<<flex<<','<<bend<<','<<twist<<','<<ua<<','<<fa<<','<<qangle(L[j].q,L[j+1].q)<<','<<qangle(L[j+1].q,L[j+2].q)<<','<<dp<<','<<su<<','<<sf<<','<<sh<<','<<angle(u0,l0)<<','<<angle(l0,hand0)<<'\n';
    have[k]=true;planes[k]=n;for(int b=0;b<3;b++)prior[k][b]=L[j+b].q;
   }
  }assert(task.state().stage==Stage::Done&&!task.rejected);
 }
}
