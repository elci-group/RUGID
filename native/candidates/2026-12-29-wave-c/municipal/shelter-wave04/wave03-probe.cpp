#include "render.hpp"
#include <memory>
#include <fstream>
#include <cassert>
#include <cstdio>
double now(){return 0;}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
struct Result{std::vector<U> image; std::vector<float> depth;};
Result run(Frame& f,bool bound,bool occlude=false){
 f.tris.clear();for(auto&bin:f.bins)bin.clear();f.image.assign(f.width*f.height,pack({120,130,140}));f.depth.assign(f.image.size(),0);
 // Exact authored A_STANDARD_2BAY_HALF_FULL panel location after preview
 // offset removal and y,z conversion. Display front = Blender Y .397.
 f.face({.155f,1.92f,.397f},{1.145f,1.92f,.397f},{1.145f,1.14f,.397f},{.155f,1.14f,.397f},{255,255,255},bound?Frame::MUNICIPAL_PANEL:Frame::SOLID);
 if(occlude) f.face({.35f,1.8f,.2f},{.75f,1.8f,.2f},{.75f,1.3f,.2f},{.35f,1.3f,.2f},{60,70,80});
 f.face({-1,2,1},{-.7f,2,1},{-.7f,1,1},{-1,1,1},{30,40,50});
 f.raster();return {f.image,f.depth};
}
std::vector<U> read(const char* p){std::vector<U> v(800*600);std::ifstream f(p,std::ios::binary);assert(f.read((char*)v.data(),v.size()*4));assert(f.peek()==EOF);return v;}
void ppm(const Result& a,Frame&f,const char* p){FILE*out=fopen(p,"wb");assert(out);fprintf(out,"P6\n%d %d\n255\n",f.width,f.height);for(auto x:a.image){unsigned char b[]={static_cast<unsigned char>(x),static_cast<unsigned char>(x>>8),static_cast<unsigned char>(x>>16)};fwrite(b,1,3,out);}fclose(out);}
int main(int argc,char**argv){
 assert(argc==4);auto park=std::make_unique<Park>();auto fp=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});Frame& f=*fp;
 f.resolution(0);f.focus=720;f.eye={.65f,1.53f,-1.3f};f.forward={0,0,1};f.right={1,0,0};f.up={0,1,0};f.fogRamp=0;
 auto& p=f.municipalPanel; p.admittedStop="490003314R";p.instance="fixture-A";p.revision="Wave02-reference";
 auto a=read(argv[1]),b=read(argv[2]);p.admittedContent=municipal::Panel::fingerprint(a);
 assert(!p.update(true,p.admittedStop,p.instance,p.revision,2,b));
 auto baseline=run(f,false);
 assert(!p.update(true,p.admittedStop,"wrong",p.revision,2,a));auto rejected=run(f,true);assert(rejected.image==baseline.image&&rejected.depth==baseline.depth);
 assert(!p.update(true,p.admittedStop,p.instance,p.revision,25,a));
 assert(p.update(true,p.admittedStop,p.instance,p.revision,24,a));
 auto on=run(f,true),again=run(f,true);assert(on.image==again.image&&on.depth==baseline.depth);
 size_t changes=0;for(size_t i=0;i<on.image.size();i++)changes+=on.image[i]!=baseline.image[i];assert(changes>1000);
 assert(p.update(true,p.admittedStop,p.instance,p.revision,32,a));
 assert(!p.update(true,p.admittedStop,p.instance,p.revision,32.01,a));
 assert(!p.update(true,p.admittedStop,p.instance,p.revision,31,a));
 assert(!p.update(true,"490012462N",p.instance,p.revision,2,b));
 assert(!p.update(true,p.admittedStop,p.instance,"wrong-revision",2,a));
 assert(p.update(true,p.admittedStop,p.instance,p.revision,2,a));
 auto ocOn=run(f,true,true);assert(!p.update(false,p.admittedStop,p.instance,p.revision,2,a));
 auto ocOff=run(f,false,true),off=run(f,true);assert(off.image==baseline.image&&off.depth==baseline.depth&&ocOn.depth==ocOff.depth);
 size_t occluded=0,ocChanged=0;for(size_t i=0;i<ocOff.image.size();i++){if(ocOff.depth[i]>baseline.depth[i]){++occluded;assert(ocOff.image[i]==ocOn.image[i]);}ocChanged+=ocOn.image[i]!=ocOff.image[i];}
 assert(occluded>0&&ocChanged>0&&ocChanged<changes);
 ppm(on,f,argv[3]);printf("native raster 960x540 changed=%zu occluded=%zu visible_changed=%zu exact_repeat=1 exact_optout=1 depth_exact=1 ownership_hysteresis=pass\n",changes,occluded,ocChanged);
}
