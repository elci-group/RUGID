#include "render.hpp"
#include <chrono>
#include <cassert>
#include <fstream>
#include <zlib.h>
double now(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
void ppm(Frame&f,const char*path){gzFile o=gzopen(path,"wb6");assert(o);std::string h="P6\n"+std::to_string(f.width)+" "+std::to_string(f.height)+"\n255\n";assert(gzwrite(o,h.data(),h.size())==int(h.size()));std::vector<unsigned char> row(f.width*3);for(int y=0;y<f.height;y++){for(int x=0;x<f.width;x++){auto q=f.image[y*f.width+x];row[x*3]=q;row[x*3+1]=q>>8;row[x*3+2]=q>>16;}assert(gzwrite(o,row.data(),row.size())==int(row.size()));}assert(gzclose(o)==Z_OK);}
struct Vertex{float x,y,z,u,v,nx,ny,nz,r,g,b;};
struct Triangle{uint32_t role;Vertex pts[3];};
static_assert(sizeof(Triangle)==136);
int main(int argc,char**argv){
 assert(argc==3);int mode=atoi(argv[2]);assert(mode>=0&&mode<=2);
 gzFile input=gzopen(argv[1],"rb");assert(input);char magic[8];uint32_t n=0;
 assert(gzread(input,magic,8)==8&&!memcmp(magic,"FXTRI02\0",8));assert(gzread(input,&n,4)==4&&n>1000&&n<1500000);
 std::vector<Triangle> tt(n);assert(gzread(input,tt.data(),sizeof(Triangle)*n)==int(sizeof(Triangle)*n));char extra;assert(gzread(input,&extra,1)==0);assert(gzclose(input)==Z_OK);
 auto w=std::make_unique<Park>();auto f=std::make_unique<Frame>(*w,Frame::DistrictProbeTag{});f->resolution(1);
 f->useLuminar=true;assert(f->texmatActive()&&f->texmatBank.tile(77));f->t=12;f->wet=0;f->fogRamp=0;f->haze={137,153,164};
 V min{1000,1000,1000},max{-1000,-1000,-1000};for(size_t ti=0;ti<tt.size();ti++)for(auto&v:tt[ti].pts){min.x=std::min(min.x,v.x);min.y=std::min(min.y,v.y);min.z=std::min(min.z,v.z);max.x=std::max(max.x,v.x);max.y=std::max(max.y,v.y);max.z=std::max(max.z,v.z);}
 V target=mode!=1?(min+max)*.5f:V{.1756f,.5749f,.1750f};V delta=mode==0?V{.35f,.20f,1.12f}:mode==2?V{.9f,.55f,3.2f}:V{.04f,.005f,.21f};
 V eye=target+delta;f->eye=eye;f->forward=(target-eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=f->width*(mode!=1?.64f:1.75f);
 V src=target+(mode!=1?V{-.50f,1.05f,1.05f}:V{-.035f,.055f,.075f});f->regionalLights.clear();f->regionalLights.push_back({src,1.f});
 auto bg=std::vector<unsigned>(f->width*f->height,pack(V{54,62,73}));std::vector<unsigned> prev;std::vector<float> prevDepth;
 for(int on=0;on<=1;on++){
  f->tris.clear();for(auto& bin:f->bins)bin.clear();f->image=bg;f->depth.assign(bg.size(),0.f);f->texmatShaded.fill(0);for(auto& q:f->wheelSamples)q.fill(0);f->useLuminar=on;
  auto start=now();for(auto&t:tt){
   assert(t.role>=71&&t.role<=77);auto v=[&](int i){return V{t.pts[i].x,t.pts[i].y,t.pts[i].z};};
   auto point=[&](int i){const auto&q=t.pts[i];V nn{q.nx,q.ny,q.nz};assert(fabsf(nn.dot(nn)-1.f)<.0001f);const float lum=.72f+.36f*clamp(nn.dot((src-v(i)).normal()));V tint=V{q.r,q.g,q.b}*lum;return Point{f->camera(v(i)),q.u,q.v,tint};};
   f->tri(point(0),point(1),point(2),Frame::DIESEL_FIRST+t.role-66,.03f);
  }
  f->raster();size_t non=0,delta=0;for(size_t j=0;j<bg.size();j++){non+=f->image[j]!=bg[j];if(on)delta+=f->image[j]!=prev[j];}
  printf("Luminar=%d triangles=%u submitted=%zu visible=%zu changed=%zu samples=%llu ms=%.2f\n",on,n,f->tris.size(),non,delta,(unsigned long long)f->texmatPixels(),(now()-start)*1000);
  assert(non>100);if(on){assert(delta>150&&f->texmatPixels()>800);assert(prevDepth==f->depth);}else assert(f->texmatPixels()==0);
  unsigned long long roles[12]={};for(int ri=0;ri<12;ri++)for(auto x:f->wheelSamples[ri])roles[ri]+=x;
  for(int i=5;i<12;i++)printf("role[%d]=%llu ",i+66,roles[i]);printf("\n");
  prevDepth=f->depth;
  ppm(*f,on?"on.ppm.gz":"off.ppm.gz");prev=f->image;
 }
}
