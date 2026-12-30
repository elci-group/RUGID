#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include <profiles.hpp>
#include <native-sensory.hpp>
#include "retina.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iomanip>
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
using ri::P;
namespace rt=retina;
rt::Vec from(V p){return {p.x,p.y,p.z};}V to(rt::Vec p){return {float(p.x),float(p.y),float(p.z)};}
struct World{
 bool open=false,hideMutation=false;
 rt::Scene scene()const{
  rt::Scene w;w.add({1,{-5,-.15,-3},{5,0,8},{145,145,145},0});
  w.add({2,open?rt::Vec{1.6,.02,1.9}:rt::Vec{-.9,.02,1.9},open?rt::Vec{3.4,2.12,2.04}:rt::Vec{.9,2.12,2.04},{212,116,44},0});
  w.add({hideMutation?905u:3u,{-.29,.80,4.15},{.29,1.40,4.65},hideMutation?rt::Color{38,216,73}:rt::Color{31,84,234},0});
  // A pedestal supports the target. Its exact native geometry is shared by
  // the ray scene and renderer; no invisible floor semantics for sensing.
  w.add({4,{-.29,.0,4.15},{.29,.80,4.65},{126,125,118},0});return w;
 }
 double floor(double x,double z)const{auto s=scene();double y=0;for(auto b:s.boxes)if(b.token!=1&&x>=b.lo.x&&x<=b.hi.x&&z>=b.lo.z&&z<=b.hi.z)y=std::max(y,b.hi.y);return y;}
};
struct Controller{
 // No scene, object position, token, occluder flag or hidden state access.
 // The only inputs are a perceptual packet and the actor's own position/tick.
 bool found=false;uint32_t tick=0;double confidence=0;unsigned rays=0;rt::Vec point{};uint32_t visibleToken=0;
 void accept(const rt::Frame&f){
  tick=f.tick;found=false;rays=0;confidence=0;visibleToken=0;
  for(auto q:rt::contextualize(f)){
   // The task intent is to approach an observed blue object. Color threshold
   // is fixed and does not compare the synthetic target's internal token.
   bool blue=q.rgb.b>=100&&q.rgb.b>1.4*q.rgb.r&&q.rgb.b>1.25*q.rgb.g;
   if(blue&&q.count>=3&&q.central>=2&&q.confidence>=.55&&(!found||confidence<q.confidence)){
    found=true;point=q.point;confidence=q.confidence;rays=q.count;visibleToken=q.token;
   }
  }
 }
 P command(P self,uint32_t current)const{
  if(!found||current<tick||current-tick>9)return {};
  P d{point.x-self.x,0,point.z-self.z};double n=d.flat();if(n<=1.04)return {};
  return d*(std::min(.78,std::max(.18,.9*(n-1.0)))/n);
 }
};
rt::Eye eyeFromNative(const teef_char::BodyPose&p){
 using teef_human::Quat;auto q=Quat::spin(Y,p.headYaw).then(Quat::spin({1,0,0},p.headPitch)).then(Quat::spin({0,0,1},p.headRoll));
 auto world=[&](V x){return p.right*x.x+p.up*x.y+p.forward*x.z;};
 // Actual source native head-point audit witness; not an anatomical pupil.
 V anchor=teef_human::walkAudit.headPoint+world(q.apply({0,0,.015f}));
 return rt::Eye(from(anchor),from(world(q.apply({0,0,1}))),from(world(q.apply({0,1,0}))));
}
void save(std::string name,const rt::Bytes&b){std::ofstream f(name,std::ios::binary);f.write((char*)b.data(),b.size());}
struct Screen{
 std::unique_ptr<Park> pk=std::make_unique<Park>();std::unique_ptr<Frame> f=std::make_unique<Frame>(*pk,Frame::DistrictProbeTag{});uint64_t rays=0,samples=0,frames=0,inputBytes=0,deltaBytes=0,imageChecks=0,pixelSamples=0;rt::Bytes previous;
 Screen(){f->resolution(1);f->useLuminar=true;assert(f->enableHumanTexmat(true));}
 void paint(World&w,const teef_char::BodyPose&p,const rt::Frame&view,int who,uint32_t tick,std::vector<unsigned char>&rgb){
  f->tris.clear();for(auto&b:f->bins)b.clear();f->image.assign(1280*720,pack({48,61,69}));f->depth.assign(f->image.size(),0);f->texmatShaded.fill(0);for(auto&b:f->humanSamples)b.fill(0);
  // Independent third-person review camera; it is not used for actor perception.
  V focus={.45f,.93f,2.30f};f->eye=focus+V{5.0f,3.0f,-5.8f};f->forward=(focus-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=970;f->cx=410;f->cy=360;
  f->brixtonMode=false;f->useCharacterShadows=false;f->fogRamp=0;f->wet=0;f->t=12;f->regionalLights={{focus+V{2,3,-2},7.f}};f->meshCollect=true;f->meshReceive=true;f->meshReceiverTex=Frame::DIESEL_FIRST;f->meshLight.begin();
  auto s=w.scene();for(int z=-6;z<16;z++)for(int x=-10;x<10;x++){float X=x*.5f,Z=z*.5f;V c{145,145,145};f->face({X,0,Z},{X+.5f,0,Z},{X+.5f,0,Z+.5f},{X,0,Z+.5f},c,Frame::DIESEL_FIRST);}
  for(auto b:s.boxes){if(b.token==1)continue;V c=to((b.lo+b.hi)*.5),h=to((b.hi-b.lo)*.5);f->box(c,{h.x,0,0},Y*h.y,{0,0,h.z},{float(b.color.r),float(b.color.g),float(b.color.b)});}
  teef_human::draw(*f,p,who,true);assert(teef_human::groundAudit.valid);f->meshCollect=false;assert(f->meshLight.build());assert(f->meshLight.bake(p.root+V{2,4.1f,-1},7.f,-5,-3,10,0,[](int tex,float u,float v){return !teef_human::surface(tex)||(teef_human::sample(tex,u,v)>>24)>=102;}));f->raster();rays+=f->meshLight.stats.rays;for(auto&b:f->humanSamples)for(auto x:b)samples+=x;for(size_t i=0;i<f->image.size();i++){auto a=f->image[i];rgb[3*i]=a;rgb[3*i+1]=a>>8;rgb[3*i+2]=a>>16;}
  // Losslessness concerns the actual input RGB8 bytes BEFORE review overlays.
  // Sampling the review camera demonstrates byte transport, not driver gaze.
  if(tick%30==0){auto record=rt::imageRGB(1280,720,rgb),transport=rt::delta(previous,record),restored=rt::applyDelta(previous,transport);assert(restored==record&&rt::imagePixels(restored,1280,720)==rgb);auto samples=rt::sampleImage(restored,1280,720);for(auto q:samples){size_t i=3*(size_t(q.y)*1280+q.x);assert(q.rgb.r==rgb[i]&&q.rgb.g==rgb[i+1]&&q.rgb.b==rgb[i+2]);pixelSamples++;}
   if(tick==120){std::ofstream im("native-rgb-samples.csv");im<<"angle_x,angle_y,zone,pixel_x,pixel_y,R,G,B,depth\n";for(auto q:samples)im<<q.dir.x<<','<<q.dir.y<<','<<int(q.dir.zone)<<','<<q.x<<','<<q.y<<','<<int(q.rgb.r)<<','<<int(q.rgb.g)<<','<<int(q.rgb.b)<<",unknown\n";}
   inputBytes+=rgb.size();deltaBytes+=transport.size();imageChecks++;previous=std::move(record);}
  // Actual 311 ray samples, dark gaps remain unsampled; no interpolated hidden
  // picture. The scene visible around the panel is review-only perspective.
  for(int y=145;y<570;y++)for(int x=824;x<1265;x++){size_t i=3*(y*1280+x);rgb[i]=14;rgb[i+1]=25;rgb[i+2]=32;}
  auto dot=[&](int x,int y,int n,rt::Color c){for(int a=-n;a<=n;a++)for(int b=-n;b<=n;b++)if(a*a+b*b<=n*n&&x+b>=824&&x+b<1265&&y+a>=145&&y+a<570){size_t i=3*((y+a)*1280+x+b);rgb[i]=c.r;rgb[i+1]=c.g;rgb[i+2]=c.b;}};
  // Three ring densities are intentionally distinguishable, points at their
  // actual selected angular coordinates. No pixels painted between dots.
  for(auto s:view.samples){int x=1045+int(s.dir.x*3.7),y=355-int(s.dir.y*5.1),r=s.dir.zone==0?3:s.dir.zone==1?5:6;dot(x,y,r,s.rgb);}
  for(int k=-5;k<=5;k++){dot(1045+k,355,0,{229,238,232});dot(1045,355+k,0,{229,238,232});}
  frames++;
 }
};
int main(int ac,char**av){
 assert(teef_human::load());int variant=ac>1?atoi(av[1]):1;bool media=ac>2;int who=8;
 World world;world.hideMutation=variant==2;ri::Floor floor=[&](double x,double z){return world.floor(x,z);};std::function<float(V)> field=[&](V p){return float(floor(p.x,p.z));};ri::GroundControl gp;gp.expected=floor;BalanceWalker walker(who,who%2,floor,gp,field);
 auto pk=std::make_unique<Park>();auto f=std::make_unique<Frame>(*pk,Frame::DistrictProbeTag{});f->eye={0,1,2};teef_human::contactAuditOnly=true;
 Controller c;std::unique_ptr<rt::Frame> sampled;rt::Bytes previous;uint64_t bytes=0,deltaBytes=0,rayTotal=0,hashes=0,nativeVerts=0,poses=0;int found=-1,begin=-1,arrive=-1,blockedMovement=0,collisions=0;double minClear=1e9,movementBefore=0,plantedSlip=0;auto old=walker.sample().state;std::vector<V> points;
 std::ofstream trace("trace-"+std::to_string(variant)+".csv");trace<<std::setprecision(10)<<"tick,panel_open,eye_x,eye_y,eye_z,blue_visible,visible_token,blue_samples,confidence,root_x,root_z,desired_speed,root_speed,packet_digest,min_clearance\n";
 std::unique_ptr<Screen>screen;std::vector<unsigned char>rgb;FILE*pipe=nullptr;if(media){screen=std::make_unique<Screen>();rgb.resize(1280*720*3);pipe=popen("ffmpeg -v error -y -f rawvideo -pix_fmt rgb24 -s 1280x720 -r 24 -i - -an -c:v libx264 -pix_fmt yuv420p -threads 2 -preset fast -crf 25 -movflags +faststart retina-native-raw.mp4","w");assert(pipe);}
 int duration=650;
 for(int t=0;t<duration;t++){
  if(variant==1&&t==120)world.open=true; // external observable occluder changed
  auto p=walker.pose();f->eye=p.root+V{0,1,2};points.clear();teef_human::taskSurfaceAudit=&points;teef_human::draw(*f,p,who,true);teef_human::taskSurfaceAudit=nullptr;assert(teef_human::groundAudit.valid&&points.size()==teef_human::population[who].lod[0].v.size());
  poses++;nativeVerts+=points.size();
  double minx=1e9,maxx=-1e9,minz=1e9,maxz=-1e9;for(auto v:points){minx=std::min(minx,double(v.x));maxx=std::max(maxx,double(v.x));minz=std::min(minz,double(v.z));maxz=std::max(maxz,double(v.z));}double clear=1e9;auto ss=world.scene();for(auto b:ss.boxes){if(b.token==1)continue;double dx=std::max({0.,minx-b.hi.x,b.lo.x-maxx}),dz=std::max({0.,minz-b.hi.z,b.lo.z-maxz});clear=std::min(clear,hypot(dx,dz));if(dx==0&&dz==0)collisions++;}minClear=std::min(minClear,clear);
  auto root=walker.sample().state.root;
  if(t%4==0){
   rt::Eye eye=eyeFromNative(p);auto frame=rt::observe(ss,eye,t,1);auto full=rt::canonical(frame),delta=rt::delta(previous,full);auto regenerated=rt::applyDelta(previous,delta);assert(regenerated==full);auto decoded=rt::decodeCanonical(regenerated);assert(rt::infPacket(frame)==rt::infPacket(decoded)); // consume replayed perception not the world
   c.accept(decoded);sampled=std::make_unique<rt::Frame>(std::move(decoded));hashes+=rt::digest(full);rayTotal+=sampled->samples.size();bytes+=full.size();deltaBytes+=delta.size();previous=std::move(full);
   if(c.found&&found<0)found=t;
   if(variant==1&&(t==116||t==120||t==360)){std::ofstream("native-inf-"+std::to_string(t)+".json")<<rt::infPacket(*sampled)<<'\n';save("native-packet-"+std::to_string(t)+".ret",previous);}
  }
  auto desire=c.command(root,t);if(desire.flat()>.05&&begin<0)begin=t;if(t<120||variant!=1){movementBefore=std::max(movementBefore,root.flat());if(desire.flat()>.0001)blockedMovement++;}
  if(variant==1&&begin>=0&&desire.flat()==0&&root.z>2.5&&arrive<0)arrive=t;
  auto st=walker.sample().state;for(int k=0;k<2;k++)if(st.feet[k].planted&&old.feet[k].planted)plantedSlip=std::max(plantedSlip,(st.feet[k].p-old.feet[k].p).len());old=st;
  trace<<t<<','<<world.open<<','<<sampled->eye.p.x<<','<<sampled->eye.p.y<<','<<sampled->eye.p.z<<','<<c.found<<','<<c.visibleToken<<','<<c.rays<<','<<c.confidence<<','<<root.x<<','<<root.z<<','<<desire.flat()<<','<<st.velocity.flat()<<','<<rt::digest(previous)<<','<<clear<<'\n';
  if(media&&(t==0||t*24/60!=(t-1)*24/60)){teef_human::contactAuditOnly=false;screen->paint(world,p,*sampled,who,t,rgb);assert(fwrite(rgb.data(),1,rgb.size(),pipe)==rgb.size());teef_human::contactAuditOnly=true;}
  walker.step({desire},1./60);
 }
 if(pipe)assert(pclose(pipe)==0);
 auto root=walker.sample().state.root;assert(!walker.rejected&&!collisions&&!blockedMovement);
 if(variant==1){assert(found==120&&begin==120&&arrive>0&&root.z>2.8&&root.z<3.4);}
 else {assert(found==-1&&begin==-1&&root.flat()<.001);}
 printf("variant=%d first_blue_observation=%d first_approach_command=%d arrival_hold=%d initial_or_blocked_root_displacement=%.9g final_root=(%.8f,%.8f) native_poses=%llu native_vertices=%llu AABB_overlap=%d minimum_clearance_m=%.9f rejected=%llu planted_slip_m=%.9f observation_rays=%llu canonical_bytes=%llu delta_bytes=%llu frame_digest_sum=%016llx capture_frames=%llu input_rgb_bytes=%llu input_delta_bytes=%llu exact_input_images=%llu exact_input_pixel_samples=%llu texmat_samples=%llu luminar_receiver_rays=%llu\n",variant,found,begin,arrive,movementBefore,root.x,root.z,(unsigned long long)poses,(unsigned long long)nativeVerts,collisions,minClear,(unsigned long long)walker.rejected,plantedSlip,(unsigned long long)rayTotal,(unsigned long long)bytes,(unsigned long long)deltaBytes,(unsigned long long)hashes,(unsigned long long)(screen?screen->frames:0),(unsigned long long)(screen?screen->inputBytes:0),(unsigned long long)(screen?screen->deltaBytes:0),(unsigned long long)(screen?screen->imageChecks:0),(unsigned long long)(screen?screen->pixelSamples:0),(unsigned long long)(screen?screen->samples:0),(unsigned long long)(screen?screen->rays:0));
}
