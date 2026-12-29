#include "road-paint.hpp"
#include <cassert>
#include <cstdio>
#include <limits>
using namespace roadpaint;
int main(){
 Registry r;Mark m;m.id=41;m.road=5;m.a={0,0};m.b={36,0};m.width=3;m.wordS=18;m.evidence=Evidence::PointOnly;
 assert(!r.add(m));m.evidence=Evidence::ReferenceLine;assert(!r.add(m));m.evidence=Evidence::PhotoApprox;assert(!r.add(m));
 Registry preview(true);assert(preview.add(m));
 m.evidence=Evidence::Surveyed;assert(r.add(m));assert(!r.add(m));
 Mark lane=m;lane.id=42;lane.kind=Kind::Lane;lane.wordS=18;lane.a={36,0};lane.b={96,0};assert(r.add(lane));
 Mark invalid=m;invalid.id=99;invalid.width=std::numeric_limits<double>::quiet_NaN();assert(!r.add(invalid));
 assert(r.at({2,.12},.02,true,5).coverage>.5);
 assert(r.at({2,.12},.02,false,5).coverage==0);
 assert(r.at({2,.12},.02,true,6).coverage==0);
 assert(r.at({2,4},.02,true,5).coverage==0);
 assert(r.at({9.9,2.95},.02,true,5).coverage==0); // phase in the 1 m gap
 assert(r.at({10.9,2.95},.02,true,5).coverage>.5);
 assert(r.at({50,2.95},.02,true,5).coverage>.5);
 std::vector<Sample> before;double b=0,a=0;size_t count=0,covered=0;
 for(int i=0;i<360;i++)for(int j=0;j<34;j++){auto q=r.at({i*.10+.05,j*.10+.05},.04,true,5);before.push_back(q);b+=q.coverage;covered+=q.coverage>0;assert(q.coverage>=0&&q.coverage<=1);++count;}
 assert(r.advance(41,780,240000,220000));
 for(int i=0;i<360;i++)for(int j=0;j<34;j++){auto q=r.at({i*.10+.05,j*.10+.05},.04,true,5);auto old=before[i*34+j];assert(q.coverage<=old.coverage+1e-12);a+=q.coverage;++count;}
 assert(a<b*.8&&a>0);
 assert(r.maintain(41));for(int i=0;i<360;i++)for(int j=0;j<34;j++){auto q=r.at({i*.10+.05,j*.10+.05},.04,true,5);auto old=before[i*34+j];assert(q.coverage==old.coverage&&q.roughness==old.roughness&&q.r==old.r&&q.nx==old.nx);++count;}
 Wear w{UINT64_MAX,0,0,0};assert(!increment(w,1,0,0)&&w.days==UINT64_MAX);assert(repaint(w)&&w.days==0&&w.generation==1);
 Material original{.07,.08,.09,.79,.02,-.01};auto v=blend(original,{});
 assert(v.r==original.r&&v.g==original.g&&v.b==original.b&&v.roughness==original.roughness&&v.nx==original.nx&&v.nz==original.nz);
 printf("sample_checks=%zu fresh_sum=%.9f worn_sum=%.9f retained_pct=%.3f marked_samples=%zu repaint_exact=yes point_reference_refused=yes road_owner_and_surface_gate=yes\n",count,b,a,100*a/b,covered);
}
