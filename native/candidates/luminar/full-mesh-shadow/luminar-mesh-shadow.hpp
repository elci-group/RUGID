#pragma once
// Host candidate, single bounded moving emitter to a planar receiver patch.
// Opaque coverage uses the exact display mesh's UV/alpha threshold, never a
// collision or anatomical proxy. Query construction and rendering separate.
#include <array>
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <functional>
namespace teef_meshlight {
struct Corner {V p;float u,v;};
struct Triangle {Corner c[3];int tex;};
struct Stats {uint64_t submitted=0,degenerate=0,boxTests=0,triangleTests=0,alphaRejects=0,rays=0,blocked=0;};
inline bool finite(V v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}
inline double coord(V v,int i){return i==0?v.x:i==1?v.y:v.z;}
struct Box {V lo{1e20f,1e20f,1e20f},hi{-1e20f,-1e20f,-1e20f};void add(V p){lo={min(lo.x,p.x),min(lo.y,p.y),min(lo.z,p.z)};hi={max(hi.x,p.x),max(hi.y,p.y),max(hi.z,p.z)};}void add(Box a){add(a.lo);add(a.hi);}};
struct D {double x,y,z;D(V v):x(v.x),y(v.y),z(v.z){} D(double a,double b,double c):x(a),y(b),z(c){} D operator-(D b)const{return{x-b.x,y-b.y,z-b.z};} D cross(D b)const{return{y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x};} double dot(D b)const{return x*b.x+y*b.y+z*b.z;}};
inline bool intersect(const Triangle& t,V src,V end,double& distance,double& b,double& c){
 D a(t.c[0].p),e1=D(t.c[1].p)-a,e2=D(t.c[2].p)-a,ray=D(end)-D(src),p=ray.cross(e2);
 double det=e1.dot(p);if(std::abs(det)<1e-15)return false;
 D s=D(src)-a; b=s.dot(p)/det;if(b<-1e-10||b>1.+1e-10)return false;
 D q=s.cross(e1);c=ray.dot(q)/det;if(c<-1e-10||b+c>1.+1e-10)return false;
 distance=e2.dot(q)/det;return distance>1e-6&&distance<1.-1e-6;
}
class Field {
public:
 static constexpr unsigned MaxTriangles=65536,Leaf=8,Side=128;
 struct Node {Box box;uint32_t begin=0,count=0,left=0,right=0;};
 using Opacity=std::function<bool(int,float,float)>;
 std::vector<Triangle> tris;
 std::vector<uint32_t> order;
 std::vector<Node> nodes;
 std::array<uint8_t,Side*Side> visibility{};
 Stats stats;
 bool initialized=false,valid=true,built=false,ready=false;
 V source{};float radius=0,x0=0,z0=0,span=0,ground=0,gridX=0,gridZ=0,gridW=0,gridH=0;bool projectedBounds=false;
 // Bounded candidate, no arbitrary fallback. Malformed or over-budget set
 // invalid and neither direct illumination nor shadow is published.
 void begin(){tris.clear();nodes.clear();order.clear();visibility.fill(255);stats={};initialized=true;valid=true;built=false;ready=false;}
 bool submit(Triangle t){
  if(!initialized||!valid||built)return false;
  ++stats.submitted;
  for(auto &q:t.c)if(!finite(q.p)||!std::isfinite(q.u)||!std::isfinite(q.v)||std::abs(q.p.x)>1000000||std::abs(q.p.y)>1000000||std::abs(q.p.z)>1000000||std::abs(q.u)>100000||std::abs(q.v)>100000){valid=false;return false;}
  if(stats.submitted>MaxTriangles){valid=false;return false;}
  D a(t.c[0].p),b(t.c[1].p),c(t.c[2].p);D n=(b-a).cross(c-a);if(n.dot(n)<1e-20){++stats.degenerate;return true;}
  tris.push_back(t);return true;
 }
 Box bounds(uint32_t i)const{Box b;for(auto&q:tris[i].c)b.add(q.p);return b;}
 double centre(uint32_t i,int k)const{auto&t=tris[i];return (coord(t.c[0].p,k)+coord(t.c[1].p,k)+coord(t.c[2].p,k))/3.;}
 uint32_t make(uint32_t begin,uint32_t count){
  uint32_t id=nodes.size();nodes.push_back({});Box b,cent;
  for(uint32_t j=begin;j<begin+count;j++){b.add(bounds(order[j]));cent.add(V{float(centre(order[j],0)),float(centre(order[j],1)),float(centre(order[j],2))});}
  nodes[id].box=b;
  if(count<=Leaf){nodes[id].begin=begin;nodes[id].count=count;return id;}
  V d=cent.hi-cent.lo;int k=d.x>=d.y&&d.x>=d.z?0:d.y>=d.z?1:2;uint32_t mid=begin+count/2;
  std::nth_element(order.begin()+begin,order.begin()+mid,order.begin()+begin+count,[&](uint32_t x,uint32_t y){double a=centre(x,k),b=centre(y,k);return a==b?x<y:a<b;});
  uint32_t left=make(begin,mid-begin),right=make(mid,begin+count-mid);nodes[id].left=left;nodes[id].right=right;return id;
 }
 bool build(){
  if(!initialized||!valid||built||tris.empty())return false;
  order.resize(tris.size());for(uint32_t i=0;i<order.size();i++)order[i]=i;
  nodes.reserve(2*tris.size()/Leaf+2);make(0,order.size());built=true;return true;
 }
 static bool slab(const Box& b,V src,V end){
  double lo=0,hi=1;for(int k=0;k<3;k++){double a=coord(src,k),d=coord(end,k)-a,mn=coord(b.lo,k)-1e-7,mx=coord(b.hi,k)+1e-7;
   if(std::abs(d)<1e-15){if(a<mn||a>mx)return false;continue;}
   double t=(mn-a)/d,u=(mx-a)/d;if(t>u)std::swap(t,u);lo=std::max(lo,t);hi=std::min(hi,u);if(lo>hi)return false;
  }return true;
 }
 bool opaqueHit(uint32_t index,V src,V end,const Opacity& test){
  ++stats.triangleTests;double d,b,c;auto&t=tris[index];if(!intersect(t,src,end,d,b,c))return false;double a=1-b-c;
  float u=float(a*t.c[0].u+b*t.c[1].u+c*t.c[2].u),v=float(a*t.c[0].v+b*t.c[1].v+c*t.c[2].v);
  if(test&&!test(t.tex,u,v)){++stats.alphaRejects;return false;}return true;
 }
 bool occluded(V src,V end,const Opacity& test={}){
  if(!valid||!built||!finite(src)||!finite(end))return false;
  ++stats.rays;std::array<uint32_t,64> stack{};unsigned n=1;stack[0]=0;
  while(n){auto&node=nodes[stack[--n]];++stats.boxTests;if(!slab(node.box,src,end))continue;
   if(node.count){for(uint32_t j=node.begin;j<node.begin+node.count;j++)if(opaqueHit(order[j],src,end,test)){++stats.blocked;return true;}}
   else{if(n+2>stack.size()){valid=false;ready=false;return false;}stack[n++]=node.left;stack[n++]=node.right;}
  }return false;
 }
 bool bake(V s,float rad,float x,float z,float width,float y,const Opacity& test={},bool adaptive=true){
  ready=false;
  if(!valid||!built||!finite(s)||!std::isfinite(rad)||rad<=0||rad>64||!std::isfinite(width)||width<=0||width>24||!std::isfinite(x)||!std::isfinite(z)||!std::isfinite(y)||std::abs(x)>1000000||std::abs(z)>1000000||std::abs(y)>1000000||std::abs(s.x)>1000000||std::abs(s.y)>1000000||std::abs(s.z)>1000000||s.y<=y+.02f)return false;
  source=s;radius=rad;x0=x;z0=z;span=width;ground=y;stats.boxTests=stats.triangleTests=stats.alphaRejects=stats.rays=stats.blocked=0;
  gridX=x;gridZ=z;gridW=gridH=width;projectedBounds=false;
  if(adaptive){
   // Project actual triangle vertices to receiver plane. If every caster
   // vertex is comfortably below emitter, perspective projection maps
   // each entire triangle inside its projected vertex convex hull. A
   // padded interval is therefore a conservative shadow broadphase.
   double mnx=1e20,mnz=1e20,mxx=-1e20,mxz=-1e20;bool safe=true;
   for(auto&t:tris)for(auto&q:t.c){double den=double(s.y)-q.p.y;if(den<.02){safe=false;break;}double f=(double(s.y)-y)/den;
     double px=s.x+(double(q.p.x)-s.x)*f,pz=s.z+(double(q.p.z)-s.z)*f;
     if(!std::isfinite(px)||!std::isfinite(pz)){safe=false;break;}
     mnx=std::min(mnx,px);mxx=std::max(mxx,px);mnz=std::min(mnz,pz);mxz=std::max(mxz,pz);
   }
   if(safe){
    double pad=std::max(.04,double(width)*.015);mnx-=pad;mxx+=pad;mnz-=pad;mxz+=pad;
    double a=std::max(double(x),mnx),b=std::min(double(x)+width,mxx),c=std::max(double(z),mnz),d=std::min(double(z)+width,mxz);
    if(b<=a||d<=c){gridW=gridH=0;visibility.fill(255);projectedBounds=true;ready=true;return true;}
    gridX=float(a);gridZ=float(c);gridW=float(b-a);gridH=float(d-c);projectedBounds=true;
   }
  }
  for(unsigned j=0;j<Side;j++)for(unsigned i=0;i<Side;i++){V r{gridX+(i+.5f)*gridW/Side,y,gridZ+(j+.5f)*gridH/Side};visibility[j*Side+i]=occluded(s,r,test)?0:255;}
  ready=valid;return ready;
 }
 float sample(V p)const{
  if(!ready||!finite(p)||std::abs(p.y-ground)>.035f||p.x<x0||p.x>x0+span||p.z<z0||p.z>z0+span)return 1.f;
  if(gridW<=0||gridH<=0||p.x<gridX||p.x>gridX+gridW||p.z<gridZ||p.z>gridZ+gridH)return 1.f;
  float u=clamp((p.x-gridX)*Side/gridW-.5f,0.f,float(Side-1)),v=clamp((p.z-gridZ)*Side/gridH-.5f,0.f,float(Side-1));
  unsigned i=unsigned(u),j=unsigned(v),k=min(i+1,Side-1),l=min(j+1,Side-1);
  return mix(mix(visibility[j*Side+i],visibility[j*Side+k],u-i),mix(visibility[l*Side+i],visibility[l*Side+k],u-i),v-j)/255.f;
 }
 bool covered(V p)const{return ready&&finite(p)&&std::abs(p.y-ground)<=.035f&&p.x>=x0&&p.x<=x0+span&&p.z>=z0&&p.z<=z0+span;}
 size_t capacityBytes()const{return sizeof(*this)+tris.capacity()*sizeof(Triangle)+order.capacity()*sizeof(uint32_t)+nodes.capacity()*sizeof(Node);}
};
}
