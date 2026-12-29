#include "boing.h"
#include <cassert>
#include <cstring>
#include <cmath>
#include <iostream>
#include <iomanip>
int main(){
 Setup p{};assert(boing_preset(TRACK,&p));State a{},b{},c{};Input u{};for(double&h:u.health)h=1;
 Output ao{},bo{},co{};unsigned count=0;const double dt=1./240.;
 for(int i=0;i<2400;i++){u.ax=std::sin(i*.01)*3;u.ay=std::cos(i*.01)*4;u.road[0]=std::sin(i*.03)*.005;
  assert(boing_step(&p,&a,&u,&u,dt,&ao));assert(boing_step_aero(&p,&b,&u,&u,dt,&bo,0,0,0,0));
  assert(!std::memcmp(&a,&b,sizeof a));assert(!std::memcmp(&ao,&bo,sizeof ao));count+=4;
 }
 Input flat{};for(double&h:flat.health)h=1;
 for(int i=0;i<2400;i++){assert(boing_step_aero(&p,&c,&flat,&flat,dt,&co,2500,4000,2500,4000));count++;}
 const double g=9.80665;double fMass=p.mass*p.rear/(p.front+p.rear)+p.wheel[0].mass+p.wheel[1].mass;
 double rMass=p.mass*p.front/(p.front+p.rear)+p.wheel[2].mass+p.wheel[3].mass;
 assert(std::abs(co.normal[0]+co.normal[1]-(fMass*g+2500))<.0001);
 assert(std::abs(co.normal[2]+co.normal[3]-(rMass*g+4000))<.0001);
 assert(c.q[0]<0);count+=3;
 auto prev=c;auto prevout=co;assert(!boing_step_aero(&p,&c,&flat,&flat,dt,&co,-1,0,0,0));
 assert(!std::memcmp(&c,&prev,sizeof c));assert(!std::memcmp(&co,&prevout,sizeof co));count+=3;
 std::cout<<std::setprecision(12)<<"aero_equilibrium frontN "<<co.normal[0]+co.normal[1]<<" rearN "<<co.normal[2]+co.normal[3]<<" heave_m "<<c.q[0]<<"\nPASS "<<count<<" checks including legacy exact and static pure load equilibrium\n";
}
