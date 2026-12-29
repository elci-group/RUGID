#include "luminar-view.hpp"
#include <cassert>
#include <iostream>
#include <iomanip>
using namespace luminar_unified;
using luminar_view::SkyIncident;
using luminar_view::Snapshot;
using luminar_view::Stats;
static bool eq(RGB a,RGB b){return a.r==b.r&&a.g==b.g&&a.b==b.b;}
static void near(double a,double b,double eps){assert(std::abs(a-b)<eps);}
static void near(RGB a,RGB b,double eps){for(int c=0;c<3;c++)near(a[c],b[c],eps);}
static Material matte{{.6,.4,.2},{},{},.8,1.5},black{{},{},{},1.,1.5};
static Panel floorPanel(){return {{-1,0,-1},{0,0,2},{2,0,0},matte,0,2};}
static Panel roof(Dir pos){return {pos,{0,0,100},{100,0,0},black,0,2};}
static Beam source(bool broad=false){return broad?Beam{{-50,5,-50},{100,0,0},{0,0,100},{0,-1,0},{},4}:Beam{{2,2,2},{.5,0,0},{0,0,.5},{0,1,0},{},4};}
static Config cfg(double cone=0){Config c;c.sidedIncident=true;c.sparseIncident=true;c.depth=1;c.diffuseSamples=0;c.apertureHalfAngle=cone;c.angularSamples=8;return c;}
static luminar_view::Config camera(double cone=0){luminar_view::Config c;c.apertureHalfAngle=cone;c.skyHorizon={.1,.2,.3};c.skyZenith={.4,.3,.2};c.skyGround={.02,.04,.06};return c;}
int main(){
 std::cout<<std::setprecision(10);
 Field f;assert(f.bake({floorPanel()},{source()},cfg(),1));
 SkyIncident sky(f,1,64,32,1000000);assert(sky.matches(f,1));
 auto a=sky.at(0,1,1,0),b=sky.at(0,1,1,1);
 near(a.support(),1,1e-12);near(b.support(),1,1e-12);
 near(a.zenith,2./3,.0002);near(a.horizon,1./3,.0002);assert(a.ground==0);
 near(b.ground,2./3,.0002);near(b.horizon,1./3,.0002);assert(b.zenith==0);
 auto c=camera();Snapshot base(f,1,c),active(f,1,c,&sky);Stats s,t;
 auto on=active.at(0,1,1,{0,1,0},s),off=base.at(0,1,1,{0,1,0},t);
 near(on,a.eval(c.skyHorizon,c.skyZenith,c.skyGround).mul(matte.diffuse),1e-12);
 assert(eq(off,{})&&eq(s.primaryDiffuse,on)&&eq(s.primaryReflection,{})&&eq(s.primaryTransmission,{}));
 auto down=active.at(0,1,1,{0,-1,0},s);near(down,b.eval(c.skyHorizon,c.skyZenith,c.skyGround).mul(matte.diffuse),1e-12);
 auto bg=active.trace({0,2,0},{0,1,0},s);assert(eq(bg,base.trace({0,2,0},{0,1,0},t)));
 // Independent analytic vertical normal: projected hemisphere E|y|=4/(3pi).
 auto p=floorPanel();p.p={0,-1,-1};p.u={0,2,0};p.v={0,0,2};
 Field vf;assert(vf.bake({p},{source()},cfg(),1));SkyIncident vsky(vf,1,64,64,1000000);
 auto v=vsky.at(0,1,1,0);near(v.zenith,2/(3*luminar_view::skyPi),.001);near(v.ground,2/(3*luminar_view::skyPi),.001);
 near(v.horizon,1-4/(3*luminar_view::skyPi),.001);
 // Broad roof blocks all sampled upper rays at centre, leaves lower side exactly unchanged.
 Field shadow;assert(shadow.bake({floorPanel(),roof({-50,1,-50})},{source()},cfg(),1));SkyIncident shade(shadow,1,64,32,1000000);
 assert(shade.at(0,1,1,0).support()==0);near(shade.at(0,1,1,1).support(),1,1e-12);
 assert(shade.stats().geometryBlocked>0);assert(!sky.matches(shadow,1));
 bool rejected=false;try{Snapshot bad(shadow,1,c,&sky);}catch(const std::invalid_argument&){rejected=true;}assert(rejected);
 assert(shadow.movePanel(1,{200,1,200},2));assert(!shade.matches(shadow,2));SkyIncident moved(shadow,2,64,32,1000000);near(moved.at(0,1,1,0).support(),1,1e-12);
 Field fresh;assert(fresh.bake({floorPanel(),roof({200,1,200})},{source()},cfg(),2));SkyIncident rebuilt(fresh,2,64,32,1000000);
 for(unsigned i=0;i<2;i++)for(unsigned side=0;side<2;side++)for(unsigned x=0;x<3;x++)for(unsigned y=0;y<3;y++){
  const auto&a=moved.at(i,x,y,side);const auto&b=rebuilt.at(i,x,y,side);assert(a.horizon==b.horizon&&a.zenith==b.zenith&&a.ground==b.ground);
 }
 // Source aperture occupies a finite support cone; a black cue remains an aperture
 // under the camera's existing convention. Analytic projected blocked fraction sin^2(theta).
 constexpr double angle=.5;Field af;assert(af.bake({floorPanel()},{source(true)},cfg(angle),9));SkyIncident as(af,9,64,64,1000000);
 double blocked=1-as.at(0,1,1,0).support();near(blocked,std::pow(std::sin(angle),2),1./64+.0000001);
 assert(as.stats().apertureBlocked>0);
 auto ac=camera(angle);Snapshot old(af,9,ac,&as);
 auto before=old.at(0,1,1,{0,1,0},s);uint64_t paths=af.traceRays,n=as.stats().rays;
 assert(af.cue(0,{8,6,4},9)&&as.matches(af,9)&&af.traceRays==paths);
 Snapshot updated(af,9,ac,&as),updatedWithoutSky(af,9,ac);auto changed=updated.at(0,1,1,{0,1,0},s);
 auto lampOnly=updatedWithoutSky.at(0,1,1,{0,1,0},s);near(changed-lampOnly,before,1e-12);
 assert(eq(old.at(0,1,1,{0,1,0},s),before)&&as.stats().rays==n);
 auto other=ac;other.skyHorizon={.08,.01,.1};other.skyZenith={.4,.5,.7};other.skyGround={.4,.5,.7};
 Snapshot recolor(af,9,other,&as),recolorOff(af,9,other);
 near(recolor.at(0,1,1,{0,1,0},s)-recolorOff.at(0,1,1,{0,1,0},t),
      as.at(0,1,1,0).eval(other.skyHorizon,other.skyZenith,other.skyGround).mul(matte.diffuse),1e-12);
 // Mirror view-boundary reflection has no extra sky diffuse term.
 auto m=floorPanel();m.m={{},{.8,.7,.6},{},0,1.5};Field mf;assert(mf.bake({m},{source()},cfg(),1));SkyIncident ms(mf,1,8,16,1000000);
 Snapshot mirror(mf,1,c,&ms),mirrorOff(mf,1,c);auto mr=mirror.at(0,1,1,{0,1,0},s);assert(eq(mr,mirrorOff.at(0,1,1,{0,1,0},t)));near(mr,c.skyZenith.mul(m.m.specular),1e-12);assert(eq(s.primaryDiffuse,{}));
 // Closed dielectric receiver intentionally excluded and treated as blocked.
 auto medium=floorPanel();medium.medium=1;medium.m={{},{},{.9,.9,.9},0,1.5};Field gf;assert(gf.bake({medium},{source()},cfg(),1));SkyIncident gs(gf,1,8,16,1000000);assert(gs.stats().rays==0&&gs.at(0,1,1,0).support()==0);
 rejected=false;try{SkyIncident tiny(f,1,64,64,10);}catch(const std::runtime_error&){rejected=true;}assert(rejected);
 auto badc=c;badc.apertureHalfAngle=.1;rejected=false;try{Snapshot bad(f,1,badc,&sky);}catch(const std::invalid_argument&){rejected=true;}assert(rejected);
 std::cout<<"open_horizontal zenith "<<a.zenith<<" analytic "<<2./3<<" vertical_zenith "<<v.zenith<<" analytic "<<2/(3*luminar_view::skyPi)
 <<" blocked_aperture_fraction "<<blocked<<" analytic "<<std::pow(std::sin(angle),2)<<"\n";
 std::cout<<"roof blocked "<<shade.stats().geometryBlocked<<" move/rebuild 36 exact nodes; cue reuse exact; mirror and background exact; stale/budget and mismatched cone rejected; dielectric held\n";
}
