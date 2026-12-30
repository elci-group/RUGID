#include "render.hpp"
#include <cassert>
#include <fstream>
#include <zlib.h>
#include <chrono>
double now(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
struct Vertex{float x,y,z,nx,ny,nz,u,v,ou,ov;};struct Triangle{uint32_t slot,fixed;Vertex v[3];};static_assert(sizeof(Triangle)==128);
uint64_t h(const void*p,size_t n){uint64_t a=1469598103934665603ull;auto b=(const unsigned char*)p;for(size_t i=0;i<n;i++)a=(a^b[i])*1099511628211ull;return a;}
void ppm(Frame&f,const std::string&path){gzFile o=gzopen(path.c_str(),"wb6");assert(o);std::string hdr="P6\n"+std::to_string(f.width)+" "+std::to_string(f.height)+"\n255\n";assert(gzwrite(o,hdr.data(),hdr.size())==int(hdr.size()));std::vector<unsigned char> row(f.width*3);for(int y=0;y<f.height;y++){for(int x=0;x<f.width;x++){auto q=f.image[y*f.width+x];row[x*3]=q;row[x*3+1]=q>>8;row[x*3+2]=q>>16;}assert(gzwrite(o,row.data(),row.size())==int(row.size()));}assert(gzclose(o)==Z_OK);}
struct Result{std::vector<unsigned> rgb;std::vector<float> depth;std::vector<uint8_t> mask;uint64_t samples;size_t bins;};
int main(int argc,char**argv){
 assert(argc==4);unsigned who=atoi(argv[1]);assert(who<10&&teef_human::load());gzFile in=gzopen(argv[2],"rb");assert(in);char m[8];uint32_t nl;assert(gzread(in,m,8)==8&&!memcmp(m,"CHRUV002",8)&&gzread(in,&nl,4)==4&&nl==3);
 auto w=std::make_unique<Park>();auto f=std::make_unique<Frame>(*w,Frame::DistrictProbeTag{});f->resolution(1);f->useLuminar=true;assert(f->enableHumanTexmat(true));const auto&p=teef_human::population[who];
 for(unsigned l=0;l<3;l++){
  uint32_t n;assert(gzread(in,&n,4)==4&&n>0&&n<=180000);std::vector<Triangle> tt(n);assert(gzread(in,tt.data(),n*sizeof(Triangle))==int(n*sizeof(Triangle)));size_t repaired=0;float height=0;
  for(auto&t:tt){assert(t.fixed<=1&&t.slot<p.mats.size());repaired+=t.fixed;for(auto&v:t.v){assert(std::isfinite(v.x+v.y+v.z+v.nx+v.ny+v.nz+v.u+v.v+v.ou+v.ov));height=max(height,v.y);}if(t.fixed){auto&a=t.v[0];auto&b=t.v[1];auto&c=t.v[2];assert(fabsf((b.ou-a.ou)*(c.ov-a.ov)-(b.ov-a.ov)*(c.ou-a.ou))>1e-10f);}}
  const float aim=l==0?height-.13f:height*.52f;V target{0,aim,0.f};V eye=target+V{.17f,l==0?.015f:.03f,l==0?.75f:(l==1?3.4f:9.f)};f->eye=eye;f->forward=(target-eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=650;f->t=12;f->wet=0;f->fogRamp=0;f->brixtonMode=false;f->useCharacterShadows=false;V light=target+V{.65f,.55f,1.3f};f->regionalLights.clear();f->regionalLights.push_back({light,8.f});
  const auto bg=std::vector<unsigned>(f->width*f->height,pack({40,47,58}));
  auto render=[&](bool on,bool fix){
   f->tris.clear();for(auto&b:f->bins)b.clear();f->image=bg;f->depth.assign(bg.size(),0);f->characterUVProbeMask.assign(bg.size(),0);for(auto&b:f->humanSamples)b.fill(0);for(auto&b:f->humanLayerReads)b.fill(0);
   f->useLuminar=true;assert(f->enableHumanTexmat(on));
   for(auto&t:tt){
    auto point=[&](int i){auto&v=t.v[i];V pos{v.x,v.y,v.z};V normal=V{v.nx,v.ny,v.nz}.normal();float illum=.58f+.42f*clamp(normal.dot((light-pos).normal()));auto col=p.mats[t.slot].tint*illum;return Point{f->camera(pos),v.u,v.v,col,v.ou,v.ov,bool(fix&&t.fixed)};};
    const int tex=teef_human::TEX+who*128+t.slot;f->tri(point(0),point(1),point(2),tex);
   }
   size_t submitted=f->tris.size();f->raster();uint64_t samples=0;for(unsigned r=0;r<human_texmat::Count;r++){uint64_t a=0,b=0;for(auto&k:f->humanSamples)a+=k[r];for(auto&k:f->humanLayerReads)b+=k[r];assert(b==2*a);samples+=a;}
   return Result{f->image,f->depth,f->characterUVProbeMask,samples,submitted};
  };
  auto off=render(false,false),offFix=render(false,true),old=render(true,false),fixed=render(true,true),repeat=render(true,true);
  assert(off.rgb==offFix.rgb&&off.depth==offFix.depth&&off.depth==old.depth&&old.depth==fixed.depth&&fixed.rgb==repeat.rgb&&fixed.depth==repeat.depth&&fixed.mask==repeat.mask);assert(off.samples==0&&offFix.samples==0&&fixed.samples>0);
  uint64_t updates=0,mask=0,lit=0,visible=0;for(size_t i=0;i<bg.size();i++){if(fixed.mask[i])++mask;if(fixed.rgb[i]!=old.rgb[i]){assert(fixed.mask[i]);++updates;}if(fixed.rgb[i]!=off.rgb[i]){assert(fixed.depth[i]>0);++lit;}if(fixed.depth[i]>0)++visible;}
  printf("H%02u LOD%u tris=%u repaired=%zu bins=%zu visible=%llu repairedVisible=%llu repairDelta=%llu texmatDelta=%llu samples=%llu depth=%016llx RGB=%016llx offRepeat=exact onRepeat=exact\n",who+1,l,n,repaired,fixed.bins,(unsigned long long)visible,(unsigned long long)mask,(unsigned long long)updates,(unsigned long long)lit,(unsigned long long)fixed.samples,(unsigned long long)h(fixed.depth.data(),fixed.depth.size()*4),(unsigned long long)h(fixed.rgb.data(),fixed.rgb.size()*4));
  if(l==0){ppm(*f,std::string(argv[3])+"-fix.ppm.gz");f->image=old.rgb;ppm(*f,std::string(argv[3])+"-old.ppm.gz");f->image=off.rgb;ppm(*f,std::string(argv[3])+"-off.ppm.gz");}
 }
 char end;assert(gzread(in,&end,1)==0&&gzclose(in)==Z_OK);
}
