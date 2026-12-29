#include "render-piccadilly.hpp"
#include "scene.hpp"
#include <cassert>
#include <memory>
#include <cstdio>
#include <numeric>
#include <chrono>
double now(){return 0;}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
namespace opt {
using namespace meshscope;
#include "lamp-source.hpp"
inline meshscope::V dv(::V p){return{p.x,p.y,p.z};}
inline ::V vv(meshscope::V p){return{float(p.x),float(p.y),float(p.z)};}
inline meshscope::V rgb(meshscope::Tri t){return{std::pow(t.r/255.,2.2),std::pow(t.g/255.,2.2),std::pow(t.bcolor/255.,2.2)};}
inline meshscope::V mul(meshscope::V a,meshscope::V b){return{a.x*b.x,a.y*b.y,a.z*b.z};}
struct Direct {meshscope::V irradiance{};unsigned rear=0;};
struct Adapter {
 Scope scope;Camera camera;std::vector<uint8_t> raster;bool clipped=false;
 std::vector<Direct> incident;
 struct Stats{uint64_t writes=0,rearSource=0,rearReflection=0,hit=0,unknown=0;};mutable std::array<Stats,1440> bands{};
 Adapter(Scope s,Camera c):scope(std::move(s)),camera(c),raster(rasterPlan(*scope.mesh,c)){}
 bool admits(meshscope::V q)const{auto v=q-camera.eye;double f=dot(v,camera.forward);return f>.1&&std::abs(dot(v,camera.right))<=f*camera.xTan&&std::abs(dot(v,camera.up))<=f*camera.yTan;}
 void prepare(bool neg){
  clipped=neg;bands={};incident.assign(scope.mesh->tri.size(),{});
  for(size_t i=0;i<scope.mesh->tri.size();i++){if(!raster[i])continue;auto&t=scope.mesh->tri[i];meshscope::V P=t.centre(),n=norm(cross(t.b-t.a,t.c-t.a));if(dot(n,camera.eye-P)<0)n=n*(-1);auto from=P+n*.003;
   for(unsigned j=0;j<16;j++){meshscope::V light=lampPos[j]+lampAxis[j]*.1;if(neg&&!admits(light))continue;meshscope::V d=light-P;double d2=dot(d,d);if(d2<.04)continue;auto direction=norm(d);double cosr=std::max(0.,dot(n,direction)),coss=std::max(0.,dot(lampAxis[j],direction*(-1)));if(cosr*coss<1e-8)continue;
    auto hit=scope.trace(from,light,t.id,neg?&raster:nullptr);if(hit.code!=Code::ClearSegment)continue;
    incident[i].irradiance=incident[i].irradiance+lampRGB[j]*(1800*cosr*coss/d2);
    incident[i].rear+=dot(light-camera.eye,camera.forward)<0;
   }
  }
 }
 static ::V query(const void* opaque,::V world,::V eye,int id,::V base,float rough,float ao,int band){
  auto&a=*static_cast<const Adapter*>(opaque);auto&st=a.bands[band];++st.writes;assert(id>=0&&size_t(id)<a.scope.mesh->tri.size());
  auto&t=a.scope.mesh->tri[id];auto p=dv(world);auto n=norm(cross(t.b-t.a,t.c-t.a)),dir=norm(p-dv(eye));if(dot(n,dir)>0)n=n*(-1);
  auto d=a.incident[id];st.rearSource+=d.rear>0;
  meshscope::V material{Frame::dltLinear(base.x),Frame::dltLinear(base.y),Frame::dltLinear(base.z)};
  // One energy-bounded diagnostic split; direct source handled once, no duplicate legacy term.
  double fresnel=.04+.96*std::pow(1-std::clamp(-dot(n,dir),0.,1.),5);
  double share=std::min(.45,fresnel*(.30+.70*(1-rough)));
  auto incoming=d.irradiance+meshscope::V{.15,.18,.22}*ao;
  auto L=mul(material,incoming)*(1-share);
  auto from=p+n*.004,refl=norm(dir-n*(2*dot(dir,n)));double span=endInside(a.scope.box,from,refl,70);
  if(span>.02){auto h=a.scope.trace(from,from+refl*span,t.id,a.clipped?&a.raster:nullptr);
   if(h.code==Code::Hit){++st.hit;auto&t2=a.scope.mesh->tri[h.index];auto q=from+refl*(span*h.t);st.rearReflection+=dot(q-a.camera.eye,a.camera.forward)<0;auto c=rgb(t2);double intensity=t2.role==77?.95:.45;L=L+c*(share*intensity);}
   else if(h.code==Code::OutsideScope||h.code==Code::Invalid)++st.unknown;
  }
  return {Frame::dltOutput(float(L.x)),Frame::dltOutput(float(L.y)),Frame::dltOutput(float(L.z))};
 }
 Stats stats()const{Stats t;for(auto b:bands){t.writes+=b.writes;t.rearSource+=b.rearSource;t.rearReflection+=b.rearReflection;t.hit+=b.hit;t.unknown+=b.unknown;}return t;}
};
}
struct Result {std::vector<U> rgb;std::vector<float> depth;opt::Adapter::Stats stats;size_t tris;};
int main(int argc,char**argv){
 assert(argc>=3);auto raw=meshscope::readScene(argv[1]);auto mesh=std::make_shared<meshscope::Mesh>(meshscope::convert(raw),meshscope::domain(),1);
 auto scope=meshscope::Scope::make(mesh,meshscope::domain(),100,100000);
 int k=atoi(argv[2]);double angle=k*3.141592653589793/4.;meshscope::Camera c{{0,4.5,0},{std::cos(angle),0,std::sin(angle)},{-std::sin(angle),0,std::cos(angle)},{0,1,0},.95,.95*9/16};
 opt::Adapter a(scope,c);auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});f->resolution(1);assert(f->texmatBank.enabled());
 f->useLuminar=true;f->brixtonMode=true;f->brixtonTransport=false;f->brixtonEmission.assign(f->image.size(),0);f->fogRamp=0;f->focus=f->width/(2*c.xTan);f->eye=opt::vv(c.eye);f->forward=opt::vv(c.forward);f->right=opt::vv(c.right);f->up=opt::vv(c.up);f->dltMode=4;
 f->meshScopeOptics=&opt::Adapter::query;f->meshScopeOpticsState=&a;f->dltReceivers.resize(mesh->tri.size());
 auto render=[&](bool neg){a.prepare(neg);f->image.assign(f->width*f->height,pack(V{19,23,31}));f->depth.assign(f->image.size(),0);f->tris.clear();for(auto&b:f->bins)b.clear();f->texmatShaded.fill(0);f->dltPixels.fill(0);
  for(size_t i=0;i<mesh->tri.size();i++){if(!a.raster[i])continue;auto&t=mesh->tri[i];const auto&tr=raw[t.id-1];auto p=[&](int j){const auto&v=tr.p[j];return Point{f->camera({v.x,v.y,v.z}),v.u,v.v,V{1,1,1}};};V col{float(tr.r),float(tr.g),float(tr.b)};
   if(tr.role==77){auto q=[&](int j){auto c=p(j);c.l=col;return c;};f->tri(q(0),q(1),q(2),Frame::SOLID,.03f);}
   else f->tri(p(0),p(1),p(2),Frame::DIESEL_FIRST+tr.role-66,.03f,int(i),col);
  }
  f->raster();return Result{f->image,f->depth,a.stats(),f->tris.size()};};
 auto clipped=render(true),full=render(false),repeat=render(false);assert(clipped.depth==full.depth&&full.depth==repeat.depth&&full.rgb==repeat.rgb&&full.tris==clipped.tris&&full.stats.writes==repeat.stats.writes&&full.stats.unknown==0);
 size_t changed=0,bg=0;for(size_t i=0;i<full.rgb.size();i++)if(full.rgb[i]!=clipped.rgb[i]){changed++;bg+=full.depth[i]==0;}
 assert(changed>100&&bg==0);
 fprintf(stderr,"view=%d triangles=%zu native_writes=%llu changed=%zu bg=%zu rear_source_writes=%llu rear_reflection_writes=%llu clipped_rear_source=%llu clipped_rear_reflection=%llu full_reflection_hit=%llu exact_depth_repeat yes\n",k,full.tris,(unsigned long long)full.stats.writes,changed,bg,(unsigned long long)full.stats.rearSource,(unsigned long long)full.stats.rearReflection,(unsigned long long)clipped.stats.rearSource,(unsigned long long)clipped.stats.rearReflection,(unsigned long long)full.stats.hit);
 if(argc>3){printf("P6\n%d %d\n255\n",f->width,f->height*2);for(const Result*q:{&clipped,&full})for(auto px:q->rgb){unsigned char rgb[3]={(unsigned char)px,(unsigned char)(px>>8),(unsigned char)(px>>16)};fwrite(rgb,1,3,stdout);}}
}
