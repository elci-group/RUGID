#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <set>
#include <vector>
#include <limits>
#include <tuple>
namespace texmat_edges {
struct P {double x=0,y=0,z=0;double operator[](int i)const{return i==0?x:i==1?y:z;}double& operator[](int i){return i==0?x:i==1?y:z;}P operator+(P b)const{return{x+b.x,y+b.y,z+b.z};}P operator-(P b)const{return{x-b.x,y-b.y,z-b.z};}P operator*(double n)const{return{x*n,y*n,z*n};}P operator/(double n)const{return *this*(1/n);}double dot(P b)const{return x*b.x+y*b.y+z*b.z;}double length()const{return sqrt(dot(*this));}};
inline P cross(P a,P b){return{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline P unit(P a){double n=a.length();return n>1e-14?a/n:P{};}
inline double clamp(double n,double a,double b){return std::max(a,std::min(n,b));}
inline double smooth(double x){x=clamp(x,0,1);return x*x*(3-2*x);}
inline bool finite(P p){return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z);}
inline uint64_t hash(uint64_t x){x+=0x9e3779b97f4a7c15ull;x=(x^(x>>30))*0xbf58476d1ce4e5b9ull;x=(x^(x>>27))*0x94d049bb133111ebull;return x^(x>>31);}
inline double rand01(uint64_t x){return (hash(x)>>11)*0x1p-53;}
enum class Material:uint8_t{Brick,Mortar,Steel,Reflector};
struct Descriptor{Material material;double radius,variation,chip,period,roughness,reflectance,maxRadius;unsigned page;};
constexpr Descriptor brick{Material::Brick,.0035,.0018,.0033,.027,.76,.26,.009,77};
constexpr Descriptor mortar{Material::Mortar,.0017,.0006,.0008,.019,.88,.42,.004,78};
constexpr Descriptor steel{Material::Steel,.00085,0,0,.03,.19,.65,.0012,79};
constexpr Descriptor reflector{Material::Reflector,.0007,0,0,.04,.80,.63,.001,78};
using Quant=std::array<int64_t,3>;
inline Quant quantize(P p){return {int64_t(llround(p.x*1e6)),int64_t(llround(p.y*1e6)),int64_t(llround(p.z*1e6))};}
struct EdgeKey{Quant a{},b{};Material material=Material::Brick;uint64_t seed=0;uint32_t course=0;bool reversed=false;};
inline EdgeKey key(P a,P b,Material m,uint64_t seed,uint32_t course){
 EdgeKey k;k.a=quantize(a);k.b=quantize(b);k.material=m;k.seed=seed;k.course=course;if(k.b<k.a){std::swap(k.a,k.b);k.reversed=true;}return k;
}
inline uint64_t edgeID(const EdgeKey&k){uint64_t h=hash(k.seed^hash(unsigned(k.material))^hash(k.course));for(int i=0;i<3;i++){h=hash(h^hash(uint64_t(k.a[i])));h=hash(h^hash(uint64_t(k.b[i])));}return h;}
inline double length(const EdgeKey&k){double s=0;for(int i=0;i<3;i++){double x=(k.b[i]-k.a[i])*1e-6;s+=x*x;}return sqrt(s);}
struct EdgeSample{uint64_t id=0;double metre=0,radius=0,chip=0;};
inline EdgeSample sample(const Descriptor&d,const EdgeKey&k,double fromStart){
 double len=length(k),t=clamp(k.reversed?len-fromStart:fromStart,0,len);uint64_t id=edgeID(k);
 // Coherent rest-space field, continuous in metre position. Quantized grid phase
 // not a world-chunk-local seed. Irregularity is an authored radius proxy, not measured brick fracture.
 double phase=t/d.period;int64_t cell=int64_t(floor(phase));double f=smooth(phase-cell);
 double a=2*rand01(id^hash(uint64_t(cell)))-1,b=2*rand01(id^hash(uint64_t(cell+1)))-1;
 double noise=a+(b-a)*f,chipValue=0;for(int i=-1;i<=1;i++){
  int64_t j=cell+i;double centre=(double(j)+.2+.6*rand01(id^hash(uint64_t(j)+837)))*d.period;
  double amp=rand01(id^hash(uint64_t(j)+18721));if(amp>.66){double q=1-fabs(t-centre)/(d.period*.34);chipValue=std::max(chipValue,smooth(q)*(amp-.66)/.34);}
 }
 return {id,t,clamp(d.radius+d.variation*noise+d.chip*chipValue,.00015,d.maxRadius),chipValue};
}
struct Vertex{P rest,p;};
struct Face{std::array<unsigned,3> i;std::array<std::array<double,2>,3> uv;unsigned object;Material material;};
struct Mesh{std::vector<Vertex> v;std::vector<Face> f;};
struct Box{P p,h;Descriptor desc;unsigned id;uint64_t seed;uint32_t course;};
inline double radiusAt(const Box&b,P p){
 double wsum=0,rsum=0;
 for(int parallel=0;parallel<3;parallel++){
  int i=(parallel+1)%3,j=(parallel+2)%3;
  double wi=smooth(1-(b.h[i]-fabs(p[i]))/b.desc.maxRadius),wj=smooth(1-(b.h[j]-fabs(p[j]))/b.desc.maxRadius),w=wi*wj;if(w<=0)continue;
  P a{},z{};a[i]=z[i]=p[i]>=0?b.h[i]:-b.h[i];a[j]=z[j]=p[j]>=0?b.h[j]:-b.h[j];a[parallel]=-b.h[parallel];z[parallel]=b.h[parallel];
  auto k=key(a+b.p,z+b.p,b.desc.material,b.seed,b.course);
  rsum+=w*sample(b.desc,k,p[parallel]+b.h[parallel]).radius;wsum+=w;
 }
 return wsum>0?rsum/wsum:b.desc.radius;
}
inline P rounded(const Box&b,P p,bool enabled){if(!enabled)return p+b.p;double r=radiusAt(b,p);P q;for(int i=0;i<3;i++){double inner=std::max(0.,b.h[i]-r);q[i]=clamp(p[i],-inner,inner);}
 P diff=p-q;return q+unit(diff)*r+b.p;
}
// Axis values include explicit fine bevel region; coarse face center remains exact.
inline std::vector<double> grid(double h,double r,double period,bool irregular){
 r=std::min(r,h*.48);std::vector<double> v{-h,-h+r*.18,-h+r*.38,-h+r*.62,-h+r*.84,-h+r};
 unsigned segments=irregular?std::max(2u,unsigned(ceil(2*(h-r)/(period*.38)))):2u;
 for(unsigned i=1;i<segments;i++)v.push_back(-h+r+2*(h-r)*double(i)/segments);
 v.insert(v.end(),{h-r,h-r*.84,h-r*.62,h-r*.38,h-r*.18,h});return v;
}
inline Mesh prism(const Box&b,bool bevel){
 Mesh m;std::map<std::array<int,3>,unsigned> ids;std::array<std::vector<double>,3> g{grid(b.h.x,b.desc.maxRadius,b.desc.period,b.desc.variation>0),grid(b.h.y,b.desc.maxRadius,b.desc.period,b.desc.variation>0),grid(b.h.z,b.desc.maxRadius,b.desc.period,b.desc.variation>0)};
 auto vertex=[&](const std::array<int,3>&q){auto it=ids.find(q);if(it!=ids.end())return it->second;P p{g[0][q[0]],g[1][q[1]],g[2][q[2]]};unsigned n=m.v.size();ids.emplace(q,n);m.v.push_back({p+b.p,rounded(b,p,bevel)});return n;};
 for(int axis=0;axis<3;axis++)for(int sign:{-1,1}){int u=(axis+1)%3,v=(axis+2)%3;
  for(int i=0;i<int(g[u].size())-1;i++)for(int j=0;j<int(g[v].size())-1;j++){
   std::array<std::array<int,3>,4> idx{};int off[4][2]={{0,0},{1,0},{1,1},{0,1}};
   for(int k=0;k<4;k++){idx[k][axis]=sign>0?int(g[axis].size())-1:0;idx[k][u]=i+off[k][0];idx[k][v]=j+off[k][1];}
   const int tri[2][3]={{0,1,2},{0,2,3}};
   for(auto&row:tri){Face f;f.object=b.id;f.material=b.desc.material;for(int k=0;k<3;k++){const auto&q=idx[row[sign>0?k:2-k]];f.i[k]=vertex(q);f.uv[k]={g[u][q[u]]/.045,g[v][q[v]]/.045};}m.f.push_back(f);}
  }
 }return m;
}
inline void append(Mesh&m,Mesh n){unsigned base=m.v.size();m.v.insert(m.v.end(),n.v.begin(),n.v.end());for(auto f:n.f){for(auto&i:f.i)i+=base;m.f.push_back(f);}}
inline const Descriptor& descriptor(Material m){return m==Material::Brick?brick:m==Material::Steel?steel:m==Material::Reflector?reflector:mortar;}
struct QA{bool manifold=false;double volume=0,minArea=1e99,maxShift=0;unsigned badNormals=0,unchanged=0;};
inline QA validate(const Mesh&m){
 QA q;std::map<std::pair<unsigned,unsigned>,std::pair<unsigned,int>> e;for(auto&f:m.f){
  P a=m.v[f.i[0]].p,b=m.v[f.i[1]].p,c=m.v[f.i[2]].p;double area=.5*cross(b-a,c-a).length();q.minArea=std::min(q.minArea,area);q.volume+=a.dot(cross(b,c))/6;
  for(int i=0;i<3;i++){unsigned x=f.i[i],y=f.i[(i+1)%3];auto&z=e[std::minmax(x,y)];z.first++;z.second+=x<y?1:-1;}if(!finite(a)||!finite(b)||!finite(c)||area<1e-14)q.badNormals++;
 }q.manifold=std::all_of(e.begin(),e.end(),[](auto&x){return x.second.first==2&&x.second.second==0;});
 for(auto&v:m.v){double d=(v.p-v.rest).length();q.maxShift=std::max(q.maxShift,d);q.unchanged+=d<1e-12;}return q;
}
struct RayHit{bool hit=false;double distance=0;unsigned face=0;P normal{},p{};};
struct RB{P lo{1e9,1e9,1e9},hi{-1e9,-1e9,-1e9};void add(P p){for(int k=0;k<3;k++){lo[k]=std::min(lo[k],p[k]);hi[k]=std::max(hi[k],p[k]);}}bool hit(P p,P d,double far)const{
 double near=0;for(int k=0;k<3;k++){if(fabs(d[k])<1e-12){if(p[k]<lo[k]||p[k]>hi[k])return false;continue;}double a=(lo[k]-p[k])/d[k],b=(hi[k]-p[k])/d[k];if(a>b)std::swap(a,b);near=std::max(near,a);far=std::min(far,b);if(near>far)return false;}return true;
}};
struct RayTree{
 struct Node{RB box;int left=-1,right=-1;unsigned begin=0,end=0;};
 const Mesh&m;std::vector<unsigned> order;std::vector<RB> bounds;std::vector<Node> nodes;
 RayTree(const Mesh&x):m(x){order.resize(m.f.size());bounds.resize(m.f.size());for(unsigned i=0;i<order.size();i++){order[i]=i;for(auto v:m.f[i].i)bounds[i].add(m.v[v].p);}nodes.reserve(order.size()/3);build(0,order.size());}
 int build(unsigned a,unsigned b){Node n;n.begin=a;n.end=b;for(unsigned i=a;i<b;i++){auto r=bounds[order[i]];n.box.add(r.lo);n.box.add(r.hi);}int k=nodes.size();nodes.push_back(n);if(b-a<=8)return k;P s=n.box.hi-n.box.lo;int axis=s.x>s.y?(s.x>s.z?0:2):(s.y>s.z?1:2);unsigned middle=(a+b)/2;
  std::nth_element(order.begin()+a,order.begin()+middle,order.begin()+b,[&](unsigned x,unsigned y){double u=bounds[x].lo[axis]+bounds[x].hi[axis],v=bounds[y].lo[axis]+bounds[y].hi[axis];return u==v?x<y:u<v;});int left=build(a,middle),right=build(middle,b);nodes[k].left=left;nodes[k].right=right;return k;
 }
 void visit(int n,P o,P d,RayHit&h,unsigned ignore)const{
  auto&node=nodes[n];if(!node.box.hit(o,d,h.distance))return;
  if(node.left>=0){visit(node.left,o,d,h,ignore);visit(node.right,o,d,h,ignore);return;}
  for(unsigned i=node.begin;i<node.end;i++){unsigned id=order[i];if(id==ignore)continue;auto&f=m.f[id];P a=m.v[f.i[0]].p,b=m.v[f.i[1]].p,c=m.v[f.i[2]].p,u=b-a,v=c-a,s=cross(d,v);double det=u.dot(s);if(fabs(det)<1e-13)continue;P q=o-a;double t1=q.dot(s)/det;if(t1<0||t1>1)continue;P t=cross(q,u);double t2=d.dot(t)/det;if(t2<0||t1+t2>1)continue;double dist=v.dot(t)/det;if(dist>1e-6&&dist<h.distance){h={true,dist,id,unit(cross(u,v)),o+d*dist};}}
 }
 RayHit trace(P p,P d,double range,unsigned ignore=~0u)const{RayHit h;h.distance=range;if(!nodes.empty())visit(0,p,unit(d),h,ignore);return h;}
};
inline P normal(const Mesh&m,unsigned i){auto&f=m.f[i];return unit(cross(m.v[f.i[1]].p-m.v[f.i[0]].p,m.v[f.i[2]].p-m.v[f.i[0]].p));}
inline P centre(const Mesh&m,unsigned i){auto&f=m.f[i];return (m.v[f.i[0]].p+m.v[f.i[1]].p+m.v[f.i[2]].p)/3;}
struct Light{P p;double power;};
struct Exposure{double direct=0,reflect=0;bool back=false,blocked=false;P incoming{};};
inline double directAt(const RayTree&tree,P p,P n,unsigned id,Light light,bool&blocked){
 P q=light.p-p;double dist=q.length();P d=unit(q);double nd=n.dot(d);if(nd<=0||dist<1e-6)return 0;
 auto h=tree.trace(p+n*2e-6,d,dist-4e-6,id);blocked=h.hit;
 return blocked?0:clamp(light.power,0,1)*nd/(1+dist*dist);
}
inline Exposure evaluate(const RayTree&tree,P p,P n,unsigned id,Light light){
 Exposure e;e.incoming=unit(light.p-p);e.back=n.dot(e.incoming)<=0;e.direct=directAt(tree,p,n,id,light,e.blocked);
 // Fixed 12-direction cosine-weighted hemisphere, one physically witnessed secondary
 // surface return. Only exact mesh hits and direct visibility at secondary contribute.
 P t=unit(cross(n,fabs(n.y)<.8?P{0,1,0}:P{1,0,0})),b=cross(n,t);double sum=0;
 for(int i=0;i<12;i++){double z=sqrt((i+.5)/12.),r=sqrt(1-z*z),a=i*2.399963229728653;P d=t*(cos(a)*r)+b*(sin(a)*r)+n*z;auto h=tree.trace(p+n*2e-6,d,1.2,id);
  if(!h.hit||h.normal.dot(d*-1)<=0)continue;bool blocked=false;double incoming=directAt(tree,h.p,h.normal,h.face,light,blocked);if(incoming<=0)continue;
  sum+=incoming*descriptor(tree.m.f[h.face].material).reflectance/(1+h.distance*h.distance);
 }
 e.reflect=clamp(sum/12.,0,1-e.direct);return e;
}
}
