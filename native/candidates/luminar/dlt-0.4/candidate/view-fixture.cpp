#include "render-piccadilly.hpp"
#include "luminar-unified.hpp"
#include "luminar-direction.hpp"
#include "luminar-view.hpp"
#include <cassert>
#include <fstream>
#include <chrono>
#include <iostream>
#include <iomanip>
using namespace luminar_unified;
double now(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
V vv(Dir x){return {float(x.x),float(x.y),float(x.z)};}V vv(RGB x){return {float(x.r),float(x.g),float(x.b)};}
void ppm(Frame&f,const char* name){std::ofstream out(name,std::ios::binary);out<<"P6\n"<<f.width<<" "<<f.height<<"\n255\n";for(auto x:f.image){unsigned char a[3]={(unsigned char)x,(unsigned char)(x>>8),(unsigned char)(x>>16)};out.write((char*)a,3);}assert(out.good());}
#include "unified-room.hpp"

double near(RGB a,RGB b){return std::max({std::abs(a.r-b.r),std::abs(a.g-b.g),std::abs(a.b-b.b)});}
double diff(const Field&f,const Field&g,uint64_t a,uint64_t b){assert(f.output(a).size()==g.output(b).size());double v=0;for(size_t j=0;j<f.output(a).size();j++)v=std::max(v,near(f.output(a)[j],g.output(b)[j]));return v;}
size_t pixels(const std::vector<U>&a,const std::vector<U>&b){size_t n=0;for(size_t i=0;i<a.size();i++)n+=a[i]!=b[i];return n;}
void ledger(const Field&f,uint64_t generation,bool mixed){
 RGB arriveDR{},arriveRD{},arriveDT{},arriveTD{};
 for(unsigned i=0;i<f.responses(generation).size();i++){
  auto& l=f.responses(generation)[i].ledger;auto e=l.escaped+l.absorbed+l.diffuse+l.truncated;double err=near(e,{1,1,1});assert(err<2e-9);if(mixed)assert(l.diffuse.peak()==0);
  arriveDR=arriveDR+l.transitions[2][0];arriveRD=arriveRD+l.transitions[0][2];arriveDT=arriveDT+l.transitions[2][1];arriveTD=arriveTD+l.transitions[1][2];
  std::cout<<"source "<<i<<" rays "<<l.rays<<" hits "<<l.hits<<" spec "<<l.reflected<<" transmit "<<l.transmitted<<" diffuse_rays "<<l.diffuseRays<<" energy_error "<<err<<" diffuse_removed "<<l.diffuse.r<<" escaped "<<l.escaped.r<<" absorbed "<<l.absorbed.r<<" truncated "<<l.truncated.r<<" launched_D "<<l.diffuseLaunched.r<<" arrival_masks ";for(auto x:l.arrivals)std::cout<<x.r<<"/";std::cout<<" records "<<f.responses(generation)[i].coefficients.size()<<"\n";
 }
 std::cout<<"arrivals_after_DR "<<arriveDR.r<<" RD "<<arriveRD.r<<" DT "<<arriveDT.r<<" TD "<<arriveTD.r<<"\n";
 if(mixed)assert(arriveDR.peak()>0&&arriveRD.peak()>0&&arriveDT.peak()>0&&arriveTD.peak()>0);
}
struct ViewAdapter {
 const luminar_view::Snapshot& s;
 struct Slot{uint64_t pixels=0,rays=0,reflected=0,transmitted=0,positiveR=0,positiveT=0,mirrorPositive=0,glassPositive=0;std::array<uint64_t,14> hits{};};
 mutable std::array<Slot,1440> slots{};
 static V query(const void* ctx,V eye,int i,float u,float v,int band){
  auto& a=*static_cast<const ViewAdapter*>(ctx);luminar_view::Stats st;
  auto x=a.s.at(unsigned(i),u,v,{eye.x,eye.y,eye.z},st);
  auto& sl=a.slots.at(band);++sl.pixels;sl.rays+=st.rays;sl.reflected+=st.reflected;sl.transmitted+=st.transmitted;sl.positiveR+=st.primaryReflection.peak()>1e-6;sl.positiveT+=st.primaryTransmission.peak()>1e-6;sl.mirrorPositive+=(i==0||i==1)&&st.primaryReflection.peak()>1e-6;sl.glassPositive+=(i>=2&&i<=7)&&st.primaryTransmission.peak()>1e-6;++sl.hits.at(i);
  return {Frame::dltOutput(float(x.r)),Frame::dltOutput(float(x.g)),Frame::dltOutput(float(x.b))};
 }
};
int main(){
 std::cout<<std::setprecision(12);Room r;Config c;c.depth=4;c.diffuseSamples=4;c.cutoff=1e-9;c.maxRays=8000000;c.maxRecords=300000;Field u;assert(u.bake(r.panels,r.beams,c,10));
 luminar_view::Snapshot snapshot(u,10);ViewAdapter adapter{snapshot};
 auto park=std::make_unique<Park>();auto frame=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});frame->resolution(1);assert(frame->texmatBank.enabled());frame->focus=frame->width*.78f;frame->t=18;frame->wet=0;frame->fogRamp=0;frame->routeDusk=false;frame->brixtonTransport=false;frame->brixtonMode=true;frame->useLuminar=true;
 frame->cameraOptics=&ViewAdapter::query;frame->cameraOpticsState=&adapter;
 auto render=[&](const char* label,const Room& r,const Field& field,uint64_t gen,int mode){
  auto& F=*frame;F.tris.clear();for(auto& b:F.bins)b.clear();F.texmatShaded.fill(0);F.dltPixels.fill(0);F.depth.assign(F.width*F.height,0);F.image.assign(F.width*F.height,pack(V{19,23,31}));F.dltMode=mode;F.dltReceivers.assign(r.panels.size(),{});
  adapter.slots={};double t=now();
  for(unsigned i=0;i<r.panels.size();i++){auto& p=r.panels[i];unsigned N=p.grid;
   auto point=[&](unsigned x,unsigned y){double X=double(x)/N,Y=double(y)/N;RGB L{};for(unsigned b=0;b<8;b++)L=L+field.irradiance(i,x,y,b,gen);return Point{F.camera(vv(p.p+p.u*X+p.v*Y)),float(X*len(p.u)),float(Y*len(p.v)),vv(L)};};
   for(unsigned y=0;y<N;y++)for(unsigned x=0;x<N;x++){auto a=point(x,y),b=point(x+1,y),c=point(x+1,y+1),d=point(x,y+1);int role=Frame::DIESEL_FIRST+r.roles[i]-66;F.tri(a,b,c,role,.03f,int(i),r.tint[i]);F.tri(a,c,d,role,.03f,int(i),r.tint[i]);}
  }F.raster();ppm(F,label);uint64_t writes=0;for(auto x:F.dltPixels)writes+=x;assert(writes>10000);ViewAdapter::Slot total{};for(auto& s:adapter.slots){total.pixels+=s.pixels;total.rays+=s.rays;total.reflected+=s.reflected;total.transmitted+=s.transmitted;total.positiveR+=s.positiveR;total.positiveT+=s.positiveT;total.mirrorPositive+=s.mirrorPositive;total.glassPositive+=s.glassPositive;for(unsigned i=0;i<14;i++)total.hits[i]+=s.hits[i];}
  if(mode==3){assert(total.pixels==writes&&total.rays>=writes);assert(total.reflected>0&&total.transmitted>0&&total.mirrorPositive>0&&total.glassPositive>0);}else assert(total.pixels==0);
  std::cout<<label<<" triangles "<<F.tris.size()<<" writes "<<writes<<" query_pixels "<<total.pixels<<" camera_segments "<<total.rays<<" reflection_branches "<<total.reflected<<" transmission_branches "<<total.transmitted<<" positive_R "<<total.positiveR<<" positive_T "<<total.positiveT<<" mirror_positive_R "<<total.mirrorPositive<<" glass_positive_T "<<total.glassPositive<<" query_ms "<<(now()-t)*1000<<" camera_receivers ";for(auto n:total.hits)std::cout<<n<<"/";std::cout<<"\n";
  return F.image;
 };
 auto pose=[&](V eye,V target){frame->eye=eye;frame->forward=(target-eye).normal();frame->right=frame->forward.side().normal();frame->up=cross(frame->right,frame->forward).normal();};
 pose({0,8,-14},{0,1.8f,1.5f});auto baseA=render("oldA.ppm",r,u,10,2);auto viewA=render("viewA.ppm",r,u,10,3);
 assert(pixels(baseA,viewA)>10000);assert(render("repeatA.ppm",r,u,10,3)==viewA);assert(render("disabledA.ppm",r,u,10,2)==baseA);
 pose({-5,3.5f,-9.0f},{-2.5f,1.65f,1.2f});auto baseB=render("oldB.ppm",r,u,10,2);auto viewB=render("viewB.ppm",r,u,10,3);
 assert(pixels(baseB,viewB)>10000);assert(render("repeatB.ppm",r,u,10,3)==viewB);
 std::cout<<"changed_A "<<pixels(baseA,viewA)<<" changed_B "<<pixels(baseB,viewB)<<" source_rays "<<u.traceRays<<" snapshot_bytes "<<snapshot.incidentBytes()<<" max_radiance "<<snapshot.bound()<<" exact_repeat_and_opt_out yes\n";
}
