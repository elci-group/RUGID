#include <render.hpp>
#include <cassert>
#include <memory>
#include <numeric>
#include <array>
#include <cstdio>
#include <cerrno>
#include <iostream>
#include <cstring>
#include "furniture-material.hpp"
#ifdef BASELINE
#include "props-original.hpp"
#else
#include "props-candidate.hpp"
#endif
double now(){return 0;}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
struct Record{unsigned id;Prop p;};
template<class T> T rd(FILE*f){T v;assert(fread(&v,sizeof v,1,f)==1);return v;}
std::array<Record,7> load(Park&w,const char*path){
 FILE*f=fopen(path,"rb");assert(f);
 const int W=rd<int>(f),H=rd<int>(f),n=rd<int>(f),m=rd<int>(f);
 assert(W==MW&&H==MH&&n==3864&&m==11725);w.height.resize(NN);assert(fread(w.height.data(),2,NN,f)==NN);assert(!fseek(f,3L*NN,SEEK_CUR));
 for(int j=0;j<n;j++){(void)rd<int>(f);(void)rd<unsigned>(f);(void)rd<float>(f);int nn=rd<int>(f);assert(nn>0&&nn<10000&&!fseek(f,nn*8,SEEK_CUR));}
 std::array<Record,7> out{};std::array<unsigned,8> counts{};
 for(int i=0;i<m;i++){auto p=rd<Prop>(f);assert(p.k>=0&&p.k<8&&std::isfinite(p.x)&&std::isfinite(p.z)&&std::isfinite(p.angle)&&std::isfinite(p.h));++counts[p.k];if(p.k>=1&&p.k<=6&&out[p.k].id==0&&p.x>40&&p.x<MW-40&&p.z>40&&p.z<MH-40)out[p.k]={unsigned(i+1),p};}
 assert(fgetc(f)==EOF);fclose(f);
 assert((counts==std::array<unsigned,8>{3537,6475,640,296,517,20,40,200}));for(int k=1;k<=6;k++)assert(out[k].id!=0);return out;
}
void art(Frame&f,const char* extra,const char* original){
 FILE*g=fopen(extra,"rb");assert(g);
 for(int role:{16,17,18,21,28,30,33,37}){constexpr size_t n=512u*512;assert(fseek(g,long(size_t(role-15)*n*4),SEEK_SET)==0);auto&a=f.art[role][0];a.resize(n);assert(fread(a.data(),4,n,g)==n);f.mipChain(role,512);}
 fclose(g);g=fopen(original,"rb");assert(g);constexpr size_t n=1024u*1024;auto&a=f.art[4][0];a.resize(n);assert(!fseek(g,long(4*n*4),SEEK_SET)&&fread(a.data(),4,n,g)==n);fclose(g);f.mipChain(4,1024);
 f.useExtra=true;
}
uint64_t hash(const void* p,size_t n){auto*a=static_cast<const unsigned char*>(p);uint64_t h=14695981039346656037ull;for(size_t j=0;j<n;j++){h^=a[j];h*=1099511628211ull;}return h;}
template<class T> uint64_t hvec(const std::vector<T>&v){return hash(v.data(),v.size()*sizeof(T));}
struct Result{std::vector<U> rgb;std::vector<float> depth;size_t triangles;uint64_t samples;unsigned roles;size_t attributed;};
int main(int argc,char**argv){
 assert(argc>=4);auto w=std::make_unique<Park>();auto f=std::make_unique<Frame>(*w,Frame::DistrictProbeTag{});f->resolution(1);f->focus=f->width*.78f;f->wet=0;f->fogRamp=0;
 auto records=load(*w,argv[1]);art(*f,argv[2],argv[3]);
 f->useLuminar=true;f->useCharacterShadows=false;f->brixtonMode=false;f->brixtonTransport=false;
 const bool haveBank=f->texmatBank.enabled();
 // For each exact source-coordinate rep, two nearby real shape views.
 std::array<int,6> dims{1,2,3,4,5,6};
 unsigned seenRoles=0;uint64_t totalChanged=0,totalSamples=0,unrelatedDelta=0;std::vector<U> collage;const bool emitOff=argc>4&&std::strcmp(argv[4],"raw-off")==0;const bool rawOutput=emitOff||(argc>4&&std::strcmp(argv[4],"raw")==0);const bool review=argc>4&&!rawOutput;if(rawOutput)std::printf("FURNITURE_RAW_V1\n");
 constexpr int SW=320,SH=180;
 auto thumbnail=[&](const Result&r){
   for(int y=0;y<SH;y++)for(int x=0;x<SW;x++)collage.push_back(r.rgb[size_t(y*4)*f->width+x*4]);
 };
 for(int k:dims)for(int view=0;view<2;view++){
  const auto rec=records[k];const auto p=rec.p;V center=w->ground(p.pos());
  if(!w->props.empty()){auto prev=w->props[0];w->bins[int(prev.x/32)+(MW/32)*int(prev.z/32)].clear();}
  w->props.clear();w->props.push_back(p);auto& bucket=w->bins[int(p.x/32)+(MW/32)*int(p.z/32)];bucket.clear();bucket.push_back(0);
  V front=dir(p.angle),side=front.side();
  V offset=view==0?front*.82f+side*.57f:front*(-.62f)+side*.7846f;
  float distance=k==1?12.f:k==5?12.f:k==4?6.f:3.6f;
  float height=k==1?p.h*.63f:k==5?3.7f:k==4?2.1f:1.6f;
  float aim=k==1?p.h*.52f:k==5?.65f:.65f;
  f->eye=center+offset*distance+Y*height;
  const V look=center+Y*aim;
  f->forward=(look-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();
  f->regionalLights={{center+Y*(k==1?10.f:4.2f)+front*1.2f+side*1.1f,19.f}};
  auto render=[&](bool enable,bool light,bool extra,bool object,bool control){
   f->tris.clear();f->glow.clear();for(auto&b:f->bins)b.clear();f->texmatShaded.fill(0);f->image.assign(f->width*f->height,pack(V{60,70,80}));f->depth.assign(f->image.size(),0);
   f->useLuminar=light;f->useExtra=extra;
#ifndef BASELINE
   f->useFurnitureTexmat=enable;
#endif
   if(object)f->props();
#ifndef BASELINE
   assert(f->furnitureSubmit==teef_furniture::Role::None&&f->furnitureProp==0);
#endif
   // Same legacy page 16 used OUTSIDE exact prop role scope; must stay unmodified.
   if(control){V c=center+f->right*(distance*.46f)+Y*.5f;f->box(c,front*.3f,Y*.3f,side*.3f,{190,145,95},f->authored(16));}
   f->raster();unsigned roles=0;size_t attributed=0;
#ifndef BASELINE
   for(auto&t:f->tris)if(t.legacyFurniture!=teef_furniture::Role::None){assert(teef_furniture::valid(t.legacyFurniture,k));roles|=1u<<unsigned(t.legacyFurniture);++attributed;}
#endif
   return Result{f->image,f->depth,f->tris.size(),f->texmatPixels(),roles,attributed};
  };
  auto off=render(false,true,true,true,true),on=render(true,true,true,true,true),rep=render(true,true,true,true,true);
  assert(off.depth==on.depth&&on.depth==rep.depth&&on.rgb==rep.rgb&&off.triangles==on.triangles&&on.triangles==rep.triangles);
  auto independentOff=render(false,true,true,false,true),independentOn=render(true,true,true,false,true);
  assert(independentOff.rgb==independentOn.rgb&&independentOff.depth==independentOn.depth&&independentOn.samples==0);
  auto lightOff=render(false,false,true,true,true),lightOn=render(true,false,true,true,true);
  assert(lightOff.rgb==lightOn.rgb&&lightOff.depth==lightOn.depth&&lightOn.samples==0);
  auto rawOff=render(false,true,false,true,true),rawOn=render(true,true,false,true,true);
  assert(rawOff.depth==rawOn.depth&&rawOff.triangles==rawOn.triangles);
  uint64_t delta=0,bg=0,unrelated=0,rawDelta=0;
  for(size_t j=0;j<off.rgb.size();j++){
   if(off.rgb[j]!=on.rgb[j]){++delta;if(off.depth[j]==0)++bg;if(off.depth[j]==independentOff.depth[j])++unrelated;}
   rawDelta+=rawOff.rgb[j]!=rawOn.rgb[j];
  }
  assert(bg==0&&unrelated==0);
#ifndef BASELINE
  if(haveBank){assert(delta>0&&on.samples>0&&on.attributed>0&&on.roles!=0&&rawDelta>0&&rawOn.samples>0);seenRoles|=on.roles;}
  else assert(delta==0&&on.samples==0&&on.attributed==0&&rawDelta==0);
#else
  assert(delta==0&&on.samples==0&&rawDelta==0);
#endif
  totalChanged+=delta;totalSamples+=on.samples;unrelatedDelta+=unrelated;
  std::fprintf(stderr,"class=%d record=%u view=%d triangles=%zu role_tri=%zu role_mask=%05x samples=%llu changed=%llu background=%llu unrelated=%llu fallback_changed=%llu off=%016llx on=%016llx depth=%016llx light_off=%016llx fallback_off=%016llx\n",k,rec.id,view,off.triangles,on.attributed,on.roles,(unsigned long long)on.samples,(unsigned long long)delta,(unsigned long long)bg,(unsigned long long)unrelated,(unsigned long long)rawDelta,(unsigned long long)hvec(off.rgb),(unsigned long long)hvec(on.rgb),(unsigned long long)hvec(off.depth),(unsigned long long)hvec(lightOff.rgb),(unsigned long long)hvec(rawOff.rgb));
  if(rawOutput){assert(std::fwrite((emitOff?off: on).rgb.data(),sizeof(U),on.rgb.size(),stdout)==on.rgb.size());}else if(view==0&&review){thumbnail(off);thumbnail(on);}
 }
 std::fprintf(stderr,"bank=%d total_delta=%llu total_samples=%llu unrelated_changed=%llu role_union=%05x\n",int(haveBank),(unsigned long long)totalChanged,(unsigned long long)totalSamples,(unsigned long long)unrelatedDelta,seenRoles);
 if(review){
  // Produce side-by-side pair per class, stacked six rows; no intermediate file.
  printf("P6\n%d %d\n255\n",SW*2,SH*6);
  for(int k=0;k<6;k++)for(int y=0;y<SH;y++)for(int side=0;side<2;side++)for(int x=0;x<SW;x++){
   auto px=collage[(k*2+side)*SW*SH+y*SW+x];unsigned char c[3]={static_cast<unsigned char>(px),static_cast<unsigned char>(px>>8),static_cast<unsigned char>(px>>16)};fwrite(c,1,3,stdout);
  }
 }
}
