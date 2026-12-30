#include "tyre-texmat.hpp"
#include "dense-reference.hpp"
#include <cassert>
#include <array>
#include <fstream>
#include <iterator>
#include <iostream>
#include <random>
#include <limits>
int main(){
 sptyre::Atlas sparse;sptyre_dense::Atlas dense;
 assert(sparse.load("Sprinter-tyre-sparse.bin"));assert(dense.load("/tmp/sol-wave09-agent/Sprinter-tyre-texmat.bin"));
 std::ifstream f("Sprinter.meshz",std::ios::binary);
 std::vector<unsigned char> file((std::istreambuf_iterator<char>(f)),{}), raw(48004*68);
 uLongf n=raw.size();assert(uncompress(raw.data(),&n,file.data()+20,file.size()-20)==Z_OK&&n==raw.size());
 unsigned face=0;uint64_t tests=0;
 for(unsigned i=0;i<48004;i++){
  auto p=raw.data()+68*i;if(p[0]!=80)continue;assert(p[4]>=1&&p[4]<=4&&!p[5]&&!p[6]&&!p[7]);
  float v[15];memcpy(v,p+8,sizeof(v));float det=(v[8]-v[3])*(v[14]-v[4])-(v[13]-v[3])*(v[9]-v[4]);if(fabsf(det)<1e-6f)continue;face++;
  for(int a=0;a<=12;a++)for(int b=0;b<=12-a;b++){
   float x=a/12.f,y=b/12.f,z=1-x-y;
   float u=v[3]*x+v[8]*y+v[13]*z,V=v[4]*x+v[9]*y+v[14]*z;
   for(int t=0;t<=20;t++){
    float foot=exp2f(t*.5f);float aa[6],bb[6];dense.sample(u,V,foot,aa);assert(sparse.sample(u,V,foot,bb));assert(memcmp(aa,bb,sizeof aa)==0);tests++;
   }
  }
 }
 assert(face==1061);
 float v[6]={1,2,3,4,5,6},sentinel[6];memcpy(sentinel,v,sizeof v);
 assert(!sparse.sample(.92f,.88f,1.f,v)&&memcmp(v,sentinel,sizeof v)==0);
 assert(!sparse.sample(std::numeric_limits<float>::infinity(),0,1,v)&&memcmp(v,sentinel,sizeof v)==0);
 assert(!sparse.sample(.2f,.2f,std::numeric_limits<float>::quiet_NaN(),v));
 std::cout<<"faces="<<face<<" exact_float6_samples="<<tests<<" compared_channel_floats="<<tests*6<<" dense_capacity="<<dense.raw.capacity()<<" sparse_capacity="<<sparse.residentBytes()<<" absent_nonfinite_fail_closed=3\n";
}
