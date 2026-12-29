#include "render-piccadilly.hpp"
#include "shoulder-room.hpp"
#include <cassert>
#include <iostream>
#include <cstring>
#include <zlib.h>
using namespace shoulder_fixture;
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
V vv(Dir x){return {float(x.x),float(x.y),float(x.z)};}
static V display(RGB x){return {Frame::dltOutput(float(x.r)),Frame::dltOutput(float(x.g)),Frame::dltOutput(float(x.b))};}
void ppm(const Frame&f,const char* name){gzFile z=gzopen(name,"wb6");assert(z);std::string h="P6\n"+std::to_string(f.width)+" "+std::to_string(f.height)+"\n255\n";assert(gzwrite(z,h.data(),h.size())==int(h.size()));std::vector<unsigned char> row(f.width*3);for(int y=0;y<f.height;y++){for(int x=0;x<f.width;x++){auto c=f.image[y*f.width+x];row[x*3]=c;row[x*3+1]=c>>8;row[x*3+2]=c>>16;}assert(gzwrite(z,row.data(),row.size())==int(row.size()));}assert(gzclose(z)==Z_OK);}
struct Adapter {
 const FramePlan* plan=nullptr;struct Slot{uint64_t samples=0,rearSource=0,rearReflection=0,frontSource=0;};mutable std::array<Slot,1440> slots{};
 static V query(const void* ctx,V eye,int i,float u,float v,int band){(void)eye;auto&a=*static_cast<const Adapter*>(ctx);luminar_view::Stats st;RGB r=a.plan->at(uint64_t(i),u,v,st);auto&s=a.slots.at(band);++s.samples;
  if(st.firstSource!=UINT32_MAX){if(a.plan->sourceBehind(st.firstSource))++s.rearSource;else ++s.frontSource;}
  if(st.firstReflection!=UINT32_MAX&&a.plan->panelBehind(st.firstReflection))++s.rearReflection;
  return display(r);}
};
struct Result{std::vector<U> rgb;std::vector<float> depth;uint64_t rearSource=0,rearReflection=0,samples=0,frontSource=0;size_t triangles=0;};
int main(){
 std::cout<<std::unitbuf;Fixture r;World full(r.panels,r.sources,config(),view(),1);
 auto park=std::make_unique<Park>();auto frame=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});auto&F=*frame;F.resolution(1);assert(F.texmatBank.enabled());
 F.focus=F.width*.625f;F.t=18;F.wet=0;F.fogRamp=0;F.routeDusk=false;F.brixtonTransport=false;F.brixtonMode=true;F.useLuminar=true;Adapter a;F.cameraOptics=&Adapter::query;F.cameraOpticsState=&a;
 auto cam=cameraAt({0,1.5,0},{0,1.5,5},F.width/(2.*F.focus),F.height/(2.*F.focus));F.eye=vv(cam.eye);F.forward=vv(cam.forward);F.right=vv(cam.right);F.up=vv(cam.up);
 auto front=full.plan(cam);auto counts=front.counts();assert(counts.opticalPanels==6&&counts.rasterPanels==4&&counts.behindSources==3);
 std::vector<OwnedPanel> cp;std::vector<OwnedSource> cb;
 for(auto i:front.drawIndices())cp.push_back(r.panels[i]);for(auto&b:r.sources)if(cam.admits(b.beam.p,b.beam.u,b.beam.v))cb.push_back(b);
 World naive(cp,cb,config(),view(),1);auto clipped=naive.plan(cam);
 auto render=[&](const FramePlan& plan,const char* name,bool save){
  a.plan=&plan;a.slots={};F.tris.clear();for(auto& b:F.bins)b.clear();F.texmatShaded.fill(0);F.dltPixels.fill(0);F.depth.assign(F.width*F.height,0);F.image.assign(F.width*F.height,pack(V{19,23,31}));F.dltMode=3;F.dltReceivers.assign(107,{});
  for(unsigned i:plan.drawIndices()){auto& o=plan.drawPanel(i);auto&p=o.panel;unsigned N=p.grid;unsigned role=(o.id==102||o.id==103)?72:(o.id==104?71:68);V tint{180,184,176};auto point=[&](unsigned x,unsigned y){double X=double(x)/N,Y=double(y)/N;return Point{F.camera(vv(p.p+p.u*X+p.v*Y)),float(X*len(p.u)),float(Y*len(p.v)),V{1,1,1}};};for(unsigned y=0;y<N;y++)for(unsigned x=0;x<N;x++){auto p0=point(x,y),p1=point(x+1,y),p2=point(x+1,y+1),p3=point(x,y+1);F.tri(p0,p1,p2,Frame::DIESEL_FIRST+role-66,.03f,int(o.id),tint);F.tri(p0,p2,p3,Frame::DIESEL_FIRST+role-66,.03f,int(o.id),tint);}}
  F.raster();Result z;z.rgb=F.image;z.depth=F.depth;z.triangles=F.tris.size();for(auto& x:a.slots){z.samples+=x.samples;z.rearSource+=x.rearSource;z.rearReflection+=x.rearReflection;z.frontSource+=x.frontSource;}assert(z.samples>10000&&F.texmatPixels()>0);if(save)ppm(F,name);return z;
 };
 auto old=render(clipped,"clipped.ppm.gz",true),now=render(front,"world.ppm.gz",true);assert(old.depth==now.depth&&old.triangles==now.triangles&&old.rearSource==0&&old.rearReflection==0&&now.rearSource>1000&&now.rearReflection>1000);
 auto differences=[](Result&a,Result&b){assert(a.depth==b.depth);uint64_t geo=0,bg=0;for(size_t i=0;i<a.rgb.size();i++)if(a.rgb[i]!=b.rgb[i]){if(a.depth[i]>0)++geo;else ++bg;}assert(bg==0);return geo;};
 auto delta=differences(old,now);assert(delta>10000);
 auto repeat=render(front,"",false);assert(repeat.rgb==now.rgb&&repeat.depth==now.depth);
 // The only moved geometry is behind the camera and never submitted to raster.
 assert(full.moveOpaque(106,{-.72,.55,-1.2},2));auto blocked=full.plan(cam);auto stop=render(blocked,"blocked.ppm.gz",true);assert(stop.triangles==now.triangles&&stop.rearSource<now.rearSource);auto blockDelta=differences(now,stop);assert(blockDelta>1000);
 assert(full.cue(201,{0,0,0}));auto noRed=full.plan(cam);auto dark=render(noRed,"cue-off.ppm.gz",true);auto cueDelta=differences(stop,dark);assert(cueDelta>1000);
 auto previous=render(front,"",false);assert(previous.rgb==now.rgb&&previous.depth==now.depth);
 // FramePlan rotates without touching world or camera snapshot; new raster list
 // changes, physical lighting field and camera-independent source cache do not.
 auto reversed=cameraAt({0,1.5,0},{0,1.5,-5},cam.tanHalfX,cam.tanHalfY);auto turn=full.plan(reversed);
 assert(turn.snapshotIdentity()==noRed.snapshotIdentity()&&turn.drawIndices()!=noRed.drawIndices()&&full.snapshotBuilds()==3);
 std::cout<<"native samples "<<now.samples<<" submitted "<<now.triangles<<" world_panels "<<counts.opticalPanels<<" raster_panels "<<counts.rasterPanels<<" behind_sources "<<counts.behindSources<<"\n";
 std::cout<<"clipped_vs_world geometry_changed "<<delta<<" rear_source_writes "<<now.rearSource<<" rear_geometry_reflection_writes "<<now.rearReflection<<" blocked_rear_source_writes "<<stop.rearSource<<" blocker_geometry_changed "<<blockDelta<<" black_red_cue_changed "<<cueDelta<<" exact_depth_and_repeat historical_view yes\n";
}
