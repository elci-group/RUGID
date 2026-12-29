#include <render.hpp>
#include <human-render.hpp>
#include <building_detail.hpp>
#include <cassert>
#include <fstream>
#include <memory>
#include <iostream>
#include <cstring>
#include <array>
#include <numeric>
#include <cstdlib>
double now(){return 0;}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
#ifdef MERGED
#include "buildings-exact.inc"
#include "props-candidate.hpp"
#else
#include "buildings-original.inc"
#include "props-original.hpp"
#endif
template<class T>T rd(std::ifstream&f){T t;f.read((char*)&t,sizeof t);assert(f);return t;}
struct Record{unsigned id;Prop p;};
static std::array<Record,7> props(const char*path){
 std::ifstream in(path,std::ios::binary);assert(in);int w=rd<int>(in),h=rd<int>(in),b=rd<int>(in),m=rd<int>(in);
 assert(w==MW&&h==MH&&b==3864&&m==11725);in.seekg(16ull+5ull*w*h);
 for(int i=0;i<b;i++){(void)rd<int>(in);(void)rd<unsigned>(in);(void)rd<float>(in);int l=rd<int>(in);assert(l>0&&l<10000);in.seekg(l*8,std::ios::cur);}
 std::array<Record,7> out{};std::array<unsigned,8> count{};
 for(int i=0;i<m;i++){auto p=rd<Prop>(in);assert(p.k>=0&&p.k<=7);++count[p.k];if(p.k>=1&&p.k<=6&&!out[p.k].id&&p.x>40&&p.x<MW-40&&p.z>40&&p.z<MH-40)out[p.k]={unsigned(i+1),p};}
 assert(in.peek()==EOF&&count[1]==6475&&count[2]==640&&count[3]==296&&count[4]==517&&count[5]==20&&count[6]==40);return out;
}
static std::vector<Building> fixtures(const char*path){
 std::ifstream in(path,std::ios::binary);char m[8];in.read(m,8);assert(!memcmp(m,"WALLFIX1",8));unsigned n=rd<unsigned>(in);assert(n==3);std::vector<Building>a;
 for(unsigned i=0;i<n;i++){Building b{};b.type=rd<int>(in);b.id=rd<unsigned>(in);b.tall=rd<float>(in);int l=rd<int>(in);assert(l>=4&&l<1000);for(int k=0;k<l;k++){float x=rd<float>(in),z=rd<float>(in);b.edge.push_back({x,0,z});}b.floor=rd<float>(in);b.mid.x=rd<float>(in);b.mid.z=rd<float>(in);b.radius=rd<float>(in);a.push_back(b);}
 assert(in.peek()==EOF);return a;
}
static uint64_t hash(const void*p,size_t n){auto*b=(const unsigned char*)p;uint64_t h=14695981039346656037ULL;for(size_t i=0;i<n;i++){h^=b[i];h*=1099511628211ULL;}return h;}
static uint64_t geometry(const Frame&f){uint64_t h=14695981039346656037ULL;for(auto&t:f.tris){
 float a[]={t.a.p.x,t.a.p.y,t.a.p.z,t.a.u,t.a.v,t.a.l.x,t.a.l.y,t.a.l.z,t.b.p.x,t.b.p.y,t.b.p.z,t.b.u,t.b.v,t.b.l.x,t.b.l.y,t.b.l.z,t.c.p.x,t.c.p.y,t.c.p.z,t.c.u,t.c.v,t.c.l.x,t.c.l.y,t.c.l.z,t.normal.x,t.normal.y,t.normal.z,t.lod};
 h^=hash(a,sizeof(a));h*=1099511628211ULL;}return h;}
