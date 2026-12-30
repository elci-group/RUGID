#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-sensory.hpp"
#include "work-task.hpp"
#include <cstdio>
#include <cassert>
#include <limits>
void Frame::lensBand(int,int){}
int main(){using namespace work011;assert(teef_human::load());uint64_t checks=0,negative=0,nonfinite=0;double det_min=1e6,det_max=0,stretch_min=1e6,stretch_max=0,lower_delta=0,upper_delta_max=0;int bad_who=-1,bad_lod=-1,bad_tick=-1;V bad_v{},max_v{},min_v{};int max_who=-1,max_lod=-1,max_tick=-1,min_who=-1,min_lod=-1,min_tick=-1;
 for(int who=0;who<10;who++)for(int mirror=0;mirror<2;mirror++){ri::Floor ff=[](double,double){return 0.;};std::function<float(V)> field=[](V){return 0.f;};ri::GroundControl gp;gp.expected=ff;BalanceWalker w(who,who%2,ff,gp,field);for(int i=0;i<30;i++)w.step({},1./60.);auto base=w.pose();Task task(who,fixture(base,who,mirror),base);
  for(int tick=0;tick<480;tick++){assert(task.step(tick==30?Event::Take:tick==210?Event::Place:Event::Tick,1./60.,base));if(tick%12!=0)continue;
   const auto&p=task.pose();auto&src=teef_human::population[who];teef_human::TaskSurface form(p,src);constexpr float e=.0006f;
   auto orig=p;orig.workPitch=orig.workTwist=orig.workGaze=0;orig.workAdvance[0]=orig.workAdvance[1]=orig.workLift[0]=orig.workLift[1]=0;
   teef_human::TaskSurface rest(orig,src);
   for(int l=0;l<3;l++)for(auto&v:src.lod[l].v){bool torso=false;for(int k=0;k<4&&v.weight[k];k++)if(v.joint[k]==0)torso=true;if(!torso||v.p.y<=form.hip||v.p.y>p.headPivotY+.21f)continue;
    V x=(form.upper(v.p+V{e,0,0})-form.upper(v.p-V{e,0,0}))/(2*e),y=(form.upper(v.p+V{0,e,0})-form.upper(v.p-V{0,e,0}))/(2*e),z=(form.upper(v.p+V{0,0,e})-form.upper(v.p-V{0,0,e}))/(2*e);
    double d=x.dot(cross(y,z));if(!std::isfinite(d))nonfinite++;if(d<=0)negative++;if(d<det_min){det_min=d;bad_who=who;bad_lod=l;bad_tick=tick;bad_v=v.p;}det_max=std::max(det_max,d);double smin=std::min({x.length(),y.length(),z.length()}),smax=std::max({x.length(),y.length(),z.length()});if(smin<stretch_min){stretch_min=smin;min_v=v.p;min_who=who;min_lod=l;min_tick=tick;}if(smax>stretch_max){stretch_max=smax;max_v=v.p;max_who=who;max_lod=l;max_tick=tick;}upper_delta_max=std::max(upper_delta_max,double((form.upper(v.p)-rest.upper(v.p)).length()));checks++;
   }
   // Test form at source pelvis region well below its authored support; must match no task-field deformation.
   for(unsigned k:{4u,25u})lower_delta=std::max(lower_delta,double((form.upper(src.seg[k].a)-rest.upper(src.seg[k].a)).length()));
  }assert(task.state().stage==Stage::Done&&!task.rejected);
 }
 printf("source_torso_weighted_vertex_samples=%llu signed_jacobian_min=%.9g max=%.9g nonpositive=%llu nonfinite=%llu local_axis_stretch_min=%.9g max=%.9g lower_hip_delta_m=%.9g upper_delta_m=%.9g worst_actor=%d lod=%d tick=%d v=(%.5g %.5g %.5g)\n",(unsigned long long)checks,det_min,det_max,(unsigned long long)negative,(unsigned long long)nonfinite,stretch_min,stretch_max,lower_delta,upper_delta_max,bad_who,bad_lod,bad_tick,bad_v.x,bad_v.y,bad_v.z);
 printf("max_stretch actor=%d lod=%d tick=%d v=(%.6g %.6g %.6g), min_stretch actor=%d lod=%d tick=%d v=(%.6g %.6g %.6g)\n",max_who,max_lod,max_tick,max_v.x,max_v.y,max_v.z,min_who,min_lod,min_tick,min_v.x,min_v.y,min_v.z); return 0;
}
