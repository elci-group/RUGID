#include "luminar-unified.hpp"
#include <cassert>
#include <chrono>
#include <iostream>
#include <iomanip>
using namespace luminar_unified;
int main(){
 constexpr int grid=32,sub=32;constexpr double D=2,L=8,dx=L/grid;std::vector<double> analytic((grid+1)*(grid+1));double expected=0;
 // Independently integrate normalized Lambertian point-source plane irradiance
 // E(x,y)=z²/(pi*(z²+x²+y²)²) over every cell, depositing bilinear node weights.
 for(int y=0;y<grid;y++)for(int x=0;x<grid;x++)for(int j=0;j<sub;j++)for(int i=0;i<sub;i++){
  double u=(i+.5)/sub,v=(j+.5)/sub,X=-L*.5+(x+u)*dx,Y=-L*.5+(y+v)*dx,r2=D*D+X*X+Y*Y;
  double q=D*D/(3.141592653589793*r2*r2)*dx*dx/(sub*sub);expected+=q;
  for(int b=0;b<2;b++)for(int a=0;a<2;a++)analytic[(y+b)*(grid+1)+x+a]+=q*(a?u:1-u)*(b?v:1-v);
 }
 Material white{{1,1,1},{},{},1,1.5},black{{},{},{},1,1.5};
 std::vector<Panel> p={{{-.01,-.01,0},{.02,0,0},{0,.02,0},white,0,8},{{-L*.5,-L*.5,D},{L,0,0},{0,L,0},black,0,grid}};
 std::vector<Beam> b={{{-.0005,-.0005,1},{.001,0,0},{0,.001,0},{0,0,-1},{1,1,1},32}};
 std::cout<<std::setprecision(12)<<"analytic_expected "<<expected<<"\n";double firstError=0,lastError=0;
 for(auto q: {std::pair<unsigned,unsigned>{32,4},{64,8},{128,16}}){
  b[0].samples=q.first;Config c;c.depth=1;c.diffuseSamples=q.second;c.maxRays=8000000;Field f;
  auto start=std::chrono::steady_clock::now();assert(f.bake(p,b,c,1));double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
  double actual=0,L1=0,L2=0;
  for(unsigned y=0;y<=grid;y++)for(unsigned x=0;x<=grid;x++){double a=f.flux(1,x,y,4,1).r,e=analytic[y*(grid+1)+x];actual+=a;L1+=std::abs(a-e);L2+=(a-e)*(a-e);}
  if(q.first==32)firstError=L1;if(q.first==128)lastError=L1;
  auto&l=f.responses(1)[0].ledger;assert(std::abs(l.escaped.r+l.absorbed.r+l.truncated.r-1)<1e-9);
  std::cout<<"primary "<<q.first<<" diffuse "<<q.second<<" rays "<<f.traceRays<<" received "<<actual<<" abs_total_error "<<std::abs(expected-actual)<<" spatial_L1 "<<L1<<" RMS "<<std::sqrt(L2/(grid+1)/(grid+1))<<" ms "<<ms<<" cache_bytes "<<f.coefficientBytes(1)<<"\n";
 }
 assert(lastError<firstError*.5);
}
