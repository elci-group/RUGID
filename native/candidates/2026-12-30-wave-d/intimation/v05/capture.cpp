#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-adapter.hpp"
#include "adapter04.inc"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <iostream>
double now(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
ri::P intent(int t){if(t<14||t>=324)return {};double angle=t<145?0:std::min(1.22,(t-145)*.014);return {1.25*sin(angle),0,1.25*cos(angle)};}
int main(){
 assert(teef_human::load());auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});f->resolution(1);assert(f->width==1280&&f->height==720);f->useLuminar=true;assert(f->enableHumanTexmat(true));
 unsigned who=8;ri::Gait g(ri::profiles[who],[](double,double){return 0.;});g.reset();std::vector<unsigned char> data(f->width*f->height*3);
 FILE* pipe=popen("ffmpeg -v error -y -f rawvideo -pix_fmt rgb24 -s 1280x720 -r 24 -i - -vf \"drawbox=x=0:y=0:w=iw:h=45:c=0x152028:t=fill,drawbox=x=638:y=45:w=4:h=675:c=0x192831:t=fill,drawtext=text='0.4  /  PREVIOUS':x=22:y=12:fontsize=20:fontcolor=0xc3d0d5,drawtext=text='0.5  /  ROLLING CONTACT':x=662:y=12:fontsize=20:fontcolor=0x72e1bd,drawtext=text='DEV   /   PROFILE':x=22:y=h-30:fontsize=15:fontcolor=white:enable='lt(t,6)',drawtext=text='SIMONE   /   THREE-QUARTER':x=22:y=h-30:fontsize=15:fontcolor=white:enable='gte(t,6)'\" -an -c:v libx264 -pix_fmt yuv420p -preset fast -crf 21 -movflags +faststart RUGID-Walk-0.5-Comparison.mp4","w");assert(pipe);
 unsigned frames=0;uint64_t samples=0,shadowRays=0,shadowBlocked=0;
 for(int t=0;t<720;t++){
  if(t==360){who=3;g=ri::Gait(ri::profiles[who],[](double,double){return 0.;});g.reset();}
  auto s=g.step({intent(t%360)},1./60.);if(t!=0&&(t*24/60)==((t-1)*24/60))continue;
  for(int version=0;version<2;version++){auto p=version?ordinaryPose(s,who,who==3?1:0):ordinaryPose04(s,who);f->tris.clear();for(auto&b:f->bins)b.clear();f->image.assign(f->width*f->height,pack({48,55,62}));f->depth.assign(f->image.size(),0);f->texmatShaded.fill(0);for(auto&b:f->humanSamples)b.fill(0);for(auto&b:f->humanLayerReads)b.fill(0);
  V focus=p.root+Y*.91f;f->eye=focus+(who==8?V{3.05f,.10f,.12f}:V{1.95f,.18f,2.55f});f->forward=(focus-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=990;f->useLuminar=true;f->brixtonMode=false;f->useCharacterShadows=false;f->fogRamp=0;f->wet=0;f->t=12.f;f->regionalLights={{focus+V{2,3,1},7.f}};
  // Track the camera, not the ground: tiles are fixed to world coordinates.
  f->meshCollect=true;f->meshReceive=true;f->meshReceiverTex=Frame::DIESEL_FIRST;f->meshLight.begin();
  int ix=int(floorf(p.root.x*2)),iz=int(floorf(p.root.z*2));
  for(int z=iz-8;z<=iz+8;z++)for(int x=ix-8;x<=ix+8;x++){float X=x*.5f,Z=z*.5f;V col=((z+x)&1)?V{73,85,90}:V{88,99,103};f->face({X,0,Z},{X+.5f,0,Z},{X+.5f,0,Z+.5f},{X,0,Z+.5f},col,Frame::DIESEL_FIRST);}
  teef_human::draw(*f,p,who,true);
  f->meshCollect=false;assert(f->meshLight.build());V light=p.root+V{1.7f,4.1f,1.0f};
  assert(f->meshLight.bake(light,7.f,p.root.x-4.f,p.root.z-4.f,8.f,0.f,[](int tex,float u,float v){
   return !teef_human::surface(tex)||(teef_human::sample(tex,u,v)>>24)>=102;}));
  shadowRays+=f->meshLight.stats.rays;shadowBlocked+=f->meshLight.stats.blocked;
  
  f->raster();uint64_t writes=0;for(auto&b:f->humanSamples)for(auto n:b)writes+=n;assert(writes>0);samples+=writes;
  for(int y=0;y<720;y++)for(int x=0;x<640;x++){auto a=f->image[y*1280+x+320];size_t i=y*1280+x+640*version;data[3*i]=a;data[3*i+1]=a>>8;data[3*i+2]=a>>16;}
  }
  assert(fwrite(data.data(),1,data.size(),pipe)==data.size());frames++;
 }
 assert(pclose(pipe)==0&&frames==288&&shadowBlocked>0);printf("native mesh-floor shadow rays=%llu blocked=%llu\n",(unsigned long long)shadowRays,(unsigned long long)shadowBlocked);printf("native frames=%u samples=%llu resolution=%dx%d silent=1\n",frames,(unsigned long long)samples,f->width,f->height);
}
