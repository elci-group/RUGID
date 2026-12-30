#include "render.hpp"
#include <fstream>
#include <cassert>
#include <iostream>
#include <chrono>
#include <memory>
#ifdef CANDIDATE
#include "clubrush.hpp"
#endif
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
struct Vertex{float x,y,z;uint8_t r,g,b,a;};
static_assert(sizeof(Vertex)==16);
static std::vector<uint8_t> read(const char* path){std::ifstream f(path,std::ios::binary);return {std::istreambuf_iterator<char>(f),std::istreambuf_iterator<char>()};}
template<class T> void write(const std::string&path,const std::vector<T>&v){std::ofstream o(path,std::ios::binary);o.write(reinterpret_cast<const char*>(v.data()),v.size()*sizeof(T));assert(o.good());}
int main(int argc,char**argv){
 assert(argc==7);auto raw=read(argv[1]);int view=atoi(argv[4]),mode=atoi(argv[5]);std::string path=argv[6];assert(raw.size()==39952*3*16);
 // All modes submit the exact shipped position/tint only. The private adapter
 // adds authored material UV and semantic role to same primitive.
 auto w=std::make_unique<Park>();auto f=std::make_unique<Frame>(*w,Frame::DistrictProbeTag{});f->resolution(1);
 bool luminar=mode!=3;
 f->useLuminar=luminar;f->t=12;f->wet=0;f->fogRamp=.015f;f->haze={137,153,164};
 V target=view==0?V{-.22f,1.0f,0}:view==1?V{.2035967f,2.0921000f,-.0711447f}:V{0.016f,.245f,.004f};
 V delta=view==0?V{1.0f,.65f,4.55f}:view==1?V{.22f,.14f,.26f}:V{.22f,.12f,.31f};
 V eye=target+delta;f->eye=eye;f->forward=(target-eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=f->width*1.03f;
 V src=target+(view==0?V{-1.2f,2.3f,2.5f}:V{-.12f,.18f,.20f});f->regionalLights.clear();f->regionalLights.push_back({src,1.f});
 std::vector<unsigned> bg(f->width*f->height,pack(V{53,62,73}));f->image=bg;f->depth.assign(bg.size(),0.f);f->texmatShaded.fill(0);
#ifdef CANDIDATE
 clubrush::Binding bound; bool binding=bound.load(argv[2],raw);bool bank=f->clubRushBank.load(argv[3]);f->useClubRushTexmat=mode==1||mode==3;f->useClubRushTexmat&=binding&&bank;f->clubRushMask.assign(bg.size(),0);
 if(mode==4){ // malformed validation-only, no activation
  printf("binding=%d bank=%d ready=%d records=%zu\n",binding,bank,f->clubRushBank.ready,bound.records.size());return (binding&&bank)?5:0;
 }
 printf("binding=%d bank=%d active=%d material_bytes=%zu record_bytes=%zu\n",binding,bank,f->clubRushActive(),f->clubRushBank.resident(),bound.records.size()*sizeof(clubrush::Role));
#endif
 auto start=std::chrono::steady_clock::now();
 auto submit=[&](bool targetObject,V offset){
  for(size_t i=0;i<raw.size()/48;i++){
   Vertex vv[3];memcpy(vv,raw.data()+i*48,48);
   V a{vv[0].x+offset.x,vv[0].y+offset.y,vv[0].z+offset.z},b{vv[1].x+offset.x,vv[1].y+offset.y,vv[1].z+offset.z},c{vv[2].x+offset.x,vv[2].y+offset.y,vv[2].z+offset.z};V n=cross(b-a,c-a).normal();
   V pp[]={a,b,c};Point p[3];
   for(int j=0;j<3;j++){
    float light=.74f+.32f*clamp(n.dot((src-pp[j]).normal()));
    p[j]=Point{f->camera(pp[j]),0,0,V{float(vv[j].r),float(vv[j].g),float(vv[j].b)}*light};
   }
#ifdef CANDIDATE
   if(targetObject){f->submitClubRush(p[0],p[1],p[2],bound.get(i));}
   else f->tri(p[0],p[1],p[2],Frame::SOLID,.03f);
#else
   f->tri(p[0],p[1],p[2],Frame::SOLID,.03f);
#endif
  }
 };
 // Surrounding same original flat mesh is deliberately NOT bound; visible
 // as left control clump. Draw depth-overlap diagnostic neutral surfaces.
 if(view==0)submit(false,V{-.91f,0,0});
 submit(true,V{});
 if(view==0){f->face({-.80f,0,.70f},{.80f,0,.70f},{.80f,0,-.70f},{-.80f,0,-.70f},{89,102,100});}
 V panel=target+delta*.38f+f->right*(view==0?.62f:.055f)-f->up*(view==0?.36f:.06f);
 const float pr=view==0?.105f:.021f;
 f->face(panel-f->right*pr-f->up*pr,panel+f->right*pr-f->up*pr,panel+f->right*pr+f->up*pr,panel-f->right*pr+f->up*pr,{162,154,139});
 // Numeric page 71 is deliberately reused by a historical stock receiver,
 // separate from the privately sourced club-rush page 71.
 V swatch=target+delta*.40f+f->right*(view==0?.75f:.065f)+f->up*(view==0?.30f:.070f);
 f->face(swatch-f->right*pr-f->up*pr,swatch+f->right*pr-f->up*pr,swatch+f->right*pr+f->up*pr,swatch-f->right*pr+f->up*pr,{151,160,175},Frame::DIESEL_FIRST+5,1.f,1.f,.03f);
 auto n=f->tris.size();f->raster();
 uint64_t stock=0;for(auto t:f->wheelSamples[5])stock+=t;printf("stock_role71_writes=%llu\n",(unsigned long long)stock);auto end=std::chrono::steady_clock::now();
 printf("view=%d mode=%d tris=%zu samples=%llu ms=%.2f size=%dx%d tri_bytes=%zu\n",view,mode,n,(unsigned long long)f->texmatPixels(),std::chrono::duration<double,std::milli>(end-start).count(),f->width,f->height,sizeof(Tri));
 std::vector<uint8_t> rgb(f->image.size()*3);
 for(size_t i=0;i<f->image.size();i++){auto p=f->image[i];rgb[i*3]=uint8_t(p);rgb[i*3+1]=uint8_t(p>>8);rgb[i*3+2]=uint8_t(p>>16);}
 write(path+".rgb",rgb);write(path+".dep",f->depth);
#ifdef CANDIDATE
 if(f->clubRushActive()){
  write(path+".mask",f->clubRushMask);
  for(unsigned r=0;r<7;r++){uint64_t sum=0;for(auto& arr:f->clubRushSamples)sum+=arr[r];printf("role%u=%llu ",r+71,(unsigned long long)sum);}puts("");
 }
#endif
}
