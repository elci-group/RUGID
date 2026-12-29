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
struct Frame{enum{CAR_FIRST=100,CAR_LAMP=222}; std::vector<std::array<Point,3>> out;V camera(V v){return v;}void tri(Point a,Point b,Point c,int,float){out.push_back({a,b,c});}};
namespace teef_lamps{struct Input{};struct State{};enum Lens{Red=2,Amber=3};float output(Lens,int,Input,State,uint64_t){return 0;}}
struct FleetDraw{static bool raw(const char*n,std::vector<unsigned char>&b){std::ifstream f(std::string("/tmp/picc-cycle/")+n,std::ios::binary);b.assign(std::istreambuf_iterator<char>(f),{});return bool(f)||!b.empty();}static unsigned u(const unsigned char*p){unsigned v;memcpy(&v,p,4);return v;}static bool inflateBlob(const std::vector<unsigned char>&b,size_t pos,unsigned len,unsigned crc,std::vector<unsigned char>&out){out.resize(len);uLongf n=len;return uncompress(out.data(),&n,b.data()+pos,b.size()-pos)==Z_OK&&n==len&&crc32(0,out.data(),n)==crc;}};
#include "fleetmesh-pinned.hpp"
#include "fleet-data-candidate.hpp"
static double norm(V a){return std::sqrt(double(a.x)*a.x+double(a.y)*a.y+double(a.z)*a.z);}
static uint64_t checks=0;
void chk(bool x){++checks;assert(x);}
int main(){
 auto legacyFleet=loadAll(false),candidateFleet=loadAll(true);chk(legacyFleet.size()==candidateFleet.size());
 uint64_t unaffected=0;int unaffectedModels=0;
 for(size_t n=0;n<legacyFleet.size();n++) {
  auto&old=legacyFleet[n];auto&f=candidateFleet[n];chk(old.name==f.name);
  const auto*p=terra_axle::find(old.name.c_str());
  if(!p){chk(old.faces.size()==f.faces.size());chk(!memcmp(old.faces.data(),f.faces.data(),old.faces.size()*68));chk(!memcmp(old.wh,f.wh,sizeof(old.wh)));unaffected+=old.faces.size();++unaffectedModels;continue;}
  chk(!terra_axle::apply(f));FleetMesh x=old;x.faces[0].r^=1;chk(!terra_axle::apply(x));chk(x.faces[0].wheel==old.faces[0].wheel);
  std::array<int,3> counts{};int old_false=0;
  for(size_t i=0;i<f.faces.size();i++){
   auto a=f.faces[i],b=old.faces[i];chk(a.wheel<3);counts[a.wheel]++;old_false+=!a.wheel&&b.wheel;
   a.wheel=b.wheel;chk(!memcmp(&a,&b,68));
  }
  Frame rest,legacy; f.draw(rest,{0,0,0},0,0,{},{},0);old.draw(legacy,{0,0,0},0,0,{},{},0);
  chk(rest.out.size()==old.faces.size());chk(rest.out.size()==legacy.out.size());
  // Actual draw positions and source texture UVs at rest.
  for(size_t i=0;i<rest.out.size();i++)for(int k=0;k<3;k++){const auto a=rest.out[i][k],b=legacy.out[i][k];chk(norm(a.p-b.p)<2e-7);chk(a.u==b.u&&a.v==b.v);}
  double max_stationary=0,max_radius_error=0,max_old_wrong_move=0;
  for(float d:{-.31f,.11f,.32f,.89f,1.6f,3.2f}){
   Frame motion,before;f.draw(motion,{0,0,0},0,d,{},{},0);old.draw(before,{0,0,0},0,d,{},{},0);
   for(size_t i=0;i<rest.out.size();i++)for(int k=0;k<3;k++){
    auto a=motion.out[i][k].p,b=rest.out[i][k].p;auto tag=f.faces[i].wheel;
    if(!tag){double delta=norm(a-b);max_stationary=std::max(max_stationary,delta);chk(delta==0);
      if(old.faces[i].wheel)max_old_wrong_move=std::max(max_old_wrong_move,norm(before.out[i][k].p-b));}
    else{V c=f.wh[tag-1].c;double delta=std::abs(norm(a-c)-norm(b-c));max_radius_error=std::max(max_radius_error,delta);chk(delta<4e-7);chk(a.z==b.z);}
   }
  }
  std::cout<<p->name<<" triangles="<<f.faces.size()<<" stationary="<<counts[0]<<" axle1="<<counts[1]<<" axle2="<<counts[2]<<" false_previous_spin="<<old_false<<" max_old_wrong_move_m="<<max_old_wrong_move<<" fixed_stationary_m="<<max_stationary<<" radius_error_m="<<max_radius_error<<"\n";
 }
 std::cout<<"unaffected_models="<<unaffectedModels<<" unaffected_triangles="<<unaffected<<"\n";
 std::cout<<"checks="<<checks<<"\n";
}
