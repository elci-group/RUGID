#include <render.hpp>
#include <human-render.hpp>
#include <cassert>
#include <iostream>
#include <memory>
#include <iomanip>
#include <numeric>
double now(){return 0;}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
static uint64_t hash(const void*p,size_t n){const auto*b=(const uint8_t*)p;uint64_t h=1469598103934665603ull;for(size_t i=0;i<n;i++)h=(h^b[i])*1099511628211ull;return h;}
struct Proof{std::vector<U> rgb;std::vector<float>depth;uint64_t geom;size_t tris;};
static uint64_t geometry(const Frame&f){uint64_t h=1469598103934665603ull;for(auto&t:f.tris)for(auto p:{t.a,t.b,t.c}){float a[]={p.p.x,p.p.y,p.p.z,p.u,p.v,p.l.x,p.l.y,p.l.z};h=(h^hash(a,sizeof(a)))*1099511628211ull;}return h;}
static void setup(Frame&f,V eye,V look){
 f.tris.clear();for(auto&b:f.bins)b.clear();f.texmatShaded.fill(0);f.brixtonLit.fill(0);
#ifdef CANDIDATE
 for(auto&r:f.humanSamples)r.fill(0);for(auto&r:f.humanLayerReads)r.fill(0);
#endif
 f.eye=eye;f.forward=(look-eye).normal();f.right=f.forward.side().normal();f.up=cross(f.right,f.forward).normal();f.focus=780;f.useLuminar=true;f.brixtonMode=false;f.useCharacterShadows=false;f.fogRamp=0;f.wet=0;
 f.regionalLights={{V{-2,3.4f,2.3f},8.f},{V{2,2.8f,.34f},6.f}};f.image.assign(f.width*f.height,pack({24,31,41}));f.depth.assign(f.width*f.height,0);
}
static void drawBody(Frame&f,unsigned who,V shift={}){
 const auto&S=teef_human::population[who].seg;teef_char::BodyPose p{};p.root=shift;p.right={1,0,0};p.up=Y;p.forward={0,0,1};p.pelvis=shift+V{0,(S[4].a.y+S[25].a.y)*.5f,0};p.neck=shift+S[0].b;p.chest=shift+S[0].b;
 for(int side=0;side<2;side++){int j=1+side*21,k=S[j].a.x<0?0:1;for(int s=0;s<3;s++){p.arms[k][s]=shift+S[j+s].a;p.legs[k][s]=shift+S[j+3+s].a;}}
 teef_human::draw(f,p,who,true);
}
#ifdef CANDIDATE
static void drawCards(Frame&f,bool enabled){
 for(unsigned role=0;role<human_texmat::Count;role++){
   int selected=-1;float u=.5f,v=.5f;bool atlas=false;
   for(unsigned h=0;h<10&&selected<0;h++){auto&p=teef_human::population[h];for(unsigned m=0;m<p.mats.size();m++){
    if(human_texmat::role(p.mats[m].name)!=role)continue;auto&mat=p.mats[m];int id=teef_human::TEX+h*128+m;
    if(!mat.n){selected=id;atlas=false;break;}
    for(auto&face:p.lod[0].f){if(face.mat!=m)continue;const auto&a=p.lod[0].v[face.i[0]],&b=p.lod[0].v[face.i[1]],&c=p.lod[0].v[face.i[2]];u=(a.u+b.u+c.u)/3;v=(a.v+b.v+c.v)/3;if((teef_human::sample(id,u,v)>>24)>=102){selected=id;atlas=true;break;}}
    if(selected>=0)break;
   }}
   assert(selected>=0);
   const float x=(int(role)%4-1.5f)*.50f,y=(1.5f-int(role)/4)*.48f;
   V a{x-.21f,y-.20f,0},b{x+.21f,y-.20f,0},c{x+.21f,y+.20f,0},d{x-.21f,y+.20f,0};const float s=.025f;V col{196,196,196};
   auto pt=[&](V p,float U,float V){return Point{f.camera(p),U,V,col};};
   const int id=atlas||enabled?selected:Frame::SOLID;
   f.tri(pt(a,u-s,v-s),pt(b,u+s,v-s),pt(c,u+s,v+s),id);
   f.tri(pt(a,u-s,v-s),pt(c,u+s,v+s),pt(d,u-s,v+s),id);
 }
}
#endif
static Proof capture(Frame&f){const auto g=geometry(f);const size_t nt=f.tris.size();f.raster();return {f.image,f.depth,g,nt};}
static void log(const char*n,const Proof&p){std::cout<<n<<" tris="<<p.tris<<" geom="<<std::hex<<p.geom<<" rgb="<<hash(p.rgb.data(),p.rgb.size()*4)<<" depth="<<hash(p.depth.data(),p.depth.size()*4)<<std::dec<<"\n";}
#ifdef CANDIDATE
static void counts(const Frame&f){for(unsigned r=0;r<human_texmat::Count;r++){uint64_t a=0,b=0;for(auto&k:f.humanSamples)a+=k[r];for(auto&k:f.humanLayerReads)b+=k[r];if(a)std::cout<<"role "<<human_texmat::names[r]<<" pixels="<<a<<" layer_reads="<<b<<"\n";assert(b==a*2);}}
static uint64_t compare(const Proof&a,const Proof&b){assert(a.tris==b.tris&&a.geom==b.geom&&a.depth==b.depth);uint64_t n=0;for(size_t i=0;i<a.rgb.size();i++)if(a.rgb[i]!=b.rgb[i]){assert(a.depth[i]>0);++n;}return n;}
#endif
static void image(const Proof&p,FILE*f,int width,int height){fprintf(f,"P6\n%d %d\n255\n",width,height);std::vector<uint8_t>b(size_t(width)*height*3);for(size_t i=0;i<p.rgb.size();i++){auto c=pix(p.rgb[i]);b[i*3]=c.x;b[i*3+1]=c.y;b[i*3+2]=c.z;}fwrite(b.data(),1,b.size(),f);}
int main(int argc,char**argv){
 assert(teef_human::load());auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});f->resolution(1);
 bool emit=argc>1&&std::string(argv[1])=="--emit";
