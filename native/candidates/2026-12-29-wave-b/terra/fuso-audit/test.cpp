#include "terra-dimension-gate.hpp"
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
using namespace terra_dimension;
int main(){
 using S=Status;
 uint64_t checks=0;auto chk=[&](bool b){++checks;assert(b);};
 Geometry src{10.272684574127197,4.252848267555237,5.6301,2.6166,2.2394};
 Geometry swb{6.99,2.755,3.995,1.665,1.505},lwb{7.73,2.755,4.55,1.655,1.495};
 auto ss=evaluate(src,swb,7/src[0],.02,true,false),ls=evaluate(src,lwb,7/src[0],.02,true,false);
 chk(ss.status==S::NoUniformSolution&&ls.status==S::NoUniformSolution);
 chk(std::abs(ss.minimum_max_error-.054429661811751906)<1e-12);
 chk(std::abs(ls.minimum_max_error-.12192773754731567)<1e-12);
 Geometry exact{};
 for(int i=0;i<5;++i)exact[i]=src[i]*.75;
 chk(evaluate(src,exact,.75,.02,true,true).status==S::NecessaryGeometryCompatible);
 chk(evaluate(src,exact,.75,.02,false,true).status==S::SourceOrVariantUnconfirmed);
 chk(evaluate(src,exact,.75,.02,true,false).status==S::SourceOrVariantUnconfirmed);
 chk(evaluate(src,exact,.68,.02,true,true).status==S::SelectedScaleIncompatible);
 chk(evaluate(src,exact,0,.02,true,true).status==S::InvalidInput);
 chk(evaluate(src,exact,NAN,.02,true,true).status==S::InvalidInput);
 chk(evaluate(src,exact,.75,-.01,true,true).status==S::InvalidInput);
 chk(evaluate(src,exact,.75,1,true,true).status==S::InvalidInput);
 for(int i=0;i<5;++i){Geometry x=exact;x[i]=NAN;chk(evaluate(src,x,.75,.02,true,true).status==S::InvalidInput);x=exact;x[i]=-1;chk(evaluate(src,x,.75,.02,true,true).status==S::InvalidInput);}
 uint64_t rng=0xa7f130a6ba755193ULL;auto rand=[&](){rng=rng*6364136223846793005ULL+1;return ((rng>>11)&((1ULL<<53)-1))*0x1p-53;};
 for(int trial=0;trial<40000;++trial){
   Geometry a,b;for(int i=0;i<5;++i){a[i]=.1+20*rand();b[i]=a[i]*(.3+2*rand());}
   double tol=.02+.48*rand(), scale=.1+2.4*rand();
   auto r=evaluate(a,b,scale,tol,true,true);
   double lo=0,hi=INFINITY,emin=0,esel=0;
   for(int i=0;i<5;++i){lo=std::max(lo,(b[i]*(1-tol))/a[i]);hi=std::min(hi,(b[i]*(1+tol))/a[i]);emin=std::max(emin,std::abs((a[i]*r.minimax-b[i])/b[i]));esel=std::max(esel,std::abs((a[i]*scale-b[i])/b[i]));}
   chk((hi>=lo)==r.any_uniform_fit);
   chk((esel<=tol)==r.selected_fit);
   chk(std::abs(emin-r.minimum_max_error)<1e-12);
   chk(std::abs(esel-r.selected_max_error)<1e-12);
   // Local perturbation of the analytic minimax cannot improve the worst error.
   for(double s:{r.minimax*.999,r.minimax*1.001}){double e=0;for(int i=0;i<5;++i)e=std::max(e,std::abs(a[i]*s/b[i]-1));chk(e>=emin-1e-12);}
 }
 std::printf("geometry gate checks=%llu; Fuso SWB minimax residual %.6f%%; LWB %.6f%%; both HOLD; fresh synthetic exact fit necessary-only\n",(unsigned long long)checks,100*ss.minimum_max_error,100*ls.minimum_max_error);
}
