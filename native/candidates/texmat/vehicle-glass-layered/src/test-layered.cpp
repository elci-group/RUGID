#include "layered-vehicle-texmat.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <cmath>
using namespace vehicle_texmat;
int main(){
 unsigned checks=0;auto invalid=solve(Stack{},.5);assert(invalid.A[0]==1&&invalid.T[0]==0&&invalid.R[0]==0);auto bad=stack(Profile::BusSafety);bad.plies[1].ior=0;invalid=solve(bad,.5);assert(invalid.A[1]==1&&invalid.T[1]==0);
 for(auto p:{Profile::Laminated,Profile::Tempered,Profile::Privacy,Profile::Polycarbonate,Profile::BusSafety,Profile::RailSafety,Profile::TaxiMPV,Profile::Commercial,Profile::CableSafety,Profile::Classic}){
  auto a=stack(p);auto normal=solve(a,1),grazing=solve(a,.20);assert(normal.layers==a.n&&normal.interfaces==a.n+1);
  for(unsigned i=0;i<=1000;i++){
   double c=(i+.001)/1000.001;auto x=solve(a,c);
   for(int k=0;k<3;k++){assert(std::abs(x.R[k]+x.T[k]+x.A[k]-1)<1e-12&&x.R[k]>=0&&x.T[k]>=0&&x.A[k]>=0);checks++;}
  }
  assert(grazing.R[1]>normal.R[1]&&grazing.T[1]<normal.T[1]);
  printf("profile=%d layers=%u interfaces=%u normal_R=%f %f %f normal_T=%f %f %f angle78_R=%f angle78_T=%f\n",int(p),a.n,a.n+1,normal.R[0],normal.R[1],normal.R[2],normal.T[0],normal.T[1],normal.T[2],grazing.R[1],grazing.T[1]);
 }
 auto l=stack(Profile::Laminated);auto n=solve(l,.7);l.plies[1].extinction[0]*=3;auto changed=solve(l,.7);assert(changed.T[0]<n.T[0]&&std::abs(changed.T[1]-n.T[1])<1e-14);
 auto p=stack(Profile::Privacy);auto x=solve(p,.4);std::swap(p.plies[0],p.plies[1]);auto y=solve(p,.4);assert(std::abs(x.R[1]-y.R[1])>1e-6&&std::abs(x.T[1]-y.T[1])<1e-12);
 auto Q=solve(stack(Profile::Laminated),.6);
 auto base=combine(Q,{0,0,0},{0,1,0}),reflect=combine(Q,{1,0,0},{0,1,0}),blocked=combine(Q,{1,0,0},{0,0,0});
 assert(base[1]>0&&base[0]==0&&reflect[0]>0&&reflect[1]==base[1]&&blocked[1]==0&&blocked[0]==reflect[0]);
 printf("independent energy checks=%u changed interlayer Tred %f->%f reversed film Rgreen %f->%f Tgreen %f=%f\n",checks,n.T[0],changed.T[0],x.R[1],y.R[1],x.T[1],y.T[1]);
 printf("colour-source control transmitted green=%f reflected red=%f blocked green=%f\n",base[1],reflect[0],blocked[1]);
}
