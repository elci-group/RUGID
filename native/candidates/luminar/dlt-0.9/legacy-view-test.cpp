#include "luminar-view.hpp"
#include <cassert>
#include <iostream>
#include <iomanip>
using namespace luminar_unified;
using luminar_view::Snapshot;using luminar_view::Stats;
double dist(RGB a,RGB b){return std::max({std::abs(a.r-b.r),std::abs(a.g-b.g),std::abs(a.b-b.b)});}
Panel xy(double x,double z,Material m,unsigned medium=0,double w=2){return {{x-w/2,-1,z},{w,0,0},{0,2,0},m,medium,32};}
int main(){
 Material glossy{{},{.75,.75,.75},{},0,1.45}, diffuse{{.8,.8,.8},{},{},1,1.45}, glass{{},{.04,.04,.04},{.85,.9,.8},0,1.52}, stop{{},{},{},1,1.45};
 // Mirror at z=0: reverse eye launch from z=-2, reflection hits back receiver at z=-4.
 std::vector<Panel> p={xy(0,0,glossy),xy(0,-4,diffuse),xy(4,-4,diffuse)};
 std::vector<Beam> sources={{{-1,-1,-3},{2,0,0},{0,2,0},{0,0,-1},{12,3,1},64},{{3,-1,-3},{2,0,0},{0,2,0},{0,0,-1},{1,4,12},64}};
 Config c;c.depth=3;c.diffuseSamples=4;c.maxRays=8000000;Field f;assert(f.bake(p,sources,c,1));Snapshot view(f,1);
 Stats a,b,repeat;auto A=view.at(0,1,1,{0,0,-2},a),B=view.at(0,1,1,{-2,0,-2},b);
 assert(a.firstReflection==1&&b.firstReflection==2&&A.r>A.b&&B.b>B.r&&dist(A,B)>0.1);
 auto ar=view.trace({0,0,-2},{0,0,1},repeat);assert(dist(A,ar)==0&&repeat.first==0&&a.primaryTransmission.peak()==0);
 assert(dist(A,a.primaryReflection)==0&&dist(B,b.primaryReflection)==0);
 RGB prev=A;assert(f.cue(0,{2,12,4},1));Snapshot updated(f,1);auto after=updated.at(0,1,1,{0,0,-2},repeat);assert(after.g>after.r&&dist(after,prev)>.1&&dist(view.at(0,1,1,{0,0,-2},repeat),prev)==0);
 // Black opaque occlusion panel behind eye, only first reflected path blocked.
 auto moved=p; moved.push_back(xy(0,-3,stop));Field block;assert(block.bake(moved,sources,c,1));Snapshot blocked(block,1);auto blockedA=blocked.at(0,1,1,{0,0,-2},repeat);assert(repeat.firstReflection==3&&blockedA.peak()==0);
 std::cout<<std::setprecision(12)<<"mirror reflected receiver A "<<a.firstReflection<<" RGB "<<A.r<<" "<<A.g<<" "<<A.b<<" B "<<b.firstReflection<<" RGB "<<B.r<<" "<<B.g<<" "<<B.b<<" occluded "<<blockedA.peak()<<" source_cued "<<after.r<<" "<<after.g<<" "<<after.b<<" initial_snapshot_unchanged yes\n";
 // Closed slab z=[0,.2]. Back wall after refraction. Sources beam from z=1 to wall.
 p={xy(0,0,glass,1),xy(0,.2,glass,1),{{-1,-1,0},{0,0,.2},{0,2,0},glass,1,8},{{1,-1,0},{0,0,.2},{0,2,0},glass,1,8},{{-1,-1,0},{2,0,0},{0,0,.2},glass,1,8},{{-1,1,0},{2,0,0},{0,0,.2},glass,1,8},xy(0,3,diffuse,0,4)};
 sources={{{-2,-1,1},{4,0,0},{0,2,0},{0,0,1},{8,12,16},64}};
 Field g;assert(g.bake(p,sources,c,3));Snapshot v(g,3);auto T=v.trace({0,0,-2},{0,0,1},a);assert(a.first==0&&a.firstTransmission==1&&a.transmitted>=2&&T.peak()>.01&&a.primaryTransmission.peak()>0&&T.peak()<=v.bound());
 auto T2=v.at(0,1.4,1,{-.35,0,-2},b);assert(b.firstTransmission==1&&b.transmitted>=2&&T2.peak()>0&&T2.peak()<=v.bound());
 // From inside, incidence above critical angle (>41 degrees for 1.52)
 auto tir=v.trace({0,0,.1},{.8,0,.6},repeat,1);assert(repeat.tir>=1&&repeat.first==1&&valid(tir,v.bound()+1e-7));
 luminar_view::Config stopAtFirst;stopAtFirst.depth=0;Snapshot bounded(g,3,stopAtFirst);auto cut=bounded.trace({0,0,-2},{0,0,1},repeat);assert(cut.peak()==0&&repeat.cut==2&&repeat.unresolved.peak()<=1.000001&&repeat.unresolved.peak()>.8);
 std::cout<<"inside TIR and zero-depth unresolved bound passed "<<repeat.unresolved.peak()<<"\n";
 // Source illumination stationary between camera poses; query repeat exact and independent from source tracing.
 auto n=g.traceRays;uint64_t rays=0;double peak=0;
 for(unsigned k=0;k<1200;k++){Stats x,y;Dir eye{-.7+1.4*(k%31)/30.,.05*(k%9),-2.};auto v1=v.at(0,(k%21+.5)/21*2,(k%11+.5)/11*2,eye,x),v2=v.at(0,(k%21+.5)/21*2,(k%11+.5)/11*2,eye,y);assert(dist(v1,v2)==0&&x.rays==y.rays&&valid(v1,v.bound()+1e-7)&&valid(x.unresolved,1.000001));rays+=x.rays;peak=std::max(peak,v1.peak());}assert(g.traceRays==n);
 assert(g.invalidate(4));try{Snapshot bad(g,3);assert(false);}catch(const std::logic_error&){}
 std::cout<<"glass RGB "<<T.r<<" "<<T.g<<" "<<T.b<<" oblique "<<T2.r<<" "<<T2.g<<" "<<T2.b<<" second interface "<<a.firstTransmission<<" transmitted paths "<<a.transmitted<<" unresolved_weight "<<a.unresolved.peak()<<" camera_queries 2400 repeat_exact yes total_rays "<<rays<<" observed_peak "<<peak<<" theoretical_bound "<<v.bound()<<" source_rays_unchanged "<<n<<" stale rejected\n";
}
