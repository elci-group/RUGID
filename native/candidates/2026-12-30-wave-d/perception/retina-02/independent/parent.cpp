#include "mesh-retina.hpp"
#include <cstdio>
#include <random>
#include <cassert>
using namespace meshret;
double independent(const Triangle&t,Vec o,Vec d){auto e1=t.b-t.a,e2=t.c-t.a,p=retina::cross(d,e2);double det=e1.dot(p);if(fabs(det)<1e-15)return 1e100;auto s=o-t.a;double u=s.dot(p)/det;if(u<0||u>1)return 1e100;auto q=retina::cross(s,e1);double v=d.dot(q)/det,z=e2.dot(q)/det;if(v<0||u+v>1||z<retina::nearClip||z>retina::maxRange)return 1e100;return z;}
int main(int argc,char**argv){assert(argc==2);auto a=readShelters(argv[1],Import::Conservative);std::mt19937_64 rng(554719);std::uniform_real_distribution<double> u(0,1);size_t tested=0,hits=0;double err=0;for(int i=0;i<5;i++){auto m=std::make_shared<const Mesh>(a[i].triangles);Snapshot snap(i+1,{{m,{}}});for(int j=0;j<620;j++){
double angle=6.28318530718*u(rng),r=2.5+3*u(rng);Vec o{r*cos(angle),.15+4*u(rng),r*sin(angle)},p{-2+4*u(rng),.1+3.4*u(rng),-1+2*u(rng)},d=(p-o).unit();Count c;auto b=snap.nearest(o,d,c,i+1);
double z=1e100;uint32_t id=0;for(auto t:a[i].triangles){double dist=independent(t,o,d);if(dist<z){z=dist;id=t.primitive;}}
assert(bool(id)==bool(b.primitive));if(id){assert(fabs(b.distance-z)<2e-8);err=std::max(err,fabs(b.distance-z));hits++;}tested++;
}}printf("independent_moller_trumbore_rays=%zu hits=%zu max_depth_error_m=%.12g\n",tested,hits,err);}
