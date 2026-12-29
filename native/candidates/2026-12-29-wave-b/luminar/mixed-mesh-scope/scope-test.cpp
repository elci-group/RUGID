#include "scene.hpp"
#include <cassert>
#include <cstdio>
#include <random>
#include <numeric>
using namespace meshscope;
#include "lamp-source.hpp"
static bool equal(Hit a,Hit b){return a.code==b.code&&a.id==b.id&&std::abs(a.t-b.t)<1e-9;}
Hit independent(const Mesh&m,V a,V b){
 Hit h;V d=b-a;double eps=std::min(.02,1e-4/len(d));
 for(uint32_t i=0;i<m.tri.size();i++){auto&t=m.tri[i];V e=t.b-t.a,f=t.c-t.a,n=cross(e,f);double dn=dot(n,d);if(std::abs(dn)<1e-14)continue;
  double q=dot(n,t.a-a)/dn;if(q<=eps||q>=1||q>h.t+1e-11)continue;
  V v=a+d*q-t.a;double aa=dot(e,e),ab=dot(e,f),bb=dot(f,f),av=dot(e,v),bv=dot(f,v);double det=aa*bb-ab*ab;
  double x=(bb*av-ab*bv)/det,y=(aa*bv-ab*av)/det;
  if(x>=0&&y>=0&&x+y<=1&&(h.id==0||q<h.t-1e-12||(std::abs(q-h.t)<=1e-12&&t.id<h.id)))h={Code::Hit,q,t.id,i};
 }return h;
}
int main(int argc,char**argv){
 assert(argc==3);auto actual=readScene(argv[1]);auto m=std::make_shared<Mesh>(convert(actual),domain(),1);auto all=Scope::make(m,domain(),10000,200000);
 size_t checks=0,rayhits=0;std::mt19937_64 r(0x2912);auto rand=[&](double a,double b){return a+(b-a)*double(r()>>11)*0x1p-53;};
 for(int i=0;i<180;i++){V a{rand(-55,55),rand(1,24),rand(-52,52)},b{rand(-55,55),rand(0,24),rand(-52,52)};
  auto h=all.trace(a,b),ref=independent(*m,a,b);assert(equal(h,ref));rayhits+=h.code==Code::Hit;++checks;}
 size_t minchunk=10000,maxchunk=0,mintris=1000000,maxtris=0;
 for(int j=0;j<12;j++){double x=-37+6*j,z=-20+3*j;Box b{{x,-.5,z},{x+22,22,z+24}};auto s=Scope::make(m,b,1000,200000);minchunk=std::min(minchunk,s.chunks.size());maxchunk=std::max(maxchunk,s.chunks.size());mintris=std::min(mintris,s.resident);maxtris=std::max(maxtris,s.resident);
  for(int i=0;i<180;i++){V a{rand(b.a.x,b.b.x),rand(b.a.y,b.b.y),rand(b.a.z,b.b.z)},q{rand(b.a.x,b.b.x),rand(b.a.y,b.b.y),rand(b.a.z,b.b.z)};assert(equal(s.trace(a,q),all.trace(a,q)));++checks;}
  assert(s.trace(b.a,{b.b.x+1,b.b.y,b.b.z}).code==Code::OutsideScope);
 }
 bool failed=false;try{Scope::make(m,domain(),1,100);}catch(const std::length_error&){failed=true;}assert(failed);
 size_t hits=0,rearRefl=0,rearLight=0,controlWrong=0,primary=0;unsigned plans=0;uint64_t generation=m->generation;
 for(int k=0;k<8;k++){
  double angle=k*3.141592653589793/4.;Camera c{{0,4.5,0},{std::cos(angle),0,std::sin(angle)},{-std::sin(angle),0,std::cos(angle)},{0,1,0}};
  auto raster=rasterPlan(*m,c);size_t submitted=std::accumulate(raster.begin(),raster.end(),size_t(0));assert(submitted<m->tri.size()&&submitted>100);
  plans++;auto startRefl=rearRefl,startWrong=controlWrong,startLight=rearLight;
  for(int ix=0;ix<48;ix++)for(int iy=0;iy<30;iy++){
   V dir=norm(c.forward+c.right*((ix+.5)/24.-1)*c.xTan+c.up*((iy+.5)/15.-1)*c.yTan);double h=endInside(domain(),c.eye,dir,90);V end=c.eye+dir*h;
   auto p=all.trace(c.eye,end),draw=all.trace(c.eye,end,0,&raster);assert(equal(p,draw));++primary;if(p.code!=Code::Hit)continue;
   hits++;auto&t=m->tri[p.index];V q=c.eye+(end-c.eye)*p.t,n=norm(cross(t.b-t.a,t.c-t.a));if(dot(n,dir)>0)n=n*(-1);
   V from=q+n*.001;V reflected=norm(dir-n*(2*dot(n,dir)));double span=endInside(domain(),from,reflected,70);
   if(span>.02){auto full=all.trace(from,from+reflected*span,t.id);auto clip=all.trace(from,from+reflected*span,t.id,&raster);
    if(full.code==Code::Hit){V dest=from+reflected*(span*full.t);if(dot(dest-c.eye,c.forward)<0){rearRefl++;assert(full.id);if(!equal(full,clip))controlWrong++;}}
   }
   for(size_t j=0;j<16;j++){V light=lampPos[j]+lampAxis[j]*.1;if(dot(light-c.eye,c.forward)>=0||dot(norm(light-q),n)<=0)continue;
    if(all.trace(from,light,t.id).code==Code::ClearSegment)rearLight++;}
  }
  assert(all.mesh->generation==generation);printf("view=%d raster_faces=%zu rear_refl=%zu wrong=%zu rear_light=%zu\n",k,submitted,rearRefl-startRefl,controlWrong-startWrong,rearLight-startLight);
 }
 fprintf(stderr,"rearLight=%zu rearRefl=%zu wrong=%zu\n",rearLight,rearRefl,controlWrong);assert(rearLight>0&&rearRefl>0&&controlWrong>0);
 printf("source_triangles=%zu admitted=%zu rejected_degenerate=%zu chunks=%zu allocation_bytes=%zu\n",actual.size(),m->tri.size(),m->rejected,m->chunks.size(),m->bytes());
 printf("independent_reference_and_window_checks=%zu global_reference_hits=%zu bounded_chunks=%zu..%zu bounded_triangles=%zu..%zu outside_and_budget_rejected=yes\n",checks,rayhits,minchunk,maxchunk,mintris,maxtris);
 printf("camera_plans=%u primary_exact=%zu visible_hits=%zu behind_camera_reflected_geometry=%zu camera_only_control_wrong=%zu behind_eye_direct_visible_samples=%zu no_rebuild=yes\n",plans,primary,hits,rearRefl,controlWrong,rearLight);
 // Actual MINI non-glass geometry is used as a controlled moving opaque blocker on a clear horizontal segment.
 V a{},b{},place{};bool clear=false;
 for(int x=-20;x<=20&&!clear;x+=5)for(int z=-10;z<=20&&!clear;z+=5){V p{double(x),.8,double(z-4)},q{double(x),.8,double(z+4)};if(all.trace(p,q).code==Code::ClearSegment){a=p;b=q;place={double(x),0,double(z)};clear=true;}}
 assert(clear);auto base=convert(actual),car=readMini(argv[2],place,1000000000ULL);auto sourceCar=car.size();base.insert(base.end(),car.begin(),car.end());auto moving=std::make_shared<Mesh>(std::move(base),domain(),2);auto near=Scope::make(moving,domain(),10000,200000);auto block=near.trace(a,b);assert(block.code==Code::Hit&&block.id>=1000000000ULL);
 base=convert(actual);auto carMoved=readMini(argv[2],place+V{8,0,0},1000000000ULL);base.insert(base.end(),carMoved.begin(),carMoved.end());auto far=Scope::make(std::make_shared<Mesh>(std::move(base),domain(),3),domain(),10000,200000);
 assert(far.trace(a,b).code==Code::ClearSegment&&equal(near.trace(a,b),block)&&all.mesh->generation==1);
 printf("moving_actual_mini_non_glass_source_triangles=%zu blocker_id=%llu old_snapshot_immutable=yes moved_clear=yes source_scene_clear=yes controlled_ground_pose=(%.2f,%.2f,%.2f)\n",sourceCar,(unsigned long long)block.id,place.x,place.y,place.z);
}
