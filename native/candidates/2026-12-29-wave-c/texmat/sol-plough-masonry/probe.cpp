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
static bool terms(TexMatTerms a,TexMatTerms b){return vec(a.incident,b.incident)&&vec(a.halfway,b.halfway)&&a.direct==b.direct;}
static bool point(Point a,Point b,bool uv){return vec(a.p,b.p)&&vec(a.l,b.l)&&(!uv||(a.u==b.u&&a.v==b.v));}
constexpr int tag=0x5031;
static void same(const Out&a,const Out&b,bool allow){
 assert(a.depth==b.depth&&a.tris.size()==b.tris.size());unsigned dif=0;
 for(size_t k=0;k<a.tris.size();k++){
  auto x=a.tris[k],y=b.tris[k];bool target=allow&&x.wallMaterial==-1&&y.wallMaterial==tag;dif+=target;
  assert(x.tex==y.tex&&x.lod==y.lod&&vec(x.normal,y.normal)&&point(x.a,y.a,true)&&point(x.b,y.b,true)&&point(x.c,y.c,true));
  if(!target)assert(x.wallMaterial==y.wallMaterial&&terms(x.material,y.material));
 }
 if(!allow)assert(a.rgb==b.rgb&&a.mask==b.mask&&a.samples==b.samples&&dif==0);
}
int main(int argc,char**argv){
 assert(argc==6);
 teef_east::Structures s;assert(s.load(argv[1]));teef_east::TerrainLayer terrain(argv[2]);assert(terrain.ready);
 bool church=!strcmp(argv[3],"church"),far=!strcmp(argv[3],"far");const uint32_t owner=church?0x800003c4u:0x80000386u;
 auto it=std::find_if(s.geometry.begin(),s.geometry.end(),[&](auto&b){return b.id==owner;});assert(it!=s.geometry.end()&&it->edge.size()==(church?16:11));
#ifdef PLOUGH_CANDIDATE
 const bool exact=std::strstr(argv[1],"mutant")==nullptr;
 const bool bankExpected=!strcmp(argv[5],"yes");
 unsigned qualified=0;for(auto&b:s.geometry)qualified+=b.eastPloughEvidence;
 assert(qualified==unsigned(exact));
 if(!church)assert(it->eastPloughEvidence==exact);
 unsigned panels=0;
 for(auto p:teef_plough::Panels){
   float u=0,v=0;for(unsigned i=0;i<p.count;i++){u+=p.p[i].u;v+=p.p[i].v;}
   assert(teef_plough::covered(u/p.count,v/p.count));++panels;
 }
 for(int u=0;u<=128;u++){assert(!teef_plough::covered(u/128.f,.25f)&&!teef_plough::covered(u/128.f,.90f));}
 assert(!teef_plough::covered(NAN,.6f)&&!teef_plough::covered(.6f,NAN));
#endif
 V a=it->edge[4],b=it->edge[5],mid=(a+b)*.5f,n=(b-a).normal().side();if(n.dot(mid-it->p)<0)n=n*-1;
 assert(terrain.sample(mid).valid);
 auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});f->resolution(1);
 float h=terrain.sample(mid).h;
 f->eye=mid+n*(church?28.f:far?26.f:15.f)+Y*(h+(church?7.f:5.5f));V look=mid+Y*(h+(church?8.f:7.2f));
 if(!church)f->eye=f->eye+(b-a).normal()*(-2.3f);
 f->forward=(look-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=780;
 f->wet=0;f->fogRamp=0;f->t=12;f->useBlenderSurveys=false;f->brixtonMode=false;f->useLuminarTransport=false;f->useFurnitureTexmat=false;f->wallTexmatEnabled=false;
 f->eastBrickEnabled=church;f->regionalLights={{f->eye+Y*3,65.f}};
 auto capture=[&](bool active,bool lum){
 #ifdef PLOUGH_CANDIDATE
 assert(f->enableEastPlough(active)==(active&&bankExpected));
 #endif
 f->useLuminar=lum;f->tris.clear();for(auto&q:f->bins)q.clear();f->glow.clear();
 f->image.assign(f->width*f->height,pack({125,145,160}));f->depth.assign(f->image.size(),0.f);f->wallProbeMask.assign(f->image.size(),0);f->texmatShaded.fill(0);f->wallTexmatShaded.fill(0);
 s.draw(*f,terrain,f->eye);f->raster();
 return Out{f->image,f->depth,f->tris,f->wallProbeMask,f->wallTexmatPixels()};
 };
 auto off=capture(false,true);auto emit=[&](const Out&o){fwrite(o.rgb.data(),sizeof(U),o.rgb.size(),stdout);fwrite(o.depth.data(),sizeof(float),o.depth.size(),stdout);};
 if(!strcmp(argv[4],"baseline")){emit(off);return 0;}
#ifdef PLOUGH_CANDIDATE
 auto on=capture(true,true),rep=capture(true,true),off2=capture(false,true);
 same(off,off2,false);same(on,rep,false);
 auto dark=capture(true,false),darkOff=capture(false,false);same(darkOff,dark,false);
 bool expected=bankExpected&&exact&&!church;same(off,on,expected);
 unsigned tagged=0,visible=0,change=0,outside=0,old=0;
 for(auto&v:on.tris){tagged+=v.wallMaterial==tag;old+=v.wallMaterial==3;}
 for(size_t i=0;i<on.rgb.size();i++){visible+=on.mask[i]==2;change+=on.rgb[i]!=off.rgb[i];outside+=on.rgb[i]!=off.rgb[i]&&on.mask[i]!=2;}
 assert(!outside);
 if(expected)assert(tagged==2&&on.samples&&visible&&change);else assert(!tagged&&!visible&&!change);
 if(church)assert(old==2&&on.samples&&on.samples==off.samples);else assert(!old);
 fprintf(stderr,"raw_admitted_buildings=%zu exact_owner=%u panels=%u triangles=%zu tagged_plough=%u old_st_john_tags=%u texmat_writes=%llu changed=%u tagged_sample_pixels=%u outside=%u depth_exact=1 repeat_exact=1 luminar_off_exact=1 bank_active=%d page_pin=%d\n",s.geometry.size(),qualified,panels,on.tris.size(),tagged,old,(unsigned long long)on.samples,change,visible,outside,int(f->texmatBank.enabled()),int(bankExpected));
 if(!strcmp(argv[4],"pair")){emit(off);emit(on);fwrite(on.mask.data(),1,on.mask.size(),stdout);}
#endif
}
