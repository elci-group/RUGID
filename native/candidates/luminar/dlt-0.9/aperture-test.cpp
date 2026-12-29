#include "luminar-view.hpp"
#include <cassert>
#include <iostream>
#include <iomanip>
using namespace luminar_unified;
using luminar_view::Snapshot;using luminar_view::Stats;
static double diff(RGB a,RGB b){return std::max({std::abs(a.r-b.r),std::abs(a.g-b.g),std::abs(a.b-b.b)});}
Panel plane(double x,double z,Material m,double w=2){return {{x-w/2,-1,z},{w,0,0},{0,2,0},m,0,8};}
int main(){
 const double pi=3.14159265358979323846,theta=.35;Material dark{{},{},{},1,1.45},mirror{{},{.8,.8,.8},{},0,1.45},white{{.65,.65,.65},{},{},1,1.45};Config c;c.depth=2;c.diffuseSamples=2;
 std::vector<Panel> panels={plane(10,2,dark)};
 Beam b{{-1,-1,0},{2,0,0},{0,2,0},{0,0,1},{4,8,12},16};Field field;assert(field.bake(panels,{b},c,1));
 luminar_view::Config vc;vc.apertureHalfAngle=theta;vc.skyHorizon={.2,.3,.4};vc.skyZenith={.05,.1,.3};vc.skyGround={.01,.02,.03};
 Snapshot legacy(field,1),v(field,1,vc);Stats s;RGB expected=b.flux*(1/(4*pi*std::sin(theta)*std::sin(theta)));auto E=v.trace({0,0,2},{0,0,-1},s);assert(diff(E,expected)<1e-13&&s.apertureHits==1&&s.firstSource==0);assert(legacy.trace({0,0,2},{0,0,-1},s).peak()==0);
 auto front=v.trace({0,0,-2},{0,0,1},s);assert(diff(front,vc.skyHorizon)<1e-13&&s.apertureHits==0);auto off=v.trace({4,0,2},{0,0,-1},s);assert(diff(off,vc.skyHorizon)<1e-13&&s.apertureHits==0);
 // Actual aperture intersected at centre from outside cone must not emit.
 auto outside=v.trace({1.1,0,2},{-1.1,0,-2},s);assert(s.apertureHits==0&&diff(outside,vc.skyHorizon)<1e-13);
 auto malformedInside=v.trace({4,0,2},{0,1,0},s,1);assert(malformedInside.peak()==0&&s.unresolved.peak()==1&&s.skyHits==0);
 auto zen=v.trace({4,0,2},{0,1,0},s);assert(diff(zen,vc.skyZenith)<1e-13&&s.skyHits==1);
 auto ground=v.trace({4,0,2},{0,-1,0},s);assert(diff(ground,vc.skyGround)<1e-13&&s.skyHits==1);
 // Opaque primary mask, and aperture before a raster-selected farther receiver.
 Field occluded;assert(occluded.bake({plane(0,1,dark),plane(0,-1,dark)},{b},c,2));Snapshot o(occluded,2,vc);
 auto blocked=o.trace({0,0,2},{0,0,-1},s);assert(blocked.peak()==0&&s.first==0&&s.apertureHits==0);
 auto raster=v.at(0,1,1,{10,0,4},s);assert(raster.peak()==0&&s.first==0);
 Field far;assert(far.bake({plane(0,-1,dark)},{b},c,3));Snapshot fv(far,3,vc);auto above=fv.at(0,1,1,{0,0,2},s);assert(diff(above,E)<1e-13&&s.apertureHits==1&&s.first==UINT32_MAX);
 // Actual reflection sees the source on same side as eye, no direct camera/source conflation.
 Field ref;assert(ref.bake({plane(0,3,mirror)},{b},c,4));Snapshot rv(ref,4,vc);auto R=rv.trace({0,0,1},{0,0,1},s);assert(diff(R,E*.8)<1e-12&&s.first==0&&s.apertureHits==1&&s.reflected==1);
 // Closed dielectric slab: both actual interfaces precede the source, no fabricated alpha.
 Material glass{{},{},{.85,.90,.80},0,1.52};
 auto lo=plane(0,1,glass),hi=plane(0,1.2,glass);lo.medium=hi.medium=1;
 std::vector<Panel> slab={lo,hi,{{-1,-1,1},{0,0,.2},{0,2,0},glass,1,8},{{1,-1,1},{0,0,.2},{0,2,0},glass,1,8},{{-1,-1,1},{2,0,0},{0,0,.2},glass,1,8},{{-1,1,1},{2,0,0},{0,0,.2},glass,1,8}};
 Field gf;assert(gf.bake(slab,{b},c,6));Snapshot gview(gf,6,vc);auto through=gview.trace({0,0,2},{0,0,-1},s);
 assert(diff(through,E.mul(glass.transmitted).mul(glass.transmitted))<1e-12&&s.transmitted==2&&s.apertureHits==1&&s.first==1&&s.firstTransmission==0);
 Beam nearer=b;nearer.p.z=.5;nearer.flux={8,4,2};Field mf;assert(mf.bake(panels,{b,nearer},c,7));Snapshot multiple(mf,7,vc);
 auto close=multiple.trace({0,0,2},{0,0,-1},s);assert(s.firstSource==1&&diff(close,nearer.flux*(1/(4*pi*std::sin(theta)*std::sin(theta))))<1e-12);
 // Source cue affects new immutable snapshot, not old or source trace count.
 auto rays=field.traceRays;assert(field.cue(0,{2,3,4},1));Snapshot updated(field,1,vc);auto e2=updated.trace({0,0,2},{0,0,-1},s);assert(diff(e2,RGB{2,3,4}*(1/(4*pi*std::sin(theta)*std::sin(theta))))<1e-13);assert(diff(v.trace({0,0,2},{0,0,-1},s),E)==0&&field.traceRays==rays);
 // Oblique beam flux: midpoint angular quadrature of radiance*cos incidence over cone.
 Beam ob=b;ob.d={0,.3,1};Field obf;assert(obf.bake(panels,{ob},c,5));Snapshot ov(obf,5,vc);Dir axis;unit(ob.d,axis);auto O=ov.trace(axis*2,axis*(-1),s);assert(s.apertureHits==1);
 double integral=0;const int N=256,M=512;Dir x{1,0,0},y=cross(axis,x);for(int j=0;j<N;j++){double t=theta*(j+.5)/N;for(int i=0;i<M;i++){double phi=2*pi*(i+.5)/M;Dir q=axis*std::cos(t)+(x*std::cos(phi)+y*std::sin(phi))*std::sin(t);integral+=q.z*std::sin(t)*(theta/N)*(2*pi/M);}}
 double fluxError=diff(O*(4*integral),ob.flux);assert(fluxError<3e-5);
 uint64_t repeat=0;for(int k=0;k<4096;k++){Dir d{(k%31-15)*.025,(k%23-11)*.025,-1};auto r1=v.trace({0,0,2},d,s),r2=v.trace({0,0,2},d,s);assert(diff(r1,r2)==0&&valid(r1,v.bound()+1e-7));++repeat;}
 try{auto bad=vc;bad.apertureHalfAngle=1.56;Snapshot invalid(obf,5,bad);assert(false);}catch(const std::invalid_argument&){}
 assert(field.invalidate(2));try{Snapshot invalid(field,1,vc);assert(false);}catch(const std::logic_error&){}
 std::cout<<std::setprecision(12)<<"aperture RGB "<<E.r<<" "<<E.g<<" "<<E.b<<" reflected "<<R.r<<" "<<R.g<<" "<<R.b<<" transmitted "<<through.r<<" "<<through.g<<" "<<through.b<<" cue "<<e2.r<<" "<<e2.g<<" "<<e2.b<<" oblique_numeric_flux_error "<<fluxError<<" angular_samples "<<N*M<<" repeated "<<repeat<<" legacy_zero, near_source_mask, opaque_block, backside, cone, sky, cue, stale, invalid_cone PASS\n";
}
