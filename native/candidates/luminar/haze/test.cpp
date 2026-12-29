#include "haze.hpp"
#include <cassert>
#include <iostream>
#include <iomanip>
#include <random>
#include <cstring>
#include <chrono>
using namespace haze;
uint64_t checks=0;
void check(bool ok){if(!ok){std::cerr<<"FAIL check "<<checks<<"\n";std::abort();}checks++;}
int main(){
 std::mt19937 r(2026);std::uniform_real_distribution<double> U(0.,1.);double maxT=0,maxL=0,maxEnergy=0;
 for(int i=0;i<20000;i++){
  const double e=std::pow(10.,-5+4*U(r)),dist=.1+1000*U(r),albedo=U(r);
  Coeff c{{float(e),float(e),float(e)},{float(e*albedo),float(e*albedo),float(e*albedo)}};
  Sample s=step({},c,dist),a{};for(int j=0;j<20;j++)a=step(a,c,dist/20);
  double t=std::exp(-double(c.ext[0])*dist),ls=double(c.inScatter[0])/c.ext[0]*(1-t);
  for(int k=0;k<3;k++){
   maxT=std::max(maxT,std::abs(s.T[k]-t));maxL=std::max(maxL,std::abs(s.L[k]-ls));maxEnergy=std::max(maxEnergy,std::abs(s.T[k]+s.L[k]-(t+ls)));
   check(std::abs(s.T[k]-t)<1e-6&&std::abs(s.L[k]-ls)<1e-6&&s.T[k]+s.L[k]<=1.000001);
   check(std::abs(a.T[k]-s.T[k])<2e-6&&std::abs(a.L[k]-s.L[k])<2e-6);
  }
 }
 for(double V:{50.,250.,1000.,10000.}){double e=betaFromVisibility(V);check(std::abs(std::exp(-e*V)-.05)<1e-12);}
 // Numerical integral over directions is 4pi for HG normalized to unit isotropic.
 double maxPhase=0;for(double g:{0.,.35,.65,.81}){double sum=0;for(int i=0;i<100000;i++)sum+=phase(g,-1+(i+.5)*2/100000.);double avg=sum/100000.;maxPhase=std::max(maxPhase,std::abs(avg-1));check(std::abs(avg-1)<1e-5);}
 Weather w;w.enabled=true;w.noiseStrength=0;w.visibilityM=1000;w.fogStrength=1;w.fogScaleM=20;Light light;light.directional={0,0,0};light.ambient={1,1,1};
 check(field(w,light,{},Vec{0,0,0},{0,0,1}).ext[1]>field(w,light,{},Vec{0,40,0},{0,0,1}).ext[1]*7);
 auto pristine=field(w,light,{},Vec{0,0,0},{0,0,1});w.pm25=200;w.humidity=.4;auto dry=field(w,light,{},Vec{0,0,0},{0,0,1});w.humidity=.95;auto humid=field(w,light,{},Vec{0,0,0},{0,0,1});
 check(humid.ext[1]>dry.ext[1]&&dry.ext[1]>pristine.ext[1]);
 w.visibilityM=1e6;w.fogStrength=0;w.pm25=0;w.noiseStrength=.5;w.wind={4,0,1};
 Vec x{100,10,30};auto f0=field(w,light,{},x,{0,0,1});w.time=12;auto f1=field(w,light,{},x+w.wind*12,{0,0,1});check(f0.ext==f1.ext);check(f0.inScatter==f1.inScatter);
 w.time=0;w.plumes.push_back({{0,3,0},{12,6,12},{0,0,0},0,100,.05f});auto smoke=field(w,light,{},Vec{0,3,0},{0,0,1});auto clean=field(w,light,{},Vec{50,3,0},{0,0,1});check(smoke.ext[0]>clean.ext[0]*1000);check(smoke.inScatter[0]/smoke.ext[0]<.6);
 w.time=100;auto expired=field(w,light,{},Vec{400,3,100},{0,0,1});check(expired.ext[0]<1e-5);w.plumes.clear();
 w.cloudBaseM=200;w.cloudDepthM=200;w.cloudCover=1;w.cloudExtinction=.03;auto below=field(w,light,{},Vec{0,5,0},{0,0,1});auto within=field(w,light,{},Vec{0,300,0},{0,0,1});check(within.ext[0]>below.ext[0]*1000);
 w.cloudCover=0;w.time=0;w.noiseStrength=0;w.visibilityM=100;w.fogStrength=1;
 Camera cam{{0,0,0},{0,0,1},{1,0,0},{0,1,0},1920,1080,960,540,1200};Config cfg;
 Volume vol;check(vol.build(cam,w,light,{},cfg));check(vol.stats.bytes<=cfg.maxBytes);double prev=1;double fogError=0;
 for(int i=1;i<=100;i++){auto s=vol.lookup(960,540,float(i));double exact=std::exp(-betaFromVisibility(100)*i);fogError=std::max(fogError,std::abs(s.T[1]-exact));check(s.T[1]<=prev+1e-7);prev=s.T[1];}
 check(fogError<.004);
 auto near=vol.lookup(960,540,5),far=vol.lookup(960,540,100);check(near.T[1]>.85&&far.T[1]<.06);
 std::vector<uint32_t> img(size_t(cam.width)*cam.height,0xff113355),orig=img;
 std::vector<float> depth(img.size(),1.f/100);depth[0]=0;depth[1]=std::numeric_limits<float>::quiet_NaN();depth[2]=1.f/2;
 auto a=std::chrono::steady_clock::now();check(vol.apply(img.data(),depth.data(),img.size()));auto b=std::chrono::steady_clock::now();auto stats=vol.stats;check(stats.changed>img.size()/2&&stats.skyPixels==1&&stats.invalidDepth==1&&img[1]==orig[1]);auto rep=orig;check(vol.apply(rep.data(),depth.data(),rep.size()));check(img==rep);
 check(!vol.apply(img.data(),depth.data(),img.size()-1));
 w.enabled=false;check(vol.build(cam,w,light,{},cfg));check(vol.apply(orig.data(),depth.data(),orig.size()));check(orig==std::vector<uint32_t>(orig.size(),0xff113355));check(vol.stats.bytes==0);
 w.enabled=true;w.humidity=std::numeric_limits<float>::quiet_NaN();check(!vol.build(cam,w,light,{},cfg));auto unchanged=img;check(vol.apply(img.data(),depth.data(),img.size())&&img==unchanged);
 w.humidity=.5;cfg.maxBytes=200;check(!vol.build(cam,w,light,{},cfg));
 std::cout<<std::setprecision(9)<<"checks="<<checks<<" max_T_error="<<maxT<<" max_L_error="<<maxL<<" max_energy_error="<<maxEnergy<<" phase_integral_error="<<maxPhase<<" froxel_fog_max_abs_error="<<fogError<<" 1080p_bytes="<<stats.bytes<<" grid="<<stats.nx<<"x"<<stats.ny<<"x"<<stats.nz<<" evaluations="<<stats.evaluations<<" apply_ms="<<std::chrono::duration<double,std::milli>(b-a).count()<<" exact_repeat=1 disabled_exact=1\n";
}
