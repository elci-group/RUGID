#pragma once
#include <stdexcept>
#include <cstring>
// Local native CPU Luminar transport. Direct source positions from visible
// authored fixtures. A bounded precomputed field stores directional irradiance.
namespace brixton {
struct Lamp{V p,col;float radius,power;bool down; V hemisphere{};};
struct Face{V a,b,c,lo,hi;};
struct Node{V lo,hi;int l=-1,r=-1,start=0,end=0;};
static V vmin(V a,V b){return {min(a.x,b.x),min(a.y,b.y),min(a.z,b.z)};}
static V vmax(V a,V b){return {max(a.x,b.x),max(a.y,b.y),max(a.z,b.z)};}
static float comp(V a,int k){return k==0?a.x:k==1?a.y:a.z;}
struct Field {
 // Runtime field bounds are set from fixture centres, not a hardcoded world region.
 int NX=0,NY=0,NZ=0; float X=0,Y0=0,Z=0,step=1.5f;
 struct Cell{V c[6]{};};std::vector<Cell> cells;std::vector<Lamp> lamps;
 std::vector<Face> faces;std::vector<Node> nodes;uint64_t rays=0,blocked=0,lit=0;
 struct Link{uint32_t cell,lamp;float w[6];};std::vector<Link> links;std::vector<Lamp> pinned;bool cacheReady=false;size_t faceCount=0;uint64_t cueUpdates=0,geometryKey=0;
 uint64_t fingerprint()const{uint64_t h=1469598103934665603ull;for(const auto&f:faces)for(V v:{f.a,f.b,f.c,f.lo,f.hi})for(float q:{v.x,v.y,v.z}){uint32_t u;memcpy(&u,&q,4);h=(h^u)*1099511628211ull;}return h;}
 void configure(){
   V mn{1e8f,1e8f,1e8f},mx{-1e8f,-1e8f,-1e8f};
   for(const auto&l:lamps){V e{l.radius,l.radius,l.radius};mn=vmin(mn,l.p-e);mx=vmax(mx,l.p+e);}
   if(lamps.empty())return;
   X=floorf(mn.x/step)*step;Y0=floorf(mn.y/step)*step;Z=floorf(mn.z/step)*step;
   NX=int(ceilf((mx.x-X)/step))+2;NY=int(ceilf((mx.y-Y0)/step))+2;NZ=int(ceilf((mx.z-Z)/step))+2;
   if(size_t(NX)*NY*NZ>900000){NX=NY=NZ=0;}
 }
 int build(int b,int e){Node n;n.start=b;n.end=e;n.lo={1e8,1e8,1e8};n.hi={-1e8,-1e8,-1e8};for(int i=b;i<e;i++){n.lo=vmin(n.lo,faces[i].lo);n.hi=vmax(n.hi,faces[i].hi);}int id=nodes.size();nodes.push_back(n);if(e-b>12){V d=n.hi-n.lo;int ax=d.x>d.y?(d.x>d.z?0:2):(d.y>d.z?1:2);int m=(b+e)/2;std::nth_element(faces.begin()+b,faces.begin()+m,faces.begin()+e,[&](Face&a,Face&b){return comp(a.lo+a.hi,ax)<comp(b.lo+b.hi,ax);});int l=build(b,m),r=build(m,e);nodes[id].l=l;nodes[id].r=r;}return id;}
 bool hitBox(const Node&n,V a,V d){float lo=.025f,hi=.965f;for(int k=0;k<3;k++){float p=comp(a,k),v=comp(d,k),mn=comp(n.lo,k)-.001f,mx=comp(n.hi,k)+.001f;if(fabsf(v)<1e-7){if(p<mn||p>mx)return false;}else{float t=(mn-p)/v,u=(mx-p)/v;if(t>u)std::swap(t,u);lo=max(lo,t);hi=min(hi,u);if(hi<lo)return false;}}return true;}
 bool hit(int id,V a,V d){auto&n=nodes[id];if(!hitBox(n,a,d))return false;if(n.l>=0)return hit(n.l,a,d)||hit(n.r,a,d);
 for(int i=n.start;i<n.end;i++){auto&f=faces[i];V u=f.b-f.a,v=f.c-f.a,p=cross(d,v);float den=u.dot(p);if(fabsf(den)<1e-8f)continue;float inv=1/den;V s=a-f.a;float x=s.dot(p)*inv;if(x<0||x>1)continue;V q=cross(s,u);float y=d.dot(q)*inv;if(y<0||x+y>1)continue;float t=v.dot(q)*inv;if(t>.025f&&t<.965f)return true;}return false;}
 void add(V a,V b,V c){cacheReady=false;if(cross(b-a,c-a).span()<.0001f)return;faces.push_back({a,b,c,vmin(a,vmin(b,c)),vmax(a,vmax(b,c))});}
 void bake(bool cacheResponse=false,size_t maxLinks=500000){cacheReady=false;links.clear();pinned.clear();cells.clear();nodes.clear();rays=blocked=lit=cueUpdates=0;configure();if(!NX||!NY||!NZ)return;if(!faces.empty())build(0,faces.size());cells.resize(NX*NY*NZ);
 for(int z=0;z<NZ;z++)for(int y=0;y<NY;y++)for(int x=0;x<NX;x++){V p{X+x*step,Y0+y*step,Z+z*step};auto& cell=cells[(z*NY+y)*NX+x];
  for(unsigned li=0;li<lamps.size();li++){auto&l=lamps[li];V d=l.p-p;float d2=d.dot(d);if(d2>=l.radius*l.radius||d2<.002f||(l.down&&d.y<=0))continue;
    float edge=clamp(1-d2/(l.radius*l.radius));float weight=l.power*edge/(1+.43f*d2);
    if(l.down){teef_luminar::Projection pr{l.p,l.radius};weight*=pr.incident(p)*2.5f;}
    if(l.hemisphere.span()>.10f)weight*=max(0.f,l.hemisphere.dot((p-l.p).normal()));
    if(weight<.005f)continue;++rays;if(!nodes.empty()&&hit(0,p,d)){++blocked;continue;}++lit;V v=d.normal();
    float dir[]={max(0.f,v.x),max(0.f,-v.x),max(0.f,v.y),max(0.f,-v.y),max(0.f,v.z),max(0.f,-v.z)};
    if(cacheResponse){if(links.size()>=maxLinks){std::vector<Link>().swap(links);std::vector<Cell>().swap(cells);throw std::runtime_error("festival source link budget");}Link link{uint32_t((z*NY+y)*NX+x),li,{}};for(int k=0;k<6;k++)link.w[k]=weight*dir[k];links.push_back(link);}
    for(int k=0;k<6;k++)cell.c[k]=cell.c[k]+l.col*(weight*dir[k]);
  }
 }if(cacheResponse){std::vector<Link>(links).swap(links);pinned=lamps;faceCount=faces.size();geometryKey=fingerprint();cacheReady=true;}
 }
 bool setCue(const std::vector<V>& colours){
  if(!cacheReady||colours.size()!=lamps.size()||lamps.size()!=pinned.size()||faces.size()!=faceCount||fingerprint()!=geometryKey)return false;
  auto eq=[](V a,V b){return a.x==b.x&&a.y==b.y&&a.z==b.z;};
  for(size_t i=0;i<lamps.size();i++){const auto&a=lamps[i];const auto&b=pinned[i];auto c=colours[i];
   if(!eq(a.p,b.p)||!eq(a.hemisphere,b.hemisphere)||a.radius!=b.radius||a.power!=b.power||a.down!=b.down||!std::isfinite(c.x)||!std::isfinite(c.y)||!std::isfinite(c.z)||min(c.x,min(c.y,c.z))<0||max(c.x,max(c.y,c.z))>1)return false;}
  for(auto& c:cells)c=Cell{};for(size_t i=0;i<lamps.size();i++)lamps[i].col=colours[i];
  for(const auto& l:links)for(int k=0;k<6;k++)cells[l.cell].c[k]=cells[l.cell].c[k]+lamps[l.lamp].col*l.w[k];
  ++cueUpdates;return true;
 }
 bool valid(V p)const{return p.x>=X&&p.x<X+(NX-1)*step&&p.y>=Y0&&p.y<Y0+(NY-1)*step&&p.z>=Z&&p.z<Z+(NZ-1)*step;}
 V sample(V p,V n,bool strict=false)const{if(cells.empty()||!valid(p))return {};float x=(p.x-X)/step,y=(p.y-Y0)/step,z=(p.z-Z)/step;int i=int(x),j=int(y),k=int(z);float u=x-i,v=y-j,w=z-k;float d[]={max(0.f,n.x),max(0.f,-n.x),max(0.f,n.y),max(0.f,-n.y),max(0.f,n.z),max(0.f,-n.z)};V r{};
 for(int c=0;c<2;c++)for(int b=0;b<2;b++)for(int a=0;a<2;a++){float s=(a?u:1-u)*(b?v:1-v)*(c?w:1-w);auto&cell=cells[((k+c)*NY+j+b)*NX+i+a];V g{};for(int n=0;n<6;n++)g=g+cell.c[n]*(d[n]+(strict?0.f:.13f));r=r+g*s;}return r;}
};
}
