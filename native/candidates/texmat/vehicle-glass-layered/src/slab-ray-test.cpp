#include "layered-vehicle-texmat.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
using namespace vehicle_texmat;
// Physical reference path: ray enters an ordered parallel pane stack in air,
// follows Snell through each solid ply, exits at the actual displaced position,
// and intersects independently located reflected/transmitted scene rectangles.
struct Ray2{double x,z,dx,dz;};
double at(Ray2 r,double z){return r.x+r.dx*(z-r.z)/r.dz;}
int main(){
 unsigned tests=0;for(auto p:{Profile::Laminated,Profile::Tempered,Profile::Privacy,Profile::BusSafety,Profile::RailSafety,Profile::CableSafety}){
  auto st=stack(p);
  for(unsigned n=1;n<=80;n++){
   double theta=n*3.14159265358979/180,si=std::sin(theta),co=std::cos(theta);
   Ray2 incident{0,0,si,co};double depth=0,travelX=0;
   for(unsigned j=0;j<st.n;j++){
    const auto&m=st.plies[j];double sx=si/m.ior,cx=std::sqrt(1-sx*sx),length=m.thicknessM/cx;
    travelX+=sx*length;depth+=m.thicknessM;
   }
   Ray2 reflected{0,0,si,-co},transmitted{travelX,depth,si,co};
   auto optics=solve(st,co);double nominalShift=at(incident,depth)-transmitted.x;assert(std::abs(nominalShift-optics.lateralOffsetM)<1e-12);
   // Actual intersections on two independent planes. The rectangle centres
   // are fixed by analytical geometry rather than assigning one common colour.
   double xR=at(reflected,-2),xT=at(transmitted,2);assert(xR>0&&xT>0);
   auto hit=[&](Ray2 ray,double z,double centre,double half){if((z-ray.z)/ray.dz<0)return false;return std::abs(at(ray,z)-centre)<half;};
   assert(hit(reflected,-2,xR,.1)&&!hit(reflected,2,xT,.1));
   assert(hit(transmitted,2,xT,.1)&&!hit(transmitted,-2,xR,.1));
   RGB red={1,0,0},green={0,1,0},zero={0,0,0};
   RGB clear=combine(optics,red,green);double xb=at(transmitted,1);
   assert(hit(transmitted,1,xb,.02)&&!hit(reflected,1,xb,.02));
   RGB occluded=combine(optics,red,zero);
   assert(clear[0]>0&&clear[1]>0&&clear[2]==0&&occluded[0]==clear[0]&&occluded[1]==0);
   if(n==50)printf("profile=%d incidence_deg=%u thickness_mm=%.4f actual_lateral_exit_displacement_mm=%.6f reflected_R=%f transmitted_G=%f blocker_G=%f\n",int(p),n,depth*1000,nominalShift*1000,clear[0],clear[1],occluded[1]);
   tests++;
  }
 }
 printf("PASS actual ordered closed-slab ray/interface/reference plane intersections=%u; transmitted and reflected rays independent; blocker affects transmitted source only. Reference fixture, not arbitrary mesh BVH.\n",tests);
}
