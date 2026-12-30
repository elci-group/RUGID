#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-sensory.hpp"
#include <cassert>
#include <queue>
#include <fstream>
#include <iomanip>
#include <cstdio>
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
using ri::P;
struct Box {double x,z,hx,hz,h;};
struct World {
 std::vector<Box> objects;int variant;bool changed=false;
 World(int v):variant(v){objects={{0,3.30,.15,.20,.50},{-.75,5.0,.22,.19,.65}};}
 double terrain(double x,double z) const {
  // Fictional test fixture: low incline vs sharply raised platform.
  double side=variant==1?x:-x;
  double taper=ri::smooth(((variant==3?fabs(x):side)-.38)/.20);
  double shelf=ri::smooth((z-2.0)/.12)*(1-ri::smooth((z-3.65)/.12));
  return .11*ri::smooth((z-.8)/.85)*(1-ri::smooth((z-2.75)/.9))+.07*ri::smooth((z-4.1)/.65)*(1-ri::smooth((z-5.6)/.75));
 }
 double floor(double x,double z) const {double y=terrain(x,z);for(auto b:objects)if(fabs(x-b.x)<=b.hx&&fabs(z-b.z)<=b.hz)y=std::max(y,b.h+terrain(b.x,b.z));return y;}
 double distance(P p,Box b)const{return hypot(std::max(0.,fabs(p.x-b.x)-b.hx),std::max(0.,fabs(p.z-b.z)-b.hz));}
 bool free(P p,double r=.72)const{if(fabs(p.x)>2.6||p.z<-.6||p.z>16.2)return false;for(auto b:objects)if(distance(p,b)<r)return false;return true;}
 bool line(P p,P q,double r=.72)const{int n=std::max(1,int(ceil((q-p).flat()/.035)));for(int i=0;i<=n;i++)if(!free(ri::lerp(p,q,double(i)/n),r))return false;return true;}
 void event(){changed=true;if(variant==1)objects.push_back({.65,7.1,.62,.20,.90});else if(variant==2)objects.push_back({-.65,7.1,.62,.20,.90});}
};
struct Planner{
 std::vector<P> route;int plans=0;double length=0;
 bool replan(World&w,P start,P goal){
  // Forward lattice: each edge advances longitudinally and has limited lateral slope.
  // Costs depend on geometry, route length, and curvature; no authored waypoints.
  constexpr int NX=27;constexpr double dx=.20,dz=.40;
  double span=goal.z-start.z;if(span<.1){route={goal};return true;}
  int layers=int(ceil(span/dz));double step=span/layers;
  constexpr int K=3,NS=NX*K;std::vector<std::array<double,NS>> costs(layers+1);
  std::vector<std::array<int,NS>> par(layers+1);for(auto&v:costs)v.fill(1e9);for(auto&v:par)v.fill(-1);
  auto pt=[&](int n,int j){return P{-2.6+.2*j,0,start.z+step*n};};
  for(int j=0;j<NX;j++){auto q=pt(1,j);double delta=q.x-start.x;if(fabs(delta)>.24||!w.line(start,q,.72))continue;int k=delta<-.07?0:delta>.07?2:1;costs[1][j*K+k]=(q-start).flat()+.06*fabs(q.x);}
  for(int n=1;n<layers;n++)for(int j=0;j<NX;j++)for(int k=0;k<K;k++){int u=j*K+k;if(costs[n][u]>=1e8)continue;
   for(int d=-1;d<=1;d++){int m=j+d,h=d+1;if(m<0||m>=NX)continue;auto q=pt(n+1,m),p=pt(n,j);if(!w.line(p,q,.72))continue;
    double c=costs[n][u]+(q-p).flat()+.18*abs(h-k)+.035*fabs(q.x);
    if(c<costs[n+1][m*K+h]){costs[n+1][m*K+h]=c;par[n+1][m*K+h]=u;}
   }}
  int end=-1;double best=1e9;for(int j=0;j<NX;j++)for(int k=0;k<K;k++){if(fabs(pt(layers,j).x-goal.x)>.11)continue;double c=costs[layers][j*K+k];if(c<best){best=c;end=j*K+k;}}
  if(end<0)return false;route.clear();for(int n=layers;n>0;n--){route.push_back(pt(n,end/K));end=par[n][end];}
  std::reverse(route.begin(),route.end());length=0;P prev=start;for(auto q:route){length+=(q-prev).flat();prev=q;}plans++;return true;
 }
 P command(World&w,P pos,P goal){
  if(route.empty()||(goal-pos).flat()<.17)return {};
  double z=std::min(goal.z,pos.z+.95);P q=route.back();for(size_t i=1;i<route.size();i++)if(route[i].z>=z){auto a=route[i-1],b=route[i];q=ri::lerp(a,b,ri::clamp((z-a.z)/(b.z-a.z),0,1));break;}
  P d=q-pos;d.y=0;double len=d.flat();double speed=std::min(1.12,std::max(.20,1.15*(goal.z-pos.z)));return len>1e-6?d*(speed/len):P{};
 }
};
struct Screen{
 std::unique_ptr<Park> pk=std::make_unique<Park>();std::unique_ptr<Frame> f=std::make_unique<Frame>(*pk,Frame::DistrictProbeTag{});uint64_t rays=0,samples=0,hits=0;
 int uiTick=0,uiCleared=0,uiReleased=0;
 Screen(){f->resolution(1);f->useLuminar=true;assert(f->enableHumanTexmat(true));}
 void render(World&w,Planner&plan,const teef_char::BodyPose&p,unsigned who,P goal, std::vector<unsigned char>&rgb){
  f->tris.clear();for(auto&b:f->bins)b.clear();f->image.assign(f->width*f->height,pack({53,66,74}));f->depth.assign(f->image.size(),0);f->texmatShaded.fill(0);for(auto&b:f->humanSamples)b.fill(0);for(auto&b:f->humanLayerReads)b.fill(0);
  V focus=p.root+V{0,.72f,.60f};f->eye=focus+V{2.1f,1.35f,2.45f};f->forward=(focus-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=835;f->cy=360;
  f->brixtonMode=false;f->useCharacterShadows=false;f->fogRamp=0;f->wet=0;f->t=12.f;f->regionalLights={{focus+V{2,3,1},7.f}};
  f->meshCollect=true;f->meshReceive=true;f->meshReceiverTex=Frame::DIESEL_FIRST;f->meshLight.begin();
  for(int z=-4;z<34;z++)for(int x=-15;x<15;x++){float X=x*.20f,Z=z*.20f;auto v=[&](double a,double b){return V{float(a),float(w.terrain(a,b)),float(b)};};V col=((z+x)&1)?V{84,95,95}:V{91,101,101};f->face(v(X,Z),v(X+.2,Z),v(X+.2,Z+.2),v(X,Z+.2),col,Frame::DIESEL_FIRST);}
  for(size_t i=0;i<w.objects.size();i++){auto b=w.objects[i];f->box({float(b.x),float(w.terrain(b.x,b.z)+b.h/2),float(b.z)},{float(b.hx),0,0},Y*float(b.h/2),{0,0,float(b.hz)},V{51,104,132});}
  f->box({float(goal.x),float(w.terrain(goal.x,goal.z)+.015),float(goal.z)},{.27f,0,0},Y*.015f,{0,0,.18f},{64,184,119});
  // Floating digital checkpoint displays. No physical collision or targeting.
  const float zs[4]={.55f,1.95f,3.45f,4.9f};const int periods[4]={85,97,89,103},offsets[4]={11,31,61,19};
  for(int i=0;i<4;i++){float x=i%2?2.30f:-2.30f,z=zs[i],y=1.15f+float(w.terrain(x,z));int phase=(uiTick+offsets[i])%periods[i];float u=float(phase)/periods[i];
   V border=i<uiCleared?V{60,205,138}:i<uiReleased?V{234,166,61}:V{62,88,105};
   f->box({x,y,z},{.30f,0,0},Y*.25f,{0,0,.025f},border);
   f->box({x,y,z+.027f},{.265f,0,0},Y*.185f,{0,0,.009f},V{25,41,55});
   f->box({x-.265f+.265f*40/periods[i],y-.11f,z+.048f},{.265f*40/periods[i],0,0},Y*.045f,{0,0,.009f},V{66,175,111});
   f->box({x-.255f+.51f*u,y-.11f,z+.065f},{.012f,0,0},Y*.07f,{0,0,.006f},V{244,246,210});
   f->box({x,y+.09f,z+.045f},{.18f,0,0},Y*.025f,{0,0,.008f},border);
  }
  teef_human::draw(*f,p,who,true);assert(teef_human::groundAudit.valid);f->meshCollect=false;assert(f->meshLight.build());assert(f->meshLight.bake(p.root+V{1.7f,4.1f,1},7.f,p.root.x-4,p.root.z-4,8.f,0.f,[](int tex,float u,float v){return !teef_human::surface(tex)||(teef_human::sample(tex,u,v)>>24)>=102;}));rays+=f->meshLight.stats.rays;hits+=f->meshLight.stats.blocked;f->raster();for(auto&b:f->humanSamples)for(auto n:b)samples+=n;
  for(size_t i=0;i<f->image.size();i++){auto a=f->image[i];rgb[3*i]=a;rgb[3*i+1]=a>>8;rgb[3*i+2]=a>>16;}
  // Real-time planning overlay: world-space route and root projected on an inset map.
  auto dot=[&](int x,int y,int r,int R,int G,int B){for(int j=-r;j<=r;j++)for(int i=-r;i<=r;i++)if(i*i+j*j<=r*r&&x+i>=0&&x+i<1280&&y+j>=0&&y+j<720){size_t n=3*((y+j)*1280+x+i);rgb[n]=R;rgb[n+1]=G;rgb[n+2]=B;}};
  auto map=[](P q){return std::pair<int,int>{1122+int(q.x*47),650-int(q.z*79)};};
  for(int y=90;y<700;y++)for(int x=995;x<1250;x++){size_t n=3*(y*1280+x);rgb[n]=22;rgb[n+1]=33;rgb[n+2]=42;}
  for(auto b:w.objects){auto a=map({b.x-b.hx,0,b.z+b.hz}),c=map({b.x+b.hx,0,b.z-b.hz});for(int y=a.second;y<=c.second;y++)for(int x=a.first;x<=c.first;x++)dot(x,y,0,190,130,65);}
  P from{p.root.x,0,p.root.z};auto root=map(from);for(auto q:plan.route){if(q.z<=from.z)continue;auto a=map(from),b=map(q);int n=std::max(abs(b.first-a.first),abs(b.second-a.second));for(int i=0;i<=n;i++){double t=n?double(i)/n:0;dot(int(a.first+(b.first-a.first)*t),int(a.second+(b.second-a.second)*t),1,102,219,176);}from=q;}
  dot(root.first,root.second,5,255,255,255);auto g=map(goal);dot(g.first,g.second,5,102,219,176);
 }
};
