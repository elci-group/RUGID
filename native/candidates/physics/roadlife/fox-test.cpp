#include "fox-native.hpp"
#include <cassert>
#include <cstdio>
using namespace teef_roadlife;
int main(int argc,char**argv){assert(argc==2);ModelBank gate;FoxBank bank;assert(!bank.load("/nonexistent",gate)&&!gate.usable(Species::Fox));assert(bank.load(argv[1],gate)&&gate.usable(Species::Fox)&&!gate.usable(Species::Pigeon)&&!gate.usable(Species::Squirrel));assert(bank.size()==FoxTriangles);
 unsigned faces=0,vertices=0,changed=0;double maxDelta=0,minArea=100,maxArea=0,maxNormalError=0;Vec lo{100,100,100},hi{-100,-100,-100};
 // Native mesh baseline versus bounded deformation at a known canonical coefficient.
 for(auto&t:bank.triangles()){FoxTriangle z=t;for(auto&v:z.pts){auto old=v;v=FoxBank::deform(v,{1,0,0},.07);assert(v.u==old.u&&v.v==old.v&&v.r==old.r&&v.g==old.g&&v.b==old.b);auto delta=(foxP(v)-foxP(old)).length();changed+=delta>1e-7;maxDelta=std::max(maxDelta,delta);maxNormalError=std::max(maxNormalError,fabs(foxN(v).length()-1));vertices++;lo.x=std::min(lo.x,double(old.x));lo.y=std::min(lo.y,double(old.y));lo.z=std::min(lo.z,double(old.z));hi.x=std::max(hi.x,double(old.x));hi.y=std::max(hi.y,double(old.y));hi.z=std::max(hi.z,double(old.z));}
  double ratio=area(z)/area(t);assert(std::isfinite(ratio)&&ratio>.8&&ratio<1.2);minArea=std::min(minArea,ratio);maxArea=std::max(maxArea,ratio);faces++;
 }
 Animal a;a.kind=Species::Fox;a.p={0,.23,.18};a.compression=.035;unsigned emitted=0;assert(bank.forEach(a,gate,[&](auto&t){assert(area(t)>0);emitted++;}));assert(emitted==FoxTriangles);
 a.kind=Species::Pigeon;assert(!bank.forEach(a,gate,[&](auto&){assert(false);}));a.kind=Species::Squirrel;assert(!bank.forEach(a,gate,[&](auto&){assert(false);}));
 printf("FOX_PIN triangles=%u vertices=%u changed=%u maxDisplacementMM=%.6f areaRatio=%.6f..%.6f normalsMaxError=%.9f residentBytes=%zu emitted=%u sourceBounds=%.6f,%.6f,%.6f..%.6f,%.6f,%.6f heldOtherSpecies=2\n",faces,vertices,changed,maxDelta*1000,minArea,maxArea,maxNormalError,bank.bytes(),emitted,lo.x,lo.y,lo.z,hi.x,hi.y,hi.z);
}
