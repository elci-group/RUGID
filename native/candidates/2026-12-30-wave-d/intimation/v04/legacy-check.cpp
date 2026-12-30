#include <render.hpp>
#include <human-render.hpp>
#include <zlib.h>
#include <cassert>
#include <iostream>
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
int main(int argc,char**){assert(teef_human::load());auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});f->resolution(1);f->useLuminar=true;assert(f->enableHumanTexmat(true));
 for(unsigned who=0;who<10;who++)for(int mode=0;mode<2;mode++){
  const auto&S=teef_human::population[who].seg;teef_char::BodyPose p{};p.root={};p.right={1,0,0};p.up=Y;p.forward={0,0,1};p.pelvis={0,(S[4].a.y+S[25].a.y)*.5f,0};p.chest=p.pelvis+Y*.3f;p.neck=p.chest+Y*.15f;
  for(int si=0;si<2;si++){int j=1+21*si,k=S[j].a.x<0?0:1;for(int r=0;r<3;r++){p.arms[k][r]=S[j+r].a;p.legs[k][r]=S[j+3+r].a;}if(mode){p.arms[k][1].z+=.08f;p.arms[k][2].z+=.14f;p.legs[k][1].z+=.03f;}}
  f->tris.clear();for(auto&b:f->bins)b.clear();f->image.assign(f->width*f->height,pack({48,55,62}));f->depth.assign(f->image.size(),0);f->texmatShaded.fill(0);for(auto&b:f->humanSamples)b.fill(0);for(auto&b:f->humanLayerReads)b.fill(0);
  V focus=Y*.91f;f->eye=focus+V{2.5f,.35f,2.0f};f->forward=(focus-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=900;f->useLuminar=true;f->brixtonMode=false;f->useCharacterShadows=false;f->fogRamp=0;f->wet=0;f->t=12.f;f->regionalLights={{focus+V{2,3,1},7.f}};
  teef_human::draw(*f,p,who,true);f->raster();if(argc>1){fwrite(f->image.data(),sizeof(f->image[0]),f->image.size(),stdout);fwrite(f->depth.data(),sizeof(f->depth[0]),f->depth.size(),stdout);}else std::cout<<who<<","<<mode<<","<<crc32(0,(Bytef*)f->image.data(),f->image.size()*sizeof(f->image[0]))<<","<<crc32(0,(Bytef*)f->depth.data(),f->depth.size()*sizeof(f->depth[0]))<<"\n";
 }
}
