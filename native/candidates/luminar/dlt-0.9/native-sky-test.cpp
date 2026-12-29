#include "render-piccadilly.hpp"
#include "luminar-view.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <cstring>
#include <chrono>
#include <zlib.h>
using namespace luminar_unified;
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
V vv(Dir x){return {float(x.x),float(x.y),float(x.z)};}V vv(RGB x){return {float(x.r),float(x.g),float(x.b)};}
#include "unified-room.hpp"
static V display(RGB x){return {Frame::dltOutput(float(x.r)),Frame::dltOutput(float(x.g)),Frame::dltOutput(float(x.b))};}
void ppm(const Frame&f,const char* name){gzFile z=gzopen(name,"wb6");assert(z);std::string h="P6\n"+std::to_string(f.width)+" "+std::to_string(f.height)+"\n255\n";assert(gzwrite(z,h.data(),h.size())==int(h.size()));std::vector<unsigned char> row(f.width*3);for(int y=0;y<f.height;y++){for(int x=0;x<f.width;x++){auto c=f.image[y*f.width+x];row[x*3]=c;row[x*3+1]=c>>8;row[x*3+2]=c>>16;}assert(gzwrite(z,row.data(),row.size())==int(row.size()));}assert(gzclose(z)==Z_OK);}
struct Adapter{const luminar_view::Snapshot* s;struct Slot{uint64_t pixels=0,source=0,sky=0,primary=0;};mutable std::array<Slot,1440> slots{};
 static V query(const void* ctx,V eye,int i,float u,float v,int band){auto&a=*static_cast<const Adapter*>(ctx);luminar_view::Stats st;auto r=a.s->at(unsigned(i),u,v,{eye.x,eye.y,eye.z},st);auto&s=a.slots.at(band);++s.pixels;s.source+=st.apertureHits>0;s.sky+=st.skyHits>0;s.primary+=st.first==UINT32_MAX&&st.apertureHits>0;return display(r);}
};
struct Result{std::vector<U> rgb;std::vector<float> depth;uint64_t primary=0,secondary=0,sky=0,backgroundSource=0,backgroundSky=0,backgroundAmbiguous=0;};
int main(){
 std::cout<<std::unitbuf;Room r;Config c;c.depth=4;c.diffuseSamples=4;c.cutoff=1e-9;c.maxRays=8000000;c.maxRecords=300000;c.apertureHalfAngle=.48;c.angularSamples=16;
 c.sidedIncident=true;c.sparseIncident=true;Field field;assert(field.bake(r.panels,r.beams,c,10));assert(field.packedIncident(10));
 luminar_view::Config config;config.apertureHalfAngle=.48;config.skyHorizon={.10,.14,.20};config.skyZenith={.03,.08,.24};config.skyGround={.015,.018,.023};
 luminar_view::SkyIncident sky(field,10,8,8,4000000);
 const auto& stats=sky.stats();
 assert(stats.geometryBlocked>0&&stats.apertureBlocked>0&&stats.escaped>0&&stats.rays==stats.geometryBlocked+stats.apertureBlocked+stats.escaped);
 luminar_view::Snapshot old(field,10,config),now(field,10,config,&sky);Adapter a{&old};
 std::cout<<"source_rays "<<field.traceRays<<" source_coeff_bytes "<<field.coefficientBytes(10)<<" incident_bytes "<<field.incidentBytes(10)
 <<" sky_nodes "<<stats.nodes<<" sky_rays "<<stats.rays<<" blocked_geometry "<<stats.geometryBlocked<<" blocked_aperture "<<stats.apertureBlocked<<" escaped "<<stats.escaped
 <<" sky_transfer_bytes "<<sky.bytes()<<" snapshot_before "<<old.incidentAllocatedBytes()<<" after "<<now.incidentAllocatedBytes()<<"\n";
 assert(field.traceRays==1664407&&field.coefficientBytes(10)==4248208&&field.incidentBytes(10)==3036544);
 auto park=std::make_unique<Park>();auto frame=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});auto&F=*frame;F.resolution(1);assert(F.texmatBank.enabled());F.focus=F.width*.78f;F.t=18;F.wet=0;F.fogRamp=0;F.routeDusk=false;F.brixtonTransport=false;F.brixtonMode=true;F.useLuminar=true;F.cameraOptics=&Adapter::query;F.cameraOpticsState=&a;
 auto pose=[&](V eye,V target){F.eye=eye;F.forward=(target-eye).normal();F.right=F.forward.side().normal();F.up=cross(F.right,F.forward).normal();};
 auto render=[&](const luminar_view::Snapshot& s,const Field& field,bool background,int mode){
 a.s=&s;a.slots={};F.tris.clear();for(auto& b:F.bins)b.clear();F.texmatShaded.fill(0);F.dltPixels.fill(0);F.depth.assign(F.width*F.height,0);F.image.assign(F.width*F.height,pack(V{19,23,31}));F.dltMode=mode;F.dltReceivers.assign(r.panels.size(),{});
 for(unsigned i=0;i<r.panels.size();i++){auto&p=r.panels[i];unsigned N=p.grid;auto point=[&](unsigned x,unsigned y){double X=double(x)/N,Y=double(y)/N;RGB L{};for(unsigned b=0;b<8;b++)L=L+field.irradiance(i,x,y,b,10);return Point{F.camera(vv(p.p+p.u*X+p.v*Y)),float(X*len(p.u)),float(Y*len(p.v)),vv(L)};};for(unsigned y=0;y<N;y++)for(unsigned x=0;x<N;x++){auto p0=point(x,y),p1=point(x+1,y),p2=point(x+1,y+1),p3=point(x,y+1);int role=Frame::DIESEL_FIRST+r.roles[i]-66;F.tri(p0,p1,p2,role,.03f,int(i),r.tint[i]);F.tri(p0,p2,p3,role,.03f,int(i),r.tint[i]);}}
 F.raster();Result re;for(auto&x:a.slots){re.primary+=x.primary;re.secondary+=x.source-x.primary;re.sky+=x.sky;}
 if(background)for(int y=0;y<F.height;y++)for(int x=0;x<F.width;x++){size_t i=y*F.width+x;if(F.depth[i]!=0)continue;
  V d=F.forward+F.right*((x+.5f-F.cx)/F.focus)-F.up*((y+.5f-F.cy)/F.focus);luminar_view::Stats st;RGB L=s.trace({F.eye.x,F.eye.y,F.eye.z},{d.x,d.y,d.z},st);
  if(st.first!=UINT32_MAX){++re.backgroundAmbiguous;continue;} // fail closed on ray/raster coverage disagreement
  F.image[i]=F.scenePixel(pack(display(L)));re.backgroundSource+=st.apertureHits>0;re.backgroundSky+=st.skyHits>0;
 }
 re.rgb=F.image;re.depth=F.depth;return re;
 };
 auto pair=[&](const char* id,V eye,V target){
 pose(eye,target);auto baseline=render(old,field,true,3);ppm(F,(std::string("legacy-")+id+".ppm.gz").c_str());
 auto replacement=render(now,field,true,3);ppm(F,(std::string("sky-")+id+".ppm.gz").c_str());
 assert(baseline.depth==replacement.depth);uint64_t geo=0,bg=0,darker=0;
 for(size_t i=0;i<baseline.rgb.size();i++)if(baseline.rgb[i]!=replacement.rgb[i]){if(replacement.depth[i]>0){geo++;for(unsigned sh:{0u,8u,16u})darker+=((baseline.rgb[i]>>sh)&255u)>((replacement.rgb[i]>>sh)&255u);}else bg++;}
 assert(geo>10000&&bg==0&&darker==0&&baseline.primary==replacement.primary&&baseline.secondary==replacement.secondary&&baseline.sky==replacement.sky&&baseline.backgroundSource==replacement.backgroundSource&&baseline.backgroundSky==replacement.backgroundSky&&baseline.backgroundAmbiguous==replacement.backgroundAmbiguous);
 auto repeat=render(now,field,true,3);assert(repeat.rgb==replacement.rgb&&repeat.depth==replacement.depth);
 std::cout<<"pose "<<id<<" geometry_changed "<<geo<<" background_changed "<<bg<<" darker_channels "<<darker<<" secondary_aperture "<<replacement.secondary<<" sky_on_geometry "<<replacement.sky<<" exact_depth_and_repeat yes\n";};
 pair("A",{0,8,-14},{0,1.8f,1.5f});
 pair("B",{0,4,11},{0,1.4f,2.6f});
}
