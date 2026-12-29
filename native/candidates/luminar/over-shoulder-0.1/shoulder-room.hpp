#pragma once
#include "luminar-world-optics.hpp"
namespace shoulder_fixture {
using namespace luminar_world;
struct Fixture {
 std::vector<OwnedPanel> panels;std::vector<OwnedSource> sources;std::vector<unsigned> role;
 Fixture(bool blocked=false){
  Material matte{{.65,.65,.65},{},{},.8,1.5},mirror{{},{.88,.88,.88},{},0,1.45},
   rearGreen{{.12,.68,.26},{},{},.7,1.45},dark{{.025,.025,.025},{},{},1,1.45};
  // Camera A eye (0,1.5,0). Optical room extends behind its near plane.
  // Front: left matte receiver, centre mirror, right mirror, neutral floor.
  auto panel=[&](uint64_t id,Dir p,Dir u,Dir v,Material m,unsigned r,unsigned grid=32){panels.push_back({id,{p,u,v,m,0,grid}});role.push_back(r);};
  panel(101,{-3,0,5},{2.0,0,0},{0,3,0},matte,68,48);
  panel(102,{-1,0,5},{2.0,0,0},{0,3,0},mirror,72,48);
  panel(103,{1,0,5},{2.0,0,0},{0,3,0},mirror,72,48);
  panel(104,{-4,0,-4},{8,0,0},{0,0,10},matte,71,48);
  // Behind eye: actual coloured receiver panel, lit by the rear-facing finite source.
  panel(105,{1.2,0,-4},{2.6,0,0},{0,3,0},rearGreen,68,48);
  // A movable opaque panel behind camera. It intercepts rear reflection or direct light.
  panel(106,blocked?Dir{-.72,.55,-1.2}:Dir{7,.55,-1.2},{1.44,0,0},{0,1.9,0},dark,68,16);
  // Red source aimed forward onto the left matte wall entirely behind the camera.
  // Blue virtual aperture behind viewer, mirror returns it. Green/back-lit panel
  // has independent rear-facing source at x~2.4. Source 204 supplies faint fill.
  sources.push_back({201,{{-2.9,.6,-2},{1.7,0,0},{0,1.8,0},{0,0,1},{22,4,2},42}});
  sources.push_back({202,{{-.7,.55,-2.8},{1.4,0,0},{0,1.9,0},{0,0,1},{3,8,24},42}});
  sources.push_back({203,{{1.1,.45,-.65},{2.2,0,0},{0,2.1,0},{0,0,-1},{6,16,8},42}});
  sources.push_back({204,{{-.9,2.1,2.2},{1.8,0,0},{0,0,.7},{0,-1,0},{1,1,1},24}});
 }
};
inline Camera cameraAt(Dir eye,Dir aim,double tx=.8,double ty=.45){
 Dir f,r,u;unit(aim-eye,f);unit(cross(f,{0,1,0}),r);unit(cross(r,f),u);return {eye,f,r,u,tx,ty,.148};
}
inline Config config(){Config c;c.depth=3;c.diffuseSamples=4;c.cutoff=1e-9;c.maxRays=8000000;c.maxRecords=300000;c.apertureHalfAngle=.36;c.angularSamples=16;c.sidedIncident=true;c.sparseIncident=true;return c;}
inline luminar_view::Config view(){luminar_view::Config v;v.apertureHalfAngle=.36;v.skyHorizon={.008,.012,.02};v.skyZenith={.015,.02,.04};v.skyGround={.005,.006,.008};return v;}
}
