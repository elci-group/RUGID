#ifndef RENDER_HEADER
#define RENDER_HEADER "render-piccadilly.hpp"
#endif
#include RENDER_HEADER
#include "scene.hpp"
#include <cassert>
#include <memory>
#include <cstdio>
double now(){return 0;}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
int main(int argc,char**argv){
 auto ts=meshscope::readScene(argv[1]);auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});f->resolution(1);assert(f->texmatBank.enabled());
 double k=7*3.141592653589793/4.;f->eye={0,4.5,0};f->forward={float(cos(k)),0,float(sin(k))};f->right=f->forward.side();f->up={0,1,0};f->focus=f->width/(2*.95);f->useLuminar=true;f->brixtonMode=true;f->brixtonEmission.assign(f->image.size(),0);f->fogRamp=0;f->dltMode=0;
 f->image.assign(f->width*f->height,pack(V{19,23,31}));f->depth.assign(f->image.size(),0);
 for(auto&tr:ts){auto p=[&](int j){auto v=tr.p[j];return Point{f->camera({v.x,v.y,v.z}),v.u,v.v,V{float(tr.r),float(tr.g),float(tr.b)}};};f->tri(p(0),p(1),p(2),tr.role==77?Frame::SOLID:Frame::DIESEL_FIRST+tr.role-66,.03f);}
 f->raster();fwrite(f->image.data(),sizeof(U),f->image.size(),stdout);fwrite(f->depth.data(),sizeof(float),f->depth.size(),stdout);
}
