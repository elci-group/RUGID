#include "tyre-texmat.hpp"
#include "dense-reference.hpp"
#include <cassert>
#include <fstream>
#include <iterator>
#include <random>
#include <chrono>
#include <iostream>
#include <array>
struct Q {float u,v,f;};
int main(){
 sptyre::Atlas sparse;sptyre_dense::Atlas dense;
 assert(sparse.load("Sprinter-tyre-sparse.bin"));assert(dense.load("/tmp/sol-wave09-agent/Sprinter-tyre-texmat.bin"));
 std::ifstream f("Sprinter.meshz",std::ios::binary);std::vector<unsigned char> data((std::istreambuf_iterator<char>(f)),{}),raw(48004*68);
 uLongf n=raw.size();assert(uncompress(raw.data(),&n,data.data()+20,data.size()-20)==Z_OK&&n==raw.size());
 std::vector<std::array<float,15>> uv;
 for(unsigned i=0;i<48004;i++)if(raw[i*68]==80){std::array<float,15>v;memcpy(v.data(),raw.data()+i*68+8,60);float det=(v[8]-v[3])*(v[14]-v[4])-(v[13]-v[3])*(v[9]-v[4]);if(fabsf(det)>=1e-6f)uv.push_back(v);}
 std::mt19937 gen(20261230);std::vector<Q> q; q.reserve(200000);
 for(unsigned i=0;i<200000;i++){auto&v=uv[gen()%uv.size()];float a=float(gen()%65536)/65535.f,b=float(gen()%65536)/65535.f;if(a+b>1){a=1-a;b=1-b;}float c=1-a-b;q.push_back({a*v[3]+b*v[8]+c*v[13],a*v[4]+b*v[9]+c*v[14],exp2f(float(gen()%10241)/1024.f)});}
 auto measure=[&](bool sp){
  float total=0;auto start=std::chrono::steady_clock::now();
  for(auto p:q){float a[6];if(sp)assert(sparse.sample(p.u,p.v,p.f,a));else dense.sample(p.u,p.v,p.f,a);total+=a[0]+a[1]+a[2]+a[3]+a[4]+a[5];}
  auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();return std::pair<double,float>{ms,total};
 };
 for(int i=0;i<7;i++){auto a=measure(i%2),b=measure(!(i%2));assert(a.second==b.second);std::cout<<i<<' '<<(i%2?b.first:a.first)<<' '<<(i%2?a.first:b.first)<<' '<<a.second<<"\n";}
}
