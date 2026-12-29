#include "render.hpp"
#include <cassert>
#include <memory>
#include <numeric>
#include <cstdio>
double now(){return 0;}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
struct Img{std::vector<unsigned> rgb;std::vector<float> depth;uint64_t writes;};
int main(int argc,char**argv){
 auto p=std::make_unique<Park>();p->surface.assign(size_t(NN)*2,0);
 auto f=std::make_unique<Frame>(*p,Frame::DistrictProbeTag{});f->resolution(1);
 f->useLuminar=true;assert(f->texmatActive());f->useCharacterShadows=false;f->fogRamp=0;
 for(int tex:{0,4}){f->art[tex][0].resize(1024*1024);for(unsigned i=0;i<1024*1024;i++){int q=45+int(roadpaint::mix64(i+tex*1000000)&31);f->art[tex][0][i]=pack(V{float(q),float(q),float(q+2)})&0x40ffffffU;}f->mipChain(tex,1024);}
 f->eye={117,21,135};V look{118,0,104};f->forward=(look-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=f->width*.77f;
 roadpaint::Registry registry;roadpaint::Mark stop;stop.id=1;stop.road=101;stop.a={100,101};stop.b={136,101};stop.wordS=18;stop.evidence=roadpaint::Evidence::Surveyed;
 assert(registry.add(stop));auto lane=stop;lane.id=2;lane.road=102;lane.kind=roadpaint::Kind::Lane;lane.a={100,106};lane.b={136,106};assert(registry.add(lane));
 f->roadPaintOwner=[](float x,float z)->uint64_t{if(x<100||x>136)return 0;if(z>=101&&z<=104)return 101;if(z>=106&&z<=109)return 102;return 0;};
 auto render=[&](bool enable,bool light){
  f->roadPaint=enable?&registry:nullptr;f->useLuminar=light;f->roadPaintWrites.fill(0);f->image.assign(f->width*f->height,pack(V{29,45,61}));f->depth.assign(f->image.size(),0);
  f->tris.clear();for(auto &bin:f->bins)bin.clear();
  auto pt=[&](float x,float z){return Point{f->camera({x,0,z}),x,z,V{.84f,.84f,.84f}};};
  f->tri(pt(98,99),pt(138,99),pt(138,111),Frame::GROUND,.07f);
  f->tri(pt(98,99),pt(138,111),pt(98,111),Frame::GROUND,.07f);
  f->raster();return Img{f->image,f->depth,std::accumulate(f->roadPaintWrites.begin(),f->roadPaintWrites.end(),uint64_t(0))};
 };
 auto off=render(false,true),fresh=render(true,true),again=render(true,true);
 assert(off.depth==fresh.depth&&fresh.depth==again.depth&&fresh.rgb==again.rgb&&fresh.writes==again.writes&&off.writes==0&&fresh.writes>1000);
 auto inactive=render(true,false),legacy=render(false,false);assert(inactive.rgb==legacy.rgb&&inactive.depth==legacy.depth&&inactive.writes==0);
 assert(registry.advance(1,780,240000,220000));assert(registry.advance(2,780,240000,220000));auto worn=render(true,true);
 assert(fresh.depth==worn.depth&&worn.writes<fresh.writes&&worn.writes>0);
 assert(registry.maintain(1)&&registry.maintain(2));auto repainted=render(true,true);assert(repainted.rgb==fresh.rgb&&repainted.depth==fresh.depth);
 size_t delta=0,aged=0,background=0;for(size_t i=0;i<off.rgb.size();i++){delta+=off.rgb[i]!=fresh.rgb[i];aged+=fresh.rgb[i]!=worn.rgb[i];background+=(off.rgb[i]!=fresh.rgb[i]&&!off.depth[i]);}
 assert(delta>1000&&aged>500&&background==0);
 fprintf(stderr,"native_frame=1280x720 triangles=%zu fresh_writes=%llu worn_writes=%llu changed=%zu worn_changed=%zu background_changed=%zu depth_equal repeat_exact disabled_exact repaint_exact TexMat_bank_active yes\n",f->tris.size(),(unsigned long long)fresh.writes,(unsigned long long)worn.writes,delta,aged,background);
 if(argc>1){printf("P6\n%d %d\n255\n",f->width,f->height*3);for(const Img* q:{&off,&fresh,&worn})for(auto px:q->rgb){unsigned char c[3]={static_cast<unsigned char>(px),static_cast<unsigned char>(px>>8),static_cast<unsigned char>(px>>16)};fwrite(c,1,3,stdout);}}
}
