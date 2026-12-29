#include "shoulder-room.hpp"
#include <cassert>
#include <iostream>
#include <iomanip>
using namespace shoulder_fixture;
bool same(RGB a,RGB b){return a.r==b.r&&a.g==b.g&&a.b==b.b;}
void near(RGB a,RGB b,double tol){for(int i=0;i<3;i++)assert(std::abs(a[i]-b[i])<tol);}
int main(){
 Fixture f;World world(f.panels,f.sources,config(),view(),11,0,0);
 auto cam=cameraAt({0,1.5,0},{0,1.5,5});auto front=world.plan(cam);
 auto stats=front.counts();std::cout<<std::setprecision(10)<<"world panels "<<stats.opticalPanels<<" draw "<<stats.rasterPanels<<" rear panels "<<stats.behindPanels<<" sources "<<stats.opticalSources<<" rear sources "<<stats.behindSources<<"\n";
 assert(stats.opticalPanels==6&&stats.rasterPanels<6&&stats.behindPanels==2&&stats.behindSources==3);
 uint64_t rays=world.rays(),builds=world.snapshotBuilds();
 for(unsigned i=0;i<360;i++){
  double q=i*6.283185307179586/360;auto c=cameraAt({0,1.5,0},{std::sin(q),1.5,std::cos(q)});
  auto p=world.plan(c);assert(p.snapshotIdentity()==front.snapshotIdentity()&&p.epoch()==11&&p.revision()==0&&world.rays()==rays&&world.snapshotBuilds()==builds);
 }
 // Actual direct source origin is behind the camera, and its matte receiver
 // has nonzero direct light. Per-source attribution sums to the existing field.
 auto E=world.sourceIrradiance(201,101,24,24,1);assert(E.r>E.g&&E.r>0);RGB total{};
 for(auto& s:f.sources)total=total+world.sourceIrradiance(s.id,101,24,24,1);
 RGB independent{};for(unsigned k=0;k<8;k++)independent=independent+world.field().irradianceSide(0,24,24,k,1,11);
 near(total,independent,1e-10);
 luminar_view::Stats s;
 auto red=front.at(101,1,1.5,s);assert(s.primaryDiffuse.r>s.primaryDiffuse.g&&red.r>0);
 auto mirror=front.at(102,1,1.5,s);assert(s.firstSource==1&&front.sourceBehind(s.firstSource)&&s.primaryReflection.b>s.primaryReflection.r);
 auto reflected=front.at(103,.2,1.5,s);assert(s.firstReflection==4&&front.panelBehind(s.firstReflection)&&s.primaryReflection.g>s.primaryReflection.r);
 // A naive camera-frustum-only world cannot represent those paths.
 std::vector<OwnedPanel> cp;std::vector<OwnedSource> cb;
 for(auto i:front.drawIndices())cp.push_back(f.panels[i]);
 for(auto& b:f.sources)if(cam.admits(b.beam.p,b.beam.u,b.beam.v))cb.push_back(b);
 assert(!cb.empty());World clipped(cp,cb,config(),view(),11);
 auto c=clipped.plan(cam);auto lossRed=c.at(101,1,1.5,s),lossMirror=c.at(102,1,1.5,s),lossReflect=c.at(103,.2,1.5,s);
 assert(red.r>lossRed.r&&mirror.b>lossMirror.b&&reflected.g>lossReflect.g);
 // A behind-camera movable blocker occludes mirror's rear source and a
 // source colour cue changes matte illumination without retracing.
 assert(world.moveOpaque(106,{-.72,.55,-1.2},12));auto blocked=world.plan(cam);auto blockedMirror=blocked.at(102,1,1.5,s);assert(blockedMirror.b<mirror.b*.1);
 Fixture ff(true);World fresh(ff.panels,ff.sources,config(),view(),12);auto ref=fresh.plan(cam);
 for(unsigned i=0;i<16;i++)for(unsigned j=0;j<16;j++)near(blocked.at(102,(i+.5)/8,(j+.5)*3/16,s),ref.at(102,(i+.5)/8,(j+.5)*3/16,s),1e-10);
 auto before=blocked.at(101,1,1.5,s);uint64_t br=world.rays(),mb=world.lastMoveRays();
 assert(world.cue(201,{0,0,0}));auto black=world.plan(cam);auto after=black.at(101,1,1.5,s);assert(after.r<before.r&&world.rays()==br);
 assert(same(front.at(102,1,1.5,s),mirror)); // old historical frame immutable
 assert(world.cue(201,f.sources[0].beam.flux));auto restored=world.plan(cam);near(restored.at(101,1,1.5,s),before,1e-10);
 auto directBefore=world.sourceIrradiance(201,101,24,24,1);assert(world.moveOpaque(106,{-2.7,.55,-1.2},13));auto directAfter=world.sourceIrradiance(201,101,24,24,1);assert(directAfter.r<directBefore.r*.35);
 // DLT0.9 sky transfer remains independently reusable across camera moves/cues.
 World withSky(f.panels,f.sources,config(),view(),1,2,4,600000);auto skyPlan=withSky.plan(cam);uint64_t sr=withSky.skyRays();assert(sr>0);auto other=withSky.plan(cameraAt({0,1.5,0},{0,1.5,-1}));assert(other.snapshotIdentity()==skyPlan.snapshotIdentity()&&withSky.skyRays()==sr);assert(withSky.cue(201,{0,0,0})&&withSky.skyRays()==sr);
 bool rejected=false;try{front.at(105,1,1,s);}catch(const std::logic_error&){rejected=true;}assert(rejected);
 bool duplicate=false;auto dup=f.panels;dup[1].id=dup[0].id;try{World bad(dup,f.sources,config(),view(),1);}catch(const std::invalid_argument&){duplicate=true;}assert(duplicate);
 // Frustum side crossing and near-plane intersection cannot be dropped.
 assert(cam.admits({-9,.8,3},{18,0,0},{0,1,0}));assert(cam.admits({0,.8,-1},{0,0,3},{0,1,0}));assert(!cam.admits({9,0,2},{1,0,0},{0,1,0}));
 std::cout<<"rear direct before/clip "<<red.r<<"/"<<lossRed.r<<" rear aperture blue "<<mirror.b<<"/"<<lossMirror.b<<" rear geometry green "<<reflected.g<<"/"<<lossReflect.g<<" rear blocker blue "<<blockedMirror.b<<" move_rays "<<mb<<" source_cue_red "<<before.r<<"/"<<after.r<<" shadow_source_irradiance "<<directBefore.r<<"/"<<directAfter.r<<" sky_rays_reused "<<sr<<"\n";
 std::cout<<"360 camera plans no optical mutation; 256 moved-vs-fresh RGB exact tolerance; restored historical view; stable IDs/near crossing verified\n";
}
