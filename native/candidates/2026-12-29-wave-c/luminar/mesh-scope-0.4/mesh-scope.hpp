#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <stdexcept>
#include <vector>
namespace meshscope {
struct V {double x=0,y=0,z=0;double operator[](int i)const{return i==0?x:i==1?y:z;}V operator+(V b)const{return{x+b.x,y+b.y,z+b.z};}V operator-(V b)const{return{x-b.x,y-b.y,z-b.z};}V operator*(double a)const{return{x*a,y*a,z*a};}};
inline double dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline V cross(V a,V b){return{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline double len(V a){return std::sqrt(dot(a,a));}
inline V norm(V a){double d=len(a);return d>0?a*(1/d):V{};}
inline bool finite(V a){return std::isfinite(a.x)&&std::isfinite(a.y)&&std::isfinite(a.z);}
struct Box {V a{1e100,1e100,1e100},b{-1e100,-1e100,-1e100};
 void add(V p){a={std::min(a.x,p.x),std::min(a.y,p.y),std::min(a.z,p.z)};b={std::max(b.x,p.x),std::max(b.y,p.y),std::max(b.z,p.z)};}
 void add(Box q){add(q.a);add(q.b);}
 bool valid()const{return finite(a)&&finite(b)&&a.x<=b.x&&a.y<=b.y&&a.z<=b.z;}
 bool has(V p) const{return p.x>=a.x&&p.x<=b.x&&p.y>=a.y&&p.y<=b.y&&p.z>=a.z&&p.z<=b.z;}
 bool overlaps(Box q)const{for(int k=0;k<3;k++)if(a[k]>q.b[k]||b[k]<q.a[k])return false;return true;}
 bool segment(V o,V d,double max)const{double lo=0,hi=max;for(int i=0;i<3;i++){if(std::abs(d[i])<1e-15){if(o[i]<a[i]||o[i]>b[i])return false;continue;}double x=(a[i]-o[i])/d[i],y=(b[i]-o[i])/d[i];if(x>y)std::swap(x,y);lo=std::max(lo,x);hi=std::min(hi,y);if(lo>hi)return false;}return true;}
};
struct Tri {V a,b,c;uint64_t id;uint8_t role,r,g,bcolor;V centre()const{return(a+b+c)*(1./3);}Box bounds()const{Box q;q.add(a);q.add(b);q.add(c);return q;}};
enum class Code {Hit,ClearSegment,OutsideScope,Invalid};
struct Hit {Code code=Code::ClearSegment;double t=1;uint64_t id=0;uint32_t index=0;};
inline bool intersect(const Tri&t,V o,V d,double minimum,double maximum,double& at){
 V e=t.b-t.a,f=t.c-t.a,p=cross(d,f);double det=dot(e,p);
 if(std::abs(det)<1e-14)return false;double k=1/det;V s=o-t.a;double u=dot(s,p)*k;if(u<0||u>1)return false;V q=cross(s,e);double v=dot(d,q)*k;if(v<0||u+v>1)return false;at=dot(f,q)*k;return at>minimum&&at<maximum;
}
struct Node {Box box;uint32_t begin=0,end=0,l=0,r=0;};
struct Chunk {Box box;std::vector<uint32_t> refs;std::vector<Node> tree;};
class Mesh {
public:
 uint64_t generation;Box coverage;std::vector<Tri> tri;std::vector<Chunk> chunks;size_t rejected=0;
 Mesh(std::vector<Tri> src,Box known,uint64_t gen,double step=12):generation(gen),coverage(known){
  if(!gen||!known.valid()||!std::isfinite(step)||step<1||step>1000)throw std::invalid_argument("invalid mesh domain");
  std::map<std::pair<int,int>,size_t> cells;std::vector<uint64_t> ids;ids.reserve(src.size());tri.reserve(src.size());
  for(auto&t:src){if(!t.id||!finite(t.a)||!finite(t.b)||!finite(t.c)||!known.has(t.a)||!known.has(t.b)||!known.has(t.c))throw std::invalid_argument("invalid triangle or coverage");ids.push_back(t.id);
   if(len(cross(t.b-t.a,t.c-t.a))<1e-10){++rejected;continue;}V c=t.centre();auto key=std::make_pair(int(std::floor(c.x/step)),int(std::floor(c.z/step)));auto [it,add]=cells.emplace(key,chunks.size());if(add)chunks.emplace_back();auto&ch=chunks[it->second];ch.refs.push_back(uint32_t(tri.size()));ch.box.add(t.bounds());tri.push_back(t);
  }
  std::sort(ids.begin(),ids.end());if(std::adjacent_find(ids.begin(),ids.end())!=ids.end())throw std::invalid_argument("duplicate IDs");
  if(tri.empty())throw std::invalid_argument("empty domain");
  for(auto&ch:chunks){ch.tree.reserve(ch.refs.size()*2);build(ch,0,uint32_t(ch.refs.size()));}
 }
 uint32_t build(Chunk&c,uint32_t a,uint32_t b){
  uint32_t here=uint32_t(c.tree.size());c.tree.emplace_back();Box q;for(auto i=a;i<b;i++)q.add(tri[c.refs[i]].bounds());
  c.tree[here].box=q;c.tree[here].begin=a;c.tree[here].end=b;
  if(b-a<=8)return here;V span=q.b-q.a;int axis=span.x>span.y?(span.x>span.z?0:2):(span.y>span.z?1:2);uint32_t m=(a+b)/2;
  std::nth_element(c.refs.begin()+a,c.refs.begin()+m,c.refs.begin()+b,[&](uint32_t u,uint32_t v){double x=tri[u].centre()[axis],y=tri[v].centre()[axis];return x==y?tri[u].id<tri[v].id:x<y;});
  auto l=build(c,a,m),r=build(c,m,b);c.tree[here].l=l;c.tree[here].r=r;return here;
 }
 void scan(const Chunk&ch,uint32_t n,V o,V d,double min,uint64_t exclude,const std::vector<uint8_t>*draw,Hit&hit)const{
  auto&node=ch.tree[n];if(!node.box.segment(o,d,std::min(1.,hit.t+1e-12)))return;
  if(node.l){scan(ch,node.l,o,d,min,exclude,draw,hit);scan(ch,node.r,o,d,min,exclude,draw,hit);return;}
  for(auto i=node.begin;i<node.end;i++){uint32_t j=ch.refs[i];const auto&t=tri[j];if(t.id==exclude||(draw&&!(*draw)[j]))continue;double a;if(intersect(t,o,d,min,std::min(1.,hit.t+1e-12),a)&& (hit.id==0||a<hit.t-1e-12||(std::abs(a-hit.t)<=1e-12&&t.id<hit.id))){hit={Code::Hit,a,t.id,j};}}
 }
 size_t bytes()const{size_t n=tri.capacity()*sizeof(Tri)+chunks.capacity()*sizeof(Chunk);for(auto&c:chunks)n+=c.refs.capacity()*sizeof(uint32_t)+c.tree.capacity()*sizeof(Node);return n;}
};
struct Scope {
 std::shared_ptr<const Mesh> mesh;Box box;std::vector<uint32_t> chunks;size_t resident=0;
 static Scope make(std::shared_ptr<const Mesh> m,Box b,size_t maxChunks,size_t maxTriangles){
  if(!m||!b.valid()||!m->coverage.has(b.a)||!m->coverage.has(b.b))throw std::invalid_argument("scope outside known mesh coverage");
  Scope s;s.mesh=std::move(m);s.box=b;
  for(uint32_t i=0;i<s.mesh->chunks.size();i++)if(s.mesh->chunks[i].box.overlaps(b)){s.chunks.push_back(i);s.resident+=s.mesh->chunks[i].refs.size();}
  if(s.chunks.size()>maxChunks||s.resident>maxTriangles)throw std::length_error("optical budget exceeded");return s;
 }
 Hit trace(V a,V b,uint64_t exclude=0,const std::vector<uint8_t>*negativeControl=nullptr)const {
  if(!mesh||!finite(a)||!finite(b)||len(b-a)<1e-8||(negativeControl&&negativeControl->size()!=mesh->tri.size()))return {Code::Invalid,1,0,0};
  if(!box.has(a)||!box.has(b))return {Code::OutsideScope,1,0,0};
  Hit hit;V d=b-a;const double min=std::min(.02,1e-4/len(d));
  for(auto i:chunks){const auto&ch=mesh->chunks[i];if(ch.box.segment(a,d,std::min(1.,hit.t+1e-12)))mesh->scan(ch,0,a,d,min,exclude,negativeControl,hit);}
  return hit;
 }
};
// Conservative camera primary visibility only. Do not pass this to optical trace.
struct Camera{V eye,forward,right,up;double xTan=.95,yTan=.62;};
inline std::vector<uint8_t> rasterPlan(const Mesh&m,const Camera&c){
 std::vector<uint8_t> flags;flags.reserve(m.tri.size());
 for(auto&t:m.tri){V p[]={t.a-c.eye,t.b-c.eye,t.c-c.eye};bool outside=false;for(int k=0;k<5;k++){int bad=0;for(auto v:p){double f=dot(v,c.forward),r=dot(v,c.right),u=dot(v,c.up);double test=k==0?f-.1:k==1?c.xTan*f-r:k==2?c.xTan*f+r:k==3?c.yTan*f-u:c.yTan*f+u;bad+=test<0;}if(bad==3){outside=true;break;}}flags.push_back(!outside);}
 return flags;
}
inline double endInside(Box b,V a,V n,double max){for(int k=0;k<3;k++){if(n[k]>1e-12)max=std::min(max,(b.b[k]-a[k])/n[k]);else if(n[k]<-1e-12)max=std::min(max,(b.a[k]-a[k])/n[k]);}return std::max(0.,max-1e-7);}
}
