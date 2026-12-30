#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-adapter.hpp"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <iostream>
double now(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
ri::P intent(int t){if(t<60||t>=480)return {};if(t<200)return {0,0,1.05};if(t<340)return {.85,0,.6};return {1.,0,0};}
int main(){
 assert(teef_human::load());auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});f->resolution(1);assert(f->width==1280&&f->height==720);f->useLuminar=true;assert(f->enableHumanTexmat(true));
 unsigned who=8;ri::Gait g(ri::profiles[who],[](double,double){return 0.;});g.reset();std::vector<unsigned char> data(f->width*f->height*3);
 FILE* pipe=popen("ffmpeg -v error -y -f rawvideo -pix_fmt rgb24 -s 1280x720 -r 24 -i - -an -c:v libx264 -pix_fmt yuv420p -preset fast -crf 21 -movflags +faststart RUGID-Movement-Intimation-720p.mp4","w");assert(pipe);
 unsigned frames=0;uint64_t samples=0;
 for(int t=0;t<600;t++){
  auto s=g.step({intent(t)},1./60.);if(t!=0&&(t*24/60)==((t-1)*24/60))continue;
  auto p=ordinaryPose(s,who);f->tris.clear();for(auto&b:f->bins)b.clear();f->image.assign(f->width*f->height,pack({48,55,62}));f->depth.assign(f->image.size(),0);f->texmatShaded.fill(0);for(auto&b:f->humanSamples)b.fill(0);for(auto&b:f->humanLayerReads)b.fill(0);
  V focus=p.root+Y*.91f;f->eye=focus+V{2.1f,.5f,2.35f};f->forward=(focus-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=820;f->useLuminar=true;f->brixtonMode=false;f->useCharacterShadows=false;f->fogRamp=0;f->wet=0;f->t=12.f;f->regionalLights={{focus+V{2,3,1},7.f}};
  // Track the camera, not the ground: tiles are fixed to world coordinates.
  int ix=int(floorf(p.root.x*2)),iz=int(floorf(p.root.z*2));
  for(int z=iz-8;z<=iz+8;z++)for(int x=ix-8;x<=ix+8;x++){float X=x*.5f,Z=z*.5f;V col=((z+x)&1)?V{73,85,90}:V{88,99,103};f->face({X,0,Z},{X+.5f,0,Z},{X+.5f,0,Z+.5f},{X,0,Z+.5f},col);}
  teef_human::draw(*f,p,who,true);
  for(int k=0;k<2;k++)if(s.state.feet[k].planted){auto a=rv(s.state.feet[k].anchor);a.y=.002f;float w=.065f;V c{k==0?30.f:160.f,200,185};f->face(a+V{-w,0,-w},a+V{w,0,-w},a+V{w,0,w},a+V{-w,0,w},c);}
  f->raster();uint64_t writes=0;for(auto&b:f->humanSamples)for(auto n:b)writes+=n;assert(writes>0);samples+=writes;
  for(size_t i=0;i<f->image.size();i++){auto a=f->image[i];data[3*i]=a;data[3*i+1]=a>>8;data[3*i+2]=a>>16;}
  assert(fwrite(data.data(),1,data.size(),pipe)==data.size());frames++;
 }
 assert(pclose(pipe)==0&&frames==240);printf("native frames=%u samples=%llu resolution=%dx%d silent=1\n",frames,(unsigned long long)samples,f->width,f->height);
}
