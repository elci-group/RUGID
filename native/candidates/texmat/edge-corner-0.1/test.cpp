#include "fixture.hpp"
#include <cassert>
#include <cstdio>
using namespace texmat_edges;
int main(){
 Box b{{.125,.0325,-.1},{.1075,.0325,.051},brick,1,33,2};
 auto a=prism(b,false),z=prism(b,true);auto q=validate(z);assert(q.manifold&&q.badNormals==0&&q.volume>0&&a.v.size()==z.v.size()&&a.f.size()==z.f.size());
 for(unsigned j=0;j<a.f.size();j++)assert(a.f[j].i==z.f[j].i&&a.f[j].uv==z.f[j].uv);
 for(auto&v:z.v){P rest=v.rest-b.p;int axes=0;for(int j=0;j<3;j++)axes+=b.h[j]-fabs(rest[j])<b.desc.maxRadius-1e-12;if(axes<2)assert((v.rest-v.p).length()<1e-12);}
 double edgeLo=1,edgeHi=0;unsigned geomEdge=0;for(auto&v:z.v){P rest=v.rest-b.p;if(fabs(rest.y-b.h.y)<1e-10&&fabs(rest.z-b.h.z)<1e-10&&fabs(rest.x)<b.h.x-.015){double disp=(v.rest-v.p).length();edgeLo=std::min(edgeLo,disp);edgeHi=std::max(edgeHi,disp);geomEdge++;}}
 assert(geomEdge>=12&&edgeHi-edgeLo>.0002);for(auto&f:z.f){double d=(f.uv[1][0]-f.uv[0][0])*(f.uv[2][1]-f.uv[0][1])-(f.uv[1][1]-f.uv[0][1])*(f.uv[2][0]-f.uv[0][0]);assert(fabs(d)>1e-12);}
 printf("GEOMETRY_EDGE actual rest vertices=%u shiftedMM=%.6f..%.6f metricUV=nondegenerate\n",geomEdge,edgeLo*1000,edgeHi*1000);
 printf("SINGLE brick vertices=%zu tris=%zu manifold=%d volume=%.12f minArea=%.12g maxShiftMM=%.6f unchanged=%u\n",z.v.size(),z.f.size(),q.manifold,q.volume,q.minArea,q.maxShift*1000,q.unchanged);
 double lo=1,hi=0,ls=1,hs=0,mean=0,sq=0,maxReverse=0;unsigned chips=0;
 auto k=key({0,0,0},{.215,0,0},Material::Brick,445,7),rev=key({.215,0,0},{0,0,0},Material::Brick,445,7),sk=key({0,0,0},{.215,0,0},Material::Steel,445,7);
 for(int i=0;i<=512;i++){double t=.215*i/512;auto f=sample(brick,k,t),g=sample(brick,rev,.215-t),h=sample(steel,sk,t);assert(f.id==g.id);maxReverse=std::max(maxReverse,fabs(f.radius-g.radius));lo=std::min(lo,f.radius);hi=std::max(hi,f.radius);mean+=f.radius;sq+=f.radius*f.radius;chips+=f.chip>0;ls=std::min(ls,h.radius);hs=std::max(hs,h.radius);}
 assert(maxReverse<1e-13&&hi-lo>.001&&hs-ls==0&&chips>0);
 printf("EDGE canonicalID=%llu reverseMax=%.12g 513samples brickRadiusMM=%.6f..%.6f stdevMM=%.6f localChipSamples=%u steelRadiusMM=%.6f..%.6f\n",(unsigned long long)edgeID(k),maxReverse,lo*1000,hi*1000,sqrt(sq/513-(mean/513)*(mean/513))*1000,chips,ls*1000,hs*1000);
 for(int material=0;material<2;material++)for(bool bevel:{false,true}){
  auto m=material?metal(bevel):brickWall(bevel);auto qa=validate(m);assert(qa.manifold&&qa.volume>0&&!qa.badNormals);
  RayTree rays(m);Light light{{-.36,.42,.37},.92};unsigned direct=0,blocked=0,back=0,secondary=0;double maxEnergy=0,maxBlockedDirect=0,minReflect=1,maxReflect=0;
  for(unsigned i=0;i<m.f.size();i++){auto e=evaluate(rays,centre(m,i),normal(m,i),i,light);assert(e.direct>=0&&e.reflect>=0&&e.direct+e.reflect<=1+1e-12);maxEnergy=std::max(maxEnergy,e.direct+e.reflect);if(e.back){back++;assert(e.direct==0);}if(e.blocked){blocked++;maxBlockedDirect=std::max(maxBlockedDirect,e.direct);assert(e.direct==0);}direct+=e.direct>0;if(e.reflect>0){secondary++;minReflect=std::min(minReflect,e.reflect);maxReflect=std::max(maxReflect,e.reflect);}}
  assert(back>0&&direct>0&&secondary>0);
  printf("COUPON material=%d bevel=%d vertices=%zu tris=%zu manifold=%d volume=%.12f minArea=%.12g shiftMM=%.6f unchanged=%u lit=%u back=%u blocked=%u directLeak=%.9f reflected=%u reflectedRange=%.6f..%.6f maxEnergy=%.6f\n",material,bevel,m.v.size(),m.f.size(),qa.manifold,qa.volume,qa.minArea,qa.maxShift*1000,qa.unchanged,direct,back,blocked,maxBlockedDirect,secondary,minReflect,maxReflect,maxEnergy);
 }
 // Explicit receiver/obstacle two closed meshes; point faces light but geometry blocks it.
 Mesh scene;append(scene,prism({{0,0,0},{.1,.01,.1},steel,1,1,0},false));append(scene,prism({{0,.15,0},{.10,.02,.10},brick,2,2,0},false));RayTree tr(scene);bool blocked=false;
 double direct=directAt(tr,{0,.01,0},{0,1,0},~0u,{{0,.40,0},1},blocked);assert(blocked&&direct==0);
 printf("OCCLUSION test_receiver_faces_lamp=1 opaque_closed_blocker=1 direct=%.9f\n",direct);
}
