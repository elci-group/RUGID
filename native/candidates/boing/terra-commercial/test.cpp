#include <array>
#include <string>
#include <vector>
#include <cmath>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <cassert>
#include <zlib.h>
struct V{float x{},y{},z{};V operator+(V b)const{return{x+b.x,y+b.y,z+b.z};} V operator-(V b)const{return{x-b.x,y-b.y,z-b.z};}V operator*(float v)const{return{x*v,y*v,z*v};}V operator/(float q)const{return *this*(1/q);} V normal()const{float n=sqrtf(x*x+y*y+z*z);return n?*this/n:V{};}};
V cross(V a,V b){return{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
float clamp(float a){return std::clamp(a,0.f,1.f);}
struct Point{V p;float u,v;V col;};
struct Frame{enum{CAR_FIRST=100,CAR_LAMP=222}; std::vector<std::array<Point,3>> out;std::vector<int> tex;V camera(V v){return v;}void tri(Point a,Point b,Point c,int t,float){out.push_back({a,b,c});tex.push_back(t);}};
#include "/tmp/picc-cycle/adapters/lamps.hpp"
struct FleetDraw{static bool raw(const char*n,std::vector<unsigned char>&b){std::ifstream f(std::string("/tmp/picc-cycle/")+n,std::ios::binary);b.assign(std::istreambuf_iterator<char>(f),{});return bool(f)||!b.empty();}static unsigned u(const unsigned char*p){unsigned v;memcpy(&v,p,4);return v;}static bool inflateBlob(const std::vector<unsigned char>&b,size_t pos,unsigned len,unsigned crc,std::vector<unsigned char>&out){out.resize(len);uLongf n=len;return uncompress(out.data(),&n,b.data()+pos,b.size()-pos)==Z_OK&&n==len&&crc32(0,out.data(),n)==crc;}};

#ifdef OLD
#include "/tmp/terra-wheel-0400/fleetmesh-pinned.hpp"
#include "/tmp/terra-wheel-0400/fleet-data-candidate.hpp"
#else
#include "fleetmesh-candidate.hpp"
#include "fleet-data-candidate.hpp"
#endif
static double norm(V a){return std::sqrt(double(a.x)*a.x+double(a.y)*a.y+double(a.z)*a.z);}
static uint64_t checks=0;void chk(bool x){++checks;assert(x);}
uint64_t hash(uint64_t h,const void*p,size_t n){auto*q=(const unsigned char*)p;for(size_t i=0;i<n;i++){h^=q[i];h*=1099511628211ULL;}return h;}
int main(int argc,char**argv){
#ifdef OLD
 auto base=loadAll(false);
#else
 auto base=loadAll(false,false);
#endif
 if(argc>1){uint64_t hs=1469598103934665603ULL;for(auto&m:base){hs=hash(hs,m.name.data(),m.name.size());for(float d:{-0.3f,0.f,3.25f}){Frame fr;teef_lamps::Input ctl;ctl.reverse=true;ctl.signal=teef_lamps::Hazard;m.draw(fr,{12,3,5},.37f,d,ctl,{},0);for(size_t k=0;k<fr.out.size();k++){for(auto&p:fr.out[k]){hs=hash(hs,&p.p,sizeof(V));hs=hash(hs,&p.u,sizeof(float));hs=hash(hs,&p.v,sizeof(float));hs=hash(hs,&p.col,sizeof(V));}hs=hash(hs,&fr.tex[k],sizeof(int));}}}std::cout<<"legacy draw FNV "<<hs<<" models "<<base.size()<<"\n";return 0;}
#ifndef OLD
 auto prior=loadAll(true,false),newv=loadAll(true,true);chk(prior.size()==21&&newv.size()==21);
 int untouched=0;uint64_t unaffected=0;
 for(size_t n=0;n<newv.size();n++){
  auto&old=prior[n];auto&f=newv[n];chk(old.name==f.name);
  const auto*p=terra_commercial::find(f.name.c_str());
  if(!p){chk(old.faces.size()==f.faces.size());chk(!memcmp(old.faces.data(),f.faces.data(),old.faces.size()*68));chk(!memcmp(old.wh,f.wh,sizeof(f.wh)));chk(!memcmp(old.head,f.head,sizeof(f.head)));++untouched;unaffected+=f.faces.size();continue;}
  chk(f.faces.size()==old.faces.size());chk(!terra_commercial::apply(f));
  FleetMesh corrupt=old;corrupt.faces[0].r^=1;auto crc=crc32(0,(unsigned char*)corrupt.faces.data(),corrupt.faces.size()*68);chk(!terra_commercial::apply(corrupt));chk(crc32(0,(unsigned char*)corrupt.faces.data(),corrupt.faces.size()*68)==crc);
  unsigned counts[7]{},falseTag=0,missingTag=0,changedLamp=0;uint32_t cur=0;
  for(size_t i=0;i<f.faces.size();i++){
   auto a=f.faces[i],b=old.faces[i];chk(a.wheel<=6);counts[a.wheel]++;falseTag+=!a.wheel&&b.wheel;missingTag+=a.wheel&&!b.wheel;changedLamp+=(a.lamp!=b.lamp);
   a.wheel=b.wheel;a.lamp=b.lamp;if(p->turn)for(int j=0;j<3;j++){a.p[j][0]=-a.p[j][0];a.p[j][2]=-a.p[j][2];}chk(!memcmp(&a,&b,68));
  }
  for(int k=0;k<6;k++){chk(f.wh[k].count==(int)counts[k+1]);if(counts[k+1])chk(f.wh[k].rad>0);}
  Frame rest;teef_lamps::Input dark;dark.ignition=false;dark.dipped=false;f.draw(rest,{},0,0,dark,{},0);chk(rest.out.size()==f.faces.size());
  double resterr=0,maxerr=0,maxstationary=0,maxmotion=0;
  for(size_t i=0;i<f.faces.size();i++)for(int k=0;k<3;k++){auto a=rest.out[i][k];auto&v=f.faces[i].p[k];resterr=std::max(resterr,norm(a.p-V{v[0],v[1],v[2]}));chk(resterr<1e-6);chk(a.u==v[3]&&a.v==v[4]);}
  for(float d:{-.511f,.17f,.511f,1.9f,5.7f}){
   Frame m;f.draw(m,{},0,d,dark,{},0);
   for(size_t i=0;i<f.faces.size();i++)for(int k=0;k<3;k++){
    auto a=m.out[i][k].p,b=rest.out[i][k].p;auto t=f.faces[i].wheel;
    if(!t){auto e=norm(a-b);maxstationary=std::max(maxstationary,e);chk(e==0);}
    else{auto&j=f.wh[t-1];double e=std::abs(norm(a-j.c)-norm(b-j.c));maxerr=std::max(maxerr,e);chk(e<1e-6);chk(a.z==b.z);maxmotion=std::max(maxmotion,norm(a-b));}
   }
  }
  if(p->turn){
   chk(f.headCount[0]==456&&f.headCount[1]==456);chk(f.head[0].x>4&&f.head[1].x>4);chk(f.head[0].z>0&&f.head[1].z<0);
   for(int mode=0;mode<5;mode++){
    auto ctl=dark;ctl.ignition=true;ctl.dipped=mode==0;ctl.serviceBrake=mode==1?1:0;ctl.signal=mode==2?teef_lamps::Left:mode==3?teef_lamps::Right:teef_lamps::None;ctl.reverse=(mode==4);
    Frame fr;f.draw(fr,{},0,0,ctl,{},0);
    unsigned lit=0;for(size_t i=0;i<f.faces.size();i++){auto tag=f.faces[i].lamp;bool want=mode==0?(tag==2||tag==3):mode==1?(tag==4||tag==5):mode==2?tag==7:mode==3?tag==6:(tag==8||tag==9);chk((fr.tex[i]==Frame::CAR_LAMP)==want);lit+=want;}chk(lit>0);
   }
   std::cout<<"Truck head centres "<<f.head[0].x<<","<<f.head[0].z<<" "<<f.head[1].x<<","<<f.head[1].z<<"\n";
  }
  std::cout<<f.name<<" triangles="<<f.faces.size()<<" groups:";for(int k=0;k<7;k++)std::cout<<" "<<counts[k];std::cout<<" falsely_tagged="<<falseTag<<" missing_roll="<<missingTag<<" changed_lamp="<<changedLamp<<" rest_m="<<resterr<<" stationary_m="<<maxstationary<<" radius_error_m="<<maxerr<<" max_roll_m="<<maxmotion<<"\n";
 }
 std::cout<<"unaffected_models="<<untouched<<" unaffected_triangles="<<unaffected<<" checks="<<checks<<"\n";
#endif
}
