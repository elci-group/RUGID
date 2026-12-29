#include "luminar-unified.hpp"
#include "glass-dimensions.hpp"
#include <cassert>
#include <iostream>
#include <iomanip>
using namespace luminar_unified;
int main(){
 Material glass{{.007,.008,.009},{.043,.043,.043},{.936,.942,.940},.08,1.52};
 Material opaque{{.30,.30,.30},{.045,.045,.045},{0,0,0},.35,1.45};
 assert(glass.sane()&&opaque.sane());unsigned checks=0,rays=0;double res=0,normalT=0,grazingT=0,maxExitError=0;
 auto check=[&](bool n){assert(n);++checks;};
 auto energy=[&](const Collision& c){for(int j=0;j<3;j++){double d=c.diffuse[j]+c.specular[j]+c.transmitted[j]+c.absorbed[j]-c.incident[j];res=std::max(res,std::abs(d));check(std::abs(d)<1e-12);check(c.absorbed[j]>=-1e-12);}};
 for(auto &p:panes){
  double t=p[0],w=p[1],h=p[2];check(t==.008);check(w>.2&&h>.2);
  std::vector<Panel> slab{
   {{-w/2,h/2,0},{w,0,0},{0,-h,0},glass,1,4},
   {{-w/2,-h/2,t},{w,0,0},{0,h,0},glass,1,4},
   {{-w/2,-h/2,0},{0,0,t},{0,h,0},glass,1,4},
   {{w/2,-h/2,0},{0,h,0},{0,0,t},glass,1,4},
   {{-w/2,-h/2,0},{w,0,0},{0,0,t},glass,1,4},
   {{-w/2,h/2,0},{0,0,t},{w,0,0},glass,1,4}};
  for(auto& f:slab)check(f.sane());
  for(double deg:{0.,15.,30.,45.,60.}){
   double a=deg*3.141592653589793/180;Dir d{std::sin(a),0,std::cos(a)},start{-.03*std::tan(a),0,-.03};
   Hit entry;check(intersect(slab,start,d,entry));check(entry.panel==0);
   Collision c;check(collide(glass,{1,.9,.8},d,slab[entry.panel].normal(),false,c));energy(c);check(!c.totalInternal&&c.transmitted.r>0);
   Dir q=start+d*entry.t;Dir in=c.refracted;Hit exit;check(intersect(slab,q+in*1e-6,in,exit));check(exit.panel==1);
   Collision e;check(collide(glass,c.transmitted,in,slab[exit.panel].normal(),true,e));energy(e);check(!e.totalInternal);
   const double error=len(e.refracted-d);maxExitError=std::max(maxExitError,error);check(error<1e-12);
   if(deg==0)normalT=e.transmitted.r;if(deg==60)grazingT=e.transmitted.r;
   ++rays;
   Collision oc;check(collide(opaque,{1,.9,.8},d,slab[0].normal(),false,oc));energy(oc);check(oc.transmitted.peak()==0);
  }
  const double a=50.*3.141592653589793/180;Collision tir;check(collide(glass,{1,1,1},{std::sin(a),0,std::cos(a)},{0,0,1},true,tir));energy(tir);check(tir.totalInternal&&tir.transmitted.peak()==0);
 }
 std::cout<<std::setprecision(12)<<"native DLT pane count "<<sizeof(panes)/sizeof(panes[0])<<" double-boundary rays "<<rays<<" checks "<<checks<<" max_energy_residual "<<res<<" max_exit_direction_error "<<maxExitError<<" normal_red_transmission "<<normalT<<" 60deg_red_transmission "<<grazingT<<" opaque zero and total internal reflection passed\n";
}
