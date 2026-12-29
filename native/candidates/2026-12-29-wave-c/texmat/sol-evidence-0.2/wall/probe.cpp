#include <render.hpp>
#include <east_terrain.hpp>
#include <east_structures.hpp>
#include <cassert>
#include <memory>
#include <fstream>
double now(){return 0;}
void Frame::lensBand(int,int){}
struct Out{std::vector<U> rgb;std::vector<float> depth;std::vector<Tri> tris;std::vector<uint8_t>mask;uint64_t samples;};
static bool vec(V a,V b){return a.x==b.x&&a.y==b.y&&a.z==b.z;}
static bool point(Point a,Point b,bool uv){return vec(a.p,b.p)&&vec(a.l,b.l)&&(!uv||(a.u==b.u&&a.v==b.v));}
static void same(const Out&a,const Out&b,bool allow){assert(a.depth==b.depth&&a.tris.size()==b.tris.size());unsigned dif=0;for(size_t k=0;k<a.tris.size();k++){auto x=a.tris[k],y=b.tris[k];bool tag=(y.wallMaterial==3);dif+=tag; assert(!tag||allow); assert(x.tex==y.tex&&x.lod==y.lod&&vec(x.normal,y.normal)&&point(x.a,y.a,!tag)&&point(x.b,y.b,!tag)&&point(x.c,y.c,!tag));}if(!allow)assert(a.rgb==b.rgb&&dif==0);}
int main(int argc,char**argv){
 assert(argc==4);
 teef_east::Structures s;assert(s.load(argv[1]));teef_east::TerrainLayer terrain(argv[2]);assert(terrain.ready);
 auto it=std::find_if(s.geometry.begin(),s.geometry.end(),[](auto&b){return b.id==0x800003c4u;});assert(it!=s.geometry.end()&&it->edge.size()==16);
#ifdef EAST_BRICK_CANDIDATE
 bool expect=!std::strstr(argv[1],"mutant");assert(it->brickSouthEvidence==expect);unsigned qualified=0;for(auto&b:s.geometry)qualified+=b.brickSouthEvidence;assert(qualified==unsigned(expect));
#endif
 V a=it->edge[4],b=it->edge[5],mid=(a+b)*.5f,n=(b-a).normal().side();if(n.dot(mid-it->p)<0)n=n*-1;
 assert(terrain.sample(mid).valid);
 auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});f->resolution(1);
 f->eye=mid+n*28+Y*(terrain.sample(mid).h+7);V look=mid+Y*(terrain.sample(mid).h+8);
 f->forward=(look-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=780;f->wet=0;f->fogRamp=0;f->t=12;f->useBlenderSurveys=false;f->brixtonMode=false;f->useLuminarTransport=false;f->useFurnitureTexmat=false;f->wallTexmatEnabled=false;
 f->regionalLights={{f->eye+Y*3,65.f}};
 auto capture=[&](bool active,bool lum){
 #ifdef EAST_BRICK_CANDIDATE
 f->eastBrickEnabled=active;
 #endif
 f->useLuminar=lum;f->tris.clear();for(auto&q:f->bins)q.clear();f->glow.clear();f->image.assign(f->width*f->height,pack({125,145,160}));f->depth.assign(f->image.size(),0.f);f->wallProbeMask.assign(f->image.size(),0);f->texmatShaded.fill(0);f->wallTexmatShaded.fill(0);
 s.draw(*f,terrain,f->eye);f->raster();
 return Out{f->image,f->depth,f->tris,f->wallProbeMask,f->wallTexmatPixels()};
 };
 auto off=capture(false,true);auto emit=[&](const Out&o){fwrite(o.rgb.data(),sizeof(U),o.rgb.size(),stdout);fwrite(o.depth.data(),sizeof(float),o.depth.size(),stdout);};if(!strcmp(argv[3],"raw")){emit(off);return 0;}
#ifdef EAST_BRICK_CANDIDATE
 auto on=capture(true,true),sameOn=capture(true,true),off2=capture(false,true);same(off,off2,false);assert(on.rgb==sameOn.rgb&&on.depth==sameOn.depth&&on.mask==sameOn.mask&&on.samples==sameOn.samples);
 auto dark=capture(true,false),darkOff=capture(false,false);same(darkOff,dark,false);
 bool bank=f->texmatBank.enabled();same(off,on,bank&&expect);
 unsigned tagged=0,visible=0,change=0,outside=0;for(auto&v:on.tris)tagged+=v.wallMaterial==3;
 for(size_t i=0;i<on.rgb.size();i++){visible+=on.mask[i]!=0;change+=on.rgb[i]!=off.rgb[i];outside+=on.rgb[i]!=off.rgb[i]&&!on.mask[i];}
 assert(!outside);if(bank&&expect)assert(tagged==2&&on.samples&&visible&&change);else assert(!tagged&&!on.samples&&!change);
 fprintf(stderr,"raw_admitted_buildings=%zu evidence=%u triangles=%zu tagged=%u texmat_writes=%llu visible_mask=%u changed=%u outside=%u depth_exact=1 repeat_exact=1 luminar_off_exact=1 bank=%d\n",s.geometry.size(),qualified,on.tris.size(),tagged,(unsigned long long)on.samples,visible,change,outside,int(bank));
 if(!strcmp(argv[3],"pair")){emit(off);emit(on);}
#endif
}