static void drawBody(Frame&f,unsigned who,V shift){
 const auto&S=teef_human::population[who].seg;teef_char::BodyPose p{};p.root=shift;p.right={1,0,0};p.up=Y;p.forward={0,0,1};p.pelvis=shift+V{0,(S[4].a.y+S[25].a.y)*.5f,0};p.neck=shift+S[0].b;p.chest=shift+S[0].b;
 for(int side=0;side<2;side++){int j=1+side*21,k=S[j].a.x<0?0:1;for(int s=0;s<3;s++){p.arms[k][s]=shift+S[j+s].a;p.legs[k][s]=shift+S[j+3+s].a;}}
 teef_human::draw(f,p,who,true);
}
struct Result{std::vector<U> rgb;std::vector<float> depth;uint64_t geo;size_t tris;uint64_t wall,human,layers,samples;unsigned roleMask;};
struct Fixture{
 Building b;Record prop;V body,eye,forward,right,up;unsigned who;
};
static Fixture place(const Building&b,Record p,unsigned who){
 size_t k=1;float mx=0;for(size_t i=1;i<b.edge.size();++i){float d=(b.edge[i]-b.edge[i-1]).span();if(d>mx){mx=d;k=i;}}
 V a=b.edge[k-1],c=b.edge[k],mid=(a+c)*.5f; V n=(c-a).normal().side();if(n.dot(mid-b.mid)<0)n=n*-1;
 // Preserve original wall coordinates. Other source models are identity-preserving
 // geometry/pose references translated only into diagnostic foreground.
 const V eye=mid+n*(mx*.80f)+Y*(b.floor+2.0f);const V look=mid+Y*(b.floor+1.9f);
 V forward=(look-eye).normal(),right=forward.side().normal(),up=cross(right,forward).normal();
 V body=eye+forward*5.3f-right*2.0f;body.y=b.floor;
 const bool wide=p.p.k==5;V q=eye+forward*(wide?8.8f:6.2f)+right*(wide?3.8f:2.4f);p.p.x=q.x;p.p.z=q.z;
 assert(q.x>5&&q.x<MW-5&&q.z>5&&q.z<MH-5);
 return {b,p,body,eye,forward,right,up,who};
}
int main(int argc,char**argv){
 assert(argc>=3);const auto br=fixtures(argv[1]); auto ps=props(argv[2]);assert(teef_human::load());
 auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park);f->resolution(1);assert(f->useExtra);
 bool bank=f->texmatBank.enabled(); f->useBlenderSurveys=false;f->brixtonMode=false;f->useCharacterShadows=false;f->brixtonTransport=false;f->useLuminarTransport=false;f->fogRamp=0;f->wet=0;f->t=12;
 bool raw=argc>3&&!strcmp(argv[3],"raw");bool emit=argc>3&&!strcmp(argv[3],"emit");
 if(raw)std::printf("MIXED_RAW_V1\n");
 // Six prop representatives, three wall pages, six actual standing human identities.
 const unsigned who[6]={0,1,2,3,4,9};
 const unsigned choose[6]={1,2,0,1,2,0};
 std::vector<U> review;
 for(int k=1;k<=6;k++){
   Fixture s=place(br[choose[k-1]],ps[k],who[k-1]);park->height.assign(NN,int16_t(lround(s.b.floor*100.f)));park->buildings={s.b};
   if(!park->props.empty()){auto p=park->props.front();park->bins[int(p.x/32)+(MW/32)*int(p.z/32)].clear();}
   park->props.clear();park->props.push_back(s.prop.p);auto&bucket=park->bins[int(s.prop.p.x/32)+(MW/32)*int(s.prop.p.z/32)];bucket.clear();bucket.push_back(0);
   f->eye=s.eye;f->forward=s.forward;f->right=s.right;f->up=s.up;f->focus=780;
   f->regionalLights={{s.eye+s.forward*6+s.right*1.5f+Y*3.5f,65.f},{s.eye+s.forward*9-s.right*2.6f+Y*2.7f,40.f}};
   auto capture=[&](unsigned mask,bool lum){
     f->tris.clear();for(auto&b:f->bins)b.clear();f->glow.clear();f->texmatShaded.fill(0);f->brixtonLit.fill(0);
     f->useLuminar=lum;f->image.assign(f->width*f->height,pack(V{125,145,160}));f->depth.assign(f->image.size(),0);
#ifdef MERGED
     f->wallTexmatEnabled=mask&1;f->useFurnitureTexmat=mask&2;bool admitted=f->enableHumanTexmat(mask&4);assert(admitted==(!(mask&4)||bank));
     f->wallTexmatShaded.fill(0);for(auto&b:f->humanSamples)b.fill(0);for(auto&b:f->humanLayerReads)b.fill(0);
#endif
     f->buildings();f->props();drawBody(*f,s.who,s.body);
     // Same IDs used outside tagged paths; never eligible for furniture/wall upgrades.
     V p0=f->eye+f->forward*4.f+f->right*2.35f-Y*.75f;
     f->box(p0,f->right*.12f,Y*.12f,f->forward*.12f,{175,130,95},16);
     V q0=f->eye+f->forward*4.1f-f->right*2.45f-Y*.75f;
     f->face(q0-f->right*.13f-f->up*.13f,q0+f->right*.13f-f->up*.13f,q0+f->right*.13f+f->up*.13f,q0-f->right*.13f+f->up*.13f,{.6f,.6f,.6f},int(8+s.b.id%3));
     size_t nt=f->tris.size();auto g=geometry(*f);unsigned rmask=0;
#ifdef MERGED
     assert(f->furnitureSubmit==teef_furniture::Role::None&&f->furnitureProp==0);
     for(auto&t:f->tris){
       if(t.legacyFurniture!=teef_furniture::Role::None){assert(teef_furniture::valid(t.legacyFurniture,k)&&t.wallMaterial==-1);rmask|=1u<<unsigned(t.legacyFurniture);}
       if(t.wallMaterial>=0)assert(t.wallMaterial==t.tex&&t.tex>=8&&t.tex<=10);
     }
#endif
     f->raster();uint64_t wall=0,human=0,layers=0;
#ifdef MERGED
     wall=f->wallTexmatPixels();for(auto&b:f->humanSamples)for(auto v:b)human+=v;for(auto&b:f->humanLayerReads)for(auto v:b)layers+=v;
     assert(layers==2*human);
     if(!(mask&1)||!lum||!bank)assert(wall==0);
     if(!(mask&2)||!lum||!bank)assert(rmask==0);
     if(!(mask&4)||!lum||!bank)assert(human==0);
#endif
     return Result{f->image,f->depth,g,nt,wall,human,layers,f->texmatPixels(),rmask};
   };
   auto off=capture(0,true);
   if(raw){assert(fwrite(off.rgb.data(),sizeof(U),off.rgb.size(),stdout)==off.rgb.size());assert(fwrite(off.depth.data(),sizeof(float),off.depth.size(),stdout)==off.depth.size());continue;}
#ifdef MERGED
   std::array<Result,8> r;r[0]=std::move(off);for(unsigned m=1;m<8;m++)r[m]=capture(m,true);
   uint64_t changes[3]={};uint64_t cross=0;for(unsigned m=1;m<8;m++)assert(r[m].depth==r[0].depth&&r[m].geo==r[0].geo&&r[m].tris==r[0].tris);
   auto rep=capture(7,true),off2=capture(0,true),dark0=capture(0,false),dark7=capture(7,false);
   assert(rep.rgb==r[7].rgb&&rep.depth==r[7].depth&&off2.rgb==r[0].rgb&&off2.depth==r[0].depth&&dark0.rgb==dark7.rgb&&dark0.depth==dark7.depth);
   for(size_t i=0;i<r[0].rgb.size();++i){
      unsigned bits=0;for(int d=0;d<3;d++)if(r[1u<<d].rgb[i]!=r[0].rgb[i]){++changes[d];bits|=1u<<d;}
      if(bits&&(bits&(bits-1)))++cross;
      assert((bits==0||r[0].depth[i]>0));
      for(unsigned m=0;m<8;m++){U expected=r[0].rgb[i];for(int d=0;d<3;d++)if((m&bits)&(1u<<d))expected=r[1u<<d].rgb[i];assert(r[m].rgb[i]==expected);}
   }
   assert(cross==0);
   if(bank){
      assert(r[1].wall>0&&r[2].roleMask!=0&&r[2].samples>0&&r[4].human>0&&changes[1]>0&&changes[2]>0);
      if(8+s.b.id%3==8)assert(changes[0]==0);else assert(changes[0]>0);
      // Counters must also be independent across all subsets: wall and furniture
      // share texmatShaded but wall-specific count identifies own contribution.
      for(unsigned m=0;m<8;m++){assert(r[m].wall==((m&1)?r[1].wall:0));assert(r[m].human==((m&4)?r[4].human:0));assert(r[m].roleMask==((m&2)?r[2].roleMask:0));assert(r[m].samples==((m&1)?r[1].samples:0)+((m&2)?r[2].samples:0));}
   }else{assert(changes[0]==0&&changes[1]==0&&changes[2]==0&&r[7].samples==0);}
   std::fprintf(stderr,"case=%d facade=%u page=%u prop_source=%u human=%02u bank=%d submitted=%zu wall_pixels=%llu furniture_pixels=%llu human_pixels=%llu wall_samples=%llu furniture_samples=%llu human_samples=%llu layer_reads=%llu role_mask=%05x overlap=%llu exact_composition=8 repeat_dark_exact=1 depth=%016llx off=%016llx all=%016llx\n",k,s.b.id,8+s.b.id%3,s.prop.id,s.who+1,int(bank),r[0].tris,(unsigned long long)changes[0],(unsigned long long)changes[1],(unsigned long long)changes[2],(unsigned long long)r[1].wall,(unsigned long long)r[2].samples,(unsigned long long)r[4].human,(unsigned long long)r[4].layers,r[2].roleMask,(unsigned long long)cross,(unsigned long long)hash(r[0].depth.data(),r[0].depth.size()*4),(unsigned long long)hash(r[0].rgb.data(),r[0].rgb.size()*4),(unsigned long long)hash(r[7].rgb.data(),r[7].rgb.size()*4));
   if(emit&&k==2){for(int y=0;y<360;y++)for(int x=0;x<640;x++)review.push_back(r[0].rgb[y*2*1280+x*2]);for(int y=0;y<360;y++)for(int x=0;x<640;x++)review.push_back(r[7].rgb[y*2*1280+x*2]);}
#endif
 }
 if(emit&&!review.empty()){std::printf("P6\n1280 360\n255\n");for(int y=0;y<360;y++)for(int s=0;s<2;s++)for(int x=0;x<640;x++){U p=review[(s*360+y)*640+x];unsigned char rgb[]={uint8_t(p),uint8_t(p>>8),uint8_t(p>>16)};fwrite(rgb,1,3,stdout);}}
 std::fprintf(stderr,"finished bank=%d sizeof_Tri=%zu\n",int(bank),sizeof(Tri));
}