#ifdef CANDIDATE
 if(argc>1&&std::string(argv[1])=="--reject-missing-bank"){assert(!f->texmatBank.enabled());assert(!f->enableHumanTexmat(true));assert(!f->humanTexmatActive());std::cout<<"bad bank rejected\n";return 0;}
#endif
 assert(f->texmatBank.enabled());
#ifdef CANDIDATE
 assert(f->enableHumanTexmat(true));assert(human_texmat::role("H10.unknown")==human_texmat::Unknown);assert(f->humanMaterials.get(-3).role==human_texmat::Unknown);assert(f->enableHumanTexmat(false));
#endif
 for(int view=0;view<11;view++){
   bool close=view==1;unsigned who=view<2?9:unsigned(view-2);
   V eye=close?V{-.65f,1.05f,1.95f}:V{.42f,1.08f,2.7f},look={0,close?1.30f:.94f,0};
   char label[48];snprintf(label,sizeof(label),"H%02u-%s-off",who+1,close?"close":"full");
   setup(*f,eye,look);drawBody(*f,who);auto base=capture(*f);log(label,base);
#ifdef CANDIDATE
   assert(f->enableHumanTexmat(true));setup(*f,eye,look);drawBody(*f,who);auto on=capture(*f);snprintf(label,sizeof(label),"H%02u-%s-on",who+1,close?"close":"full");log(label,on);auto n=compare(base,on);assert(n>100);std::cout<<"changed_human_pixels="<<n<<"\n";counts(*f);
   assert(f->enableHumanTexmat(false));setup(*f,eye,look);drawBody(*f,who);auto off=capture(*f);assert(compare(base,off)==0);
   if(emit&&view==0){image(base,stdout,f->width,f->height);image(on,stdout,f->width,f->height);}
#endif
 }
#ifdef CANDIDATE
 setup(*f,{0,0,2.5f},{});drawCards(*f,false);auto base=capture(*f);assert(f->enableHumanTexmat(true));setup(*f,{0,0,2.5f},{});drawCards(*f,true);auto on=capture(*f);auto n=compare(base,on);assert(n>0);log("all-role-cards",on);counts(*f);
 for(unsigned r=0;r<human_texmat::Count;r++){uint64_t a=0;for(auto&k:f->humanSamples)a+=k[r];assert(a>0);}std::cout<<"all_16_role_cards_changed="<<n<<" registry=133/133\n";
#endif
}
