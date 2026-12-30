#pragma once
#include "gait.hpp"
struct GroundFixture {
 // Heights are artificial modelled surfaces in metres, not photogrammetry.
 int kind=0; // 0 flat, 1 plane, 2 smooth shallow ridge + ripple, 3 expected or observed movable benign ridge
 bool active=false;ri::P centre{};double yaw=0;double amplitude=.023;
 double h(double x,double z) const{
  if(kind==0)return 0.;
  if(kind==1)return .03*x+.045*z;
  if(kind==2)return .015*z+.011*sin(4.5*z)+.007*sin(5*x+1.7*z);
  if(!active)return 0.;
  auto d=ri::rotate({x-centre.x,0,z-centre.z},-yaw);
  return amplitude*exp(-(d.x*d.x/.0013+d.z*d.z/.018));
 }
};
