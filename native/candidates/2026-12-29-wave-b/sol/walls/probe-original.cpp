#include "/tmp/p0-recovery-kit/src/render.hpp"
#include "building_detail.hpp"
#include <cassert>
#include <fstream>
#include <memory>
#include <iostream>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <vector>
#include <algorithm>
#include <cmath>
double now(){return 0;}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
#ifdef SOL_CANDIDATE
#include "buildings-exact.inc"
#else
#include "buildings-original.inc"
#endif
static uint64_t hash(const void*p,size_t bytes){uint64_t h=1469598103934665603ULL;auto b=static_cast<const uint8_t*>(p);for(size_t i=0;i<bytes;i++){h^=b[i];h*=1099511628211ULL;}return h;}
static void mixhash(uint64_t& h,const void*p,size_t n){const auto b=static_cast<const uint8_t*>(p);for(size_t i=0;i<n;i++){h^=b[i];h*=1099511628211ULL;}}
template<class T> void mh(uint64_t&h,const T&x){mixhash(h,&x,sizeof(x));}
static uint64_t geometry(Frame&f){uint64_t h=1469598103934665603ULL;for(auto&t:f.tris){for(const Point*p:{&t.a,&t.b,&t.c}){mh(h,p->p.x);mh(h,p->p.y);mh(h,p->p.z);mh(h,p->u);mh(h,p->v);mh(h,p->l.x);mh(h,p->l.y);mh(h,p->l.z);}mh(h,t.tex);mh(h,t.lod);mh(h,t.normal.x);mh(h,t.normal.y);mh(h,t.normal.z);}return h;}
template<class T> T rd(std::ifstream&f){T q{};f.read((char*)&q,sizeof(q));assert(f);return q;}
static std::vector<Building> fixtures(const char*path){std::ifstream in(path,std::ios::binary);char m[8];in.read(m,8);assert(!memcmp(m,"WALLFIX1",8));unsigned n=rd<unsigned>(in);assert(n==3);std::vector<Building>a;for(unsigned i=0;i<n;i++){Building b{};b.type=rd<int>(in);b.id=rd<unsigned>(in);b.tall=rd<float>(in);int l=rd<int>(in);assert(l>=4&&l<1000);for(int k=0;k<l;k++){float x=rd<float>(in),z=rd<float>(in);b.edge.push_back({x,0,z});}b.floor=rd<float>(in);b.mid.x=rd<float>(in);b.mid.z=rd<float>(in);b.radius=rd<float>(in);a.push_back(b);}assert(in.peek()==EOF);return a;}
struct Result{std::vector<U> image;std::vector<float>depth;uint64_t geo;size_t tris;uint64_t tex;size_t tagged;std::vector<uint8_t>mask;};
Result run(Frame&f,const Building&b,bool enable,bool luminar,bool controlOnly=false){
 f.w.buildings={b};f.tris.clear();for(auto&bin:f.bins)bin.clear();
 f.image.assign(f.width*f.height,pack({125,145,160}));f.depth.assign(f.image.size(),0.f);
 f.texmatShaded.fill(0);f.useLuminar=luminar;f.brixtonMode=false;f.useLuminarTransport=false;f.useBlenderSurveys=false;f.useDistrictArt=true;
#ifdef SOL_CANDIDATE
 f.wallTexmatEnabled=enable;f.wallTexmatShaded.fill(0);f.wallProbeMask.assign(f.image.size(),0);
#endif
 f.regionalLights.clear();f.regionalLights.push_back({f.eye+V{0,2,3},65.f});
 if(!controlOnly)f.buildings();
 // Same-ID untagged control on a distinct wall-like quad; this exercises
 // why a global ID remap would be wrong. Original non-wall controls remain.
 V pos=f.eye+f.forward*8+f.right*5.7f+f.up*1.5f;
 f.face(pos-f.right*.75f-f.up*.6f,pos+f.right*.75f-f.up*.6f,pos+f.right*.75f+f.up*.6f,pos-f.right*.75f+f.up*.6f,{.42f,.52f,.63f},int(8+b.id%3),1,1,.082f);
 auto h=geometry(f);size_t count=f.tris.size(),tag=0;
#ifdef SOL_CANDIDATE
 for(auto&t:f.tris)if(t.wallMaterial>=0){assert(t.wallMaterial==t.tex&&t.tex>=8&&t.tex<=10);tag++;}
#endif
 f.raster();
#ifdef SOL_CANDIDATE
 if(!enable||!luminar||controlOnly)assert(tag==0&&f.wallTexmatPixels()==0);
 if(enable&&luminar&&!controlOnly&&f.texmatBank.enabled()){assert(tag>0&&f.wallTexmatPixels()>0);}
 return {f.image,f.depth,h,count,f.wallTexmatPixels(),tag,f.wallProbeMask};
#else
 return {f.image,f.depth,h,count,0,0,{}};
#endif
}
int main(int argc,char**argv){
 assert(argc>=3);bool raw=!strcmp(argv[2],"raw");bool bankAvailable=!strcmp(argv[2],"no-bank")?false:true;
 auto fs=fixtures(argv[1]);auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,false);f->resolution(1);f->focus=f->width*.64f;f->wet=0;f->fogRamp=0;f->t=12;f->useBlenderSurveys=false;assert(f->texmatBank.enabled()==bankAvailable);
 size_t overall=0;
 for(const auto&b:fs){
  size_t k=1;float maxLen=0;for(size_t i=1;i<b.edge.size();i++){float d=(b.edge[i]-b.edge[i-1]).span();if(d>maxLen){maxLen=d;k=i;}}
  V a=b.edge[k-1],c=b.edge[k],mid=(a+c)*.5f;V n=(c-a).normal().side();if(n.dot(mid-b.mid)<0)n=n*-1;
  f->eye=mid+n*(maxLen*.85f)+Y*(b.floor+b.tall*.55f);V look=mid+Y*(b.floor+b.tall*.42f);f->forward=(look-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();
  auto off=run(*f,b,false,true);
  if(raw){fwrite(off.image.data(),sizeof(U),off.image.size(),stdout);fwrite(off.depth.data(),sizeof(float),off.depth.size(),stdout);continue;}
#ifdef SOL_CANDIDATE
  auto on=run(*f,b,true,true),again=run(*f,b,true,true),off2=run(*f,b,false,true),noLum=run(*f,b,true,false),noLumOff=run(*f,b,false,false),controlOff=run(*f,b,false,true,true),controlOn=run(*f,b,true,true,true);
  assert(on.geo==off.geo&&on.tris==off.tris&&on.depth==off.depth&&off.image==off2.image&&on.image==again.image&&on.depth==again.depth&&noLum.image==noLumOff.image&&noLum.depth==noLumOff.depth&&controlOff.image==controlOn.image&&controlOff.depth==controlOn.depth);
  size_t changed=0,outside=0,mask=0;for(size_t i=0;i<on.image.size();i++){mask+=on.mask[i]!=0;if(on.image[i]!=off.image[i]){changed++;outside+=!on.mask[i];}}
  assert(outside==0);if(!bankAvailable)assert(changed==0&&on.tex==0&&on.tagged==0);
  overall+=changed;printf("asset=%u page=%d source_height=%.3f T=%zu geo=%016llx depth=%016llx off=%016llx on=%016llx tagged=%zu samples=%llu mask=%zu changed=%zu outside=%zu exact_repeat=1 control_exact=1 luminaroff_exact=1\n",b.id,8+b.id%3,b.tall,on.tris,(unsigned long long)on.geo,(unsigned long long)hash(on.depth.data(),on.depth.size()*sizeof(float)),(unsigned long long)hash(off.image.data(),off.image.size()*sizeof(U)),(unsigned long long)hash(on.image.data(),on.image.size()*sizeof(U)),on.tagged,(unsigned long long)on.tex,mask,changed,outside);
#endif
 }
#ifdef SOL_CANDIDATE
 if(!raw&&bankAvailable)assert(overall>1000);
#endif
}
