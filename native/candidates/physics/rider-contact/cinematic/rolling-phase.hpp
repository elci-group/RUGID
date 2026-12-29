#pragma once
#include <cmath>
#include <algorithm>
// Film wheel local coordinates: +Y up, +Z forward, X axle.
// For dy=-radius,dz=0, d(z)/d(phase)=-radius: positive
// travel requires positive phase so the bottom moves backward.
inline float film_wheel_phase(float signedDistance,float radius){
  return signedDistance/std::max(.1f,radius);
}
inline void film_wheel_rotate_yz(float y,float z,float py,float pz,float phase,float& outY,float& outZ){
  const float dy=y-py,dz=z-pz,c=std::cos(phase),s=std::sin(phase);
  outY=py+c*dy-s*dz;outZ=pz+s*dy+c*dz;
}
