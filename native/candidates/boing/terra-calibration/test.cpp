#include "terra.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
using namespace terra;
using namespace terra_boing;
static int checks=0;
static void check(bool p){++checks;if(!p)throw std::runtime_error("failed check");}
static bool close(double a,double b,double eps=1e-8){return std::abs(a-b)<eps;}
int main(){
 Setup s{};check(boing_preset(SPORT,&s));s.mass=1205.-4*34.;s.front=2.495*.46;s.rear=2.495*.54;s.track[0]=s.track[1]=1.4885064363479614;s.height=.48;s.pitch_inertia=s.mass*.21*2.495*2.495;s.roll_inertia=s.mass*.18*s.track[0]*s.track[0];for(auto&w:s.wheel)w.mass=34.;
 // Actual donor right seat cushion bounds x[-.017,.376], y[-.581,-.180], z[.394,.549], estimated seated COM 0.25m above cushion center. Base CG x=.1 is a prior nominal, not OEM.
 const double seatX=.1795-.0998,seatLeft=-.3805,seatHeight=.7215;
 auto base=load(s,{0,0,0,.48}),right=load(s,{75,seatX,seatLeft,seatHeight}),left=load(s,{75,seatX,-seatLeft,seatHeight});check(close(right.totalKg,1280));check(close(base.totalKg,1205));check(right.lateralCG<0);check(right.setup.front<s.front);
 double sum=0.;for(double n:right.wheelNormalN)sum+=n;check(close(sum,right.totalKg*g,1e-6));check(close(right.wheelNormalN[0],left.wheelNormalN[1]));check(close(right.wheelNormalN[2],left.wheelNormalN[3]));check(right.wheelNormalN[1]>right.wheelNormalN[0]);check(right.wheelNormalN[3]>right.wheelNormalN[2]);
 Input in{};for(double &h:in.health)h=1.;
 State A{},B{},R{},L{};Output a{},b{},r{},l{};
 for(int i=0;i<2400;i++){check(boing_step(&s,&A,&in,&in,1./240,&a));check(boing_step_loaded(&base,&B,&in,&in,1./240,&b));check(!std::memcmp(&A,&B,sizeof A));check(!std::memcmp(&a,&b,sizeof a));check(boing_step_loaded(&right,&R,&in,&in,1./240,&r));check(boing_step_loaded(&left,&L,&in,&in,1./240,&l));for(int k=0;k<4;k++){check(close(r.normal[k],right.wheelNormalN[k],1e-5));check(close(r.normal[k],l.normal[k^1],1e-5));}}
 printf("MINI DIN mass %.1f kg, driver-loaded %.1f kg, CG shifts x %.6f m lateral %.6f m, sprung height %.5f m\n",base.totalKg,right.totalKg,right.longitudinalCG_shift,right.lateralCG,right.setup.height);
 printf("static loads (FL FR RL RR): unloaded %.3f %.3f %.3f %.3f; +75kg %.3f %.3f %.3f %.3f N\n",a.normal[0],a.normal[1],a.normal[2],a.normal[3],r.normal[0],r.normal[1],r.normal[2],r.normal[3]);
 Input brake=in;brake.ax=-.5*g;for(int i=0;i<2400;i++){check(boing_step_loaded(&right,&R,&brake,&brake,1./240,&r));}
 check(r.normal[0]+r.normal[1]>right.wheelNormalN[0]+right.wheelNormalN[1]);
 printf("braking transfer -.5g, FL FR RL RR %.3f %.3f %.3f %.3f N\n",r.normal[0],r.normal[1],r.normal[2],r.normal[3]);
 const double driven=(right.wheelNormalN[0]+right.wheelNormalN[1])/(right.totalKg*g);
 Drive dry{280.,131000.,3.923*3.588,.88,.30182161927223206,.64,.012,.88,driven};
 auto d=envelope(right,dry,27.7777778);auto wet=dry;wet.mu=.55;auto w=envelope(right,wet,27.7777778);check(d.brakeMps2>w.brakeMps2);check(d.stopDistanceM<w.stopDistanceM);
 printf("illustrative 100km/h friction-limited braking (no reaction, no ABS qualification): dry %.3f wet %.3f m\n",d.stopDistanceM,w.stopDistanceM);
 double mass=(right.wheelNormalN[1]/g)-right.setup.wheel[1].mass,k=wheelRate(mass,1.55),c=damping(mass,k,.30);check(k>0&&c>0);printf("FR scenario wheel rate %.1f N/m damping %.1f N*s/m; not measured OEM\n",k,c);
 auto old=R;auto good=r;auto bad=right;bad.lateralCG=1e10;check(!boing_step_loaded(&bad,&R,&in,&in,1./240,&r));check(!std::memcmp(&R,&old,sizeof R));check(!std::memcmp(&r,&good,sizeof r));printf("PASS %d checks\n",checks);
}
