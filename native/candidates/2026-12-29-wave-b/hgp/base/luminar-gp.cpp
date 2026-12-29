#include "luminar-dlt.hpp"
#include <zlib.h>
#include <cassert>
#include <iostream>
#include <fstream>
#include <map>
#include <tuple>
#include <numeric>
#include <iomanip>
using namespace luminar_dlt;
struct Vtx{float x,y,z;unsigned char r,g,b,role;};static_assert(sizeof(Vtx)==16);
struct Tri{Dir a,b,c,lo,hi,center;};
Dir cross(Dir a,Dir b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
double axis(Dir d,int k){return k==0?d.x:k==1?d.y:d.z;}
Dir mn(Dir a,Dir b){return {std::min(a.x,b.x),std::min(a.y,b.y),std::min(a.z,b.z)};}
Dir mx(Dir a,Dir b){return {std::max(a.x,b.x),std::max(a.y,b.y),std::max(a.z,b.z)};}
Dir D(Vtx a){return {a.x,a.y,a.z};}
struct Node{Dir lo,hi;int start,end,l=-1,r=-1;};
struct BVH{
 std::vector<Tri> t;std::vector<int> order;std::vector<Node> nodes;
 int build(int a,int b){Node x{t[order[a]].lo,t[order[a]].hi,a,b};for(int k=a+1;k<b;k++){x.lo=mn(x.lo,t[order[k]].lo);x.hi=mx(x.hi,t[order[k]].hi);}int i=nodes.size();nodes.push_back(x);
 if(b-a<=8)return i;Dir s=x.hi-x.lo;int ax=s.x>s.y?(s.x>s.z?0:2):(s.y>s.z?1:2);int m=(a+b)/2;std::nth_element(order.begin()+a,order.begin()+m,order.begin()+b,[&](int x,int y){return axis(t[x].center,ax)<axis(t[y].center,ax);});int l=build(a,m),r=build(m,b);nodes[i].l=l;nodes[i].r=r;return i;}
 bool hit(int idx,Dir a,Dir d,double low,double high)const{const auto &n=nodes[idx];double l=low,h=high;for(int k=0;k<3;k++){double x=axis(a,k),v=axis(d,k),s=axis(n.lo,k),e=axis(n.hi,k);if(std::abs(v)<1e-10){if(x<s||x>e)return false;continue;}double q=(s-x)/v,p=(e-x)/v;if(q>p)std::swap(q,p);l=std::max(l,q);h=std::min(h,p);if(l>h)return false;}if(n.l>=0)return hit(n.l,a,d,low,high)||hit(n.r,a,d,low,high);
 for(int i=n.start;i<n.end;i++){auto &q=t[order[i]];Dir e1=q.b-q.a,e2=q.c-q.a,p=cross(d,e2);double det=e1.dot(p);if(std::abs(det)<1e-10)continue;Dir s=a-q.a;double u=s.dot(p)/det;if(u<0||u>1)continue;Dir z=cross(s,e1);double v=d.dot(z)/det;if(v<0||u+v>1)continue;double tt=e2.dot(z)/det;if(tt>low&&tt<high)return true;}return false;}
};
struct Bucket{double area=0;Dir centroid{},normal{},seenP{};RGB color{};double best=1e50;};
int main(){
 std::ifstream f("lights-source.csv");std::vector<Source> src;double x,y,z,r,p,rr,gg,bb;Dir focus{0,0,0};
 while(f>>x>>y>>z>>r>>p>>rr>>gg>>bb){src.push_back({{x,y,z},{0,-1,0},{p*rr,p*gg,p*bb},true});focus=focus+Dir{x,y,z};}assert(!src.empty());focus=focus*(1./src.size());
 BVH bvh;std::map<std::tuple<int,int,int,int>,Bucket>buckets;Vtx a[3];unsigned all=0;for(const char* file: {"assets/world.bin.gz","corridor.bin.gz"}){gzFile gf=gzopen(file,"rb");assert(gf);
 while(gzread(gf,a,sizeof a)==sizeof a){all++;Dir A=D(a[0]),B=D(a[1]),C=D(a[2]);Dir lo=mn(mn(A,B),C),hi=mx(mx(A,B),C);if(lo.x>focus.x+85||hi.x<focus.x-85||lo.z>focus.z+85||hi.z<focus.z-85||lo.y>focus.y+50||hi.y<focus.y-40)continue;Dir center=(A+B+C)*(1./3.);Dir normal=cross(B-A,C-A);double area=.5*std::sqrt(normal.dot(normal));if(area<1e-8)continue;bvh.t.push_back({A,B,C,lo,hi,center});
  Dir n;if(!unit(normal,n))continue;Dir d=center-focus;if(d.dot(d)>42*42)continue;
  // Actual geometry normals; source floor winding may face downward, flip only nearly flat ground roles.
  if((a[0].role>=26&&a[0].role<=39)&&n.y<-.9)n=n*(-1.);
  int ax=std::abs(n.x)>std::abs(n.y)?(std::abs(n.x)>std::abs(n.z)?0:2):(std::abs(n.y)>std::abs(n.z)?1:2);
  auto key=std::make_tuple(int(std::floor(center.x/6.)),int(std::floor(center.y/5.)),int(std::floor(center.z/6.)),ax*2+(axis(n,ax)>0?1:0));auto& b=buckets[key];b.area+=area;b.centroid=b.centroid+center*area;b.normal=b.normal+n*area;b.color=b.color+RGB{srgb(a[0].r/255.),srgb(a[0].g/255.),srgb(a[0].b/255.)}*area;
  if(d.dot(d)<b.best){b.best=d.dot(d);b.seenP=center;}
 }gzclose(gf);}bvh.order.resize(bvh.t.size());std::iota(bvh.order.begin(),bvh.order.end(),0);assert(!bvh.t.empty());bvh.build(0,bvh.t.size());
 std::vector<std::pair<double,Patch>> c;
 for(auto&[k,b]:buckets){Dir n;if(b.area<.03||!unit(b.normal,n))continue;auto world=b.seenP+n*.04;auto albedo=b.color*(1./b.area);auto m=fromCooked(albedo,.65,0,false);c.push_back({b.best,{world,n,std::min(b.area,80.),m}});}
 std::sort(c.begin(),c.end(),[](auto&a,auto&b){return a.first<b.first;});std::vector<Patch> patches;for(auto& p:c){if(patches.size()>=240)break;patches.push_back(p.second);}assert(patches.size()>20);
 Graph G;Config cfg;cfg.maxNodes=240;cfg.maxRays=2000000;cfg.maxDistance=40;cfg.minDistance=1;cfg.bounces=3;
 auto vis=[&](Dir a,Dir b){auto d=b-a;double l=std::sqrt(d.dot(d));double e=std::min(.1,.035/std::max(.001,l));return !bvh.hit(0,a,d,e,1-e);};assert(G.bake(patches,src,cfg,1,vis));
 std::ofstream o("luminar-gp-patches.json");o<<std::setprecision(9)<<"{\"scope\":\"native Luminar DLT local fixed-source receiver bake; browser approximate interpolation\",\"sourceCount\":"<<src.size()<<",\"trianglesRead\":"<<all<<",\"occluderTriangles\":"<<bvh.t.size()<<",\"patches\":[";
 unsigned count=0,lit=0;double maxflux=0,indMax=0;
 for(size_t i=0;i<patches.size();i++){auto a=G.output().direct[i],b=G.output().indirect[i];auto d=(a+b)*(1./patches[i].area);maxflux=std::max(maxflux,d.peak());indMax=std::max(indMax,b.peak());if(d.peak()>1e-8)lit++;if(count++)o<<",";auto pt=patches[i].p,nn=patches[i].n;o<<"["<<pt.x<<","<<pt.y<<","<<pt.z<<","<<nn.x<<","<<nn.y<<","<<nn.z<<","<<d.r<<","<<d.g<<","<<d.b<<"]";}
 o<<"],\"stats\":{\"rays\":"<<G.stats.rays<<",\"blocked\":"<<G.stats.blocked<<",\"bounces\":3,\"lit\":"<<lit<<",\"maxFluxArea\":"<<maxflux<<",\"maxIndirect\":"<<indMax<<",\"energyResidual\":"<<G.stats.maxEnergyResidual<<"}}";
 // Counterfactual all sources disabled must produce exactly zero flux.
 for(unsigned i=0;i<src.size();i++)assert(G.updateSource(i,{},1));double residual=0.;for(size_t i=0;i<patches.size();i++)residual=std::max(residual,std::abs(G.output().direct[i].peak())+std::abs(G.output().indirect[i].peak()));assert(residual<1e-10);
 std::cout<<"actual world tris "<<all<<" local occluders "<<bvh.t.size()<<" patches "<<patches.size()<<" lit "<<lit<<" rays "<<G.stats.rays<<" blocked "<<G.stats.blocked<<" maxIndirect "<<indMax<<" source-off residual "<<residual<<" energy residual "<<G.stats.maxEnergyResidual<<"\n";
}
