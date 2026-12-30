#include <cassert>
#include <memory>
#include <iomanip>
#include <iostream>
#include <render.hpp>
#include <east_terrain.hpp>
#include <route-surfaces.hpp>
double now(){return 0;}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
static uint64_t hash(const void*p,size_t n){const auto*b=(const uint8_t*)p;uint64_t h=1469598103934665603ull;for(size_t i=0;i<n;i++)h=(h^b[i])*1099511628211ull;return h;}
template<class T> static uint64_t hvec(const std::vector<T>&v){return hash(v.data(),v.size()*sizeof(T));}
struct Result{std::vector<U> rgb;std::vector<float> depth;size_t tri,base;uint64_t samples;};
int main(){
 teef_east::TerrainLayer t("assets/route-terrain.tld");assert(t.ready);
 RouteSurfaces r; assert(r.load("assets",t));
 auto w=std::make_unique<Park>();auto f=std::make_unique<Frame>(*w,Frame::DistrictProbeTag{});assert(f->texmatBank.enabled());f->resolution(1);f->focus=1090;f->southMode=true;f->loadHackney();for(int p:{26,31,33,38})assert(f->hackneyReady[p-26]);
 f->wet=0;f->fogRamp=0;f->useCharacterShadows=false;f->brixtonMode=false;f->brixtonTransport=false;f->regionalLights={}; 
 const auto original=r.curbs;
 int index; float u,px,pz;
 while(std::cin>>index>>u>>px>>pz){
  assert(index>=0&&index<int(original.size()));
  const auto&e=original[index];V c=lerp(e.a,e.b,u),dir=(e.b-e.a);dir.y=0;dir=dir.normal();
  V away=V{px,0,pz}-V{c.x,0,c.z};away=away.normal();assert(away.span()>.99f);
  // From carriageway towards pavement: use the actual source curb segment direction,
  // camera near road side; no fabricated shelter, painted stop or buildings.
  auto eye=c-away*3.0f+dir*.15f+Y*1.2f;auto look=c+away*.7f+Y*.12f;
  f->eye=eye;f->forward=(look-eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();
  auto capture=[&](bool curbs,bool lum)->Result{
   if(curbs)r.curbs=original;else r.curbs.clear();
   f->tris.clear();for(auto& b:f->bins)b.clear();f->texmatShaded.fill(0);for(auto& row:f->hackneySamples)row.fill(0);
   f->useLuminar=lum;f->image.assign(f->width*f->height,pack({26,35,48}));f->depth.assign(f->width*f->height,0);
   size_t base=r.draw(*f,eye);f->raster();
   return {f->image,f->depth,f->tris.size(),base,f->texmatPixels()};
  };
  auto a=capture(false,true),b=capture(true,true),c2=capture(true,false),rep=capture(true,true);
  assert(a.base==b.base&&b.base==c2.base&&b.tri==c2.tri&&b.tri==rep.tri&&b.rgb==rep.rgb&&b.depth==rep.depth&&b.depth==c2.depth&&b.samples>0&&c2.samples==0);
  size_t change=0,depth=0,lumchange=0;
  for(size_t i=0;i<b.rgb.size();i++){change+=a.rgb[i]!=b.rgb[i];depth+=a.depth[i]!=b.depth[i];lumchange+=b.rgb[i]!=c2.rgb[i];}
  assert(change&&depth&&lumchange&&b.tri>a.tri);
  std::cerr<<index<<" baseDraw="<<a.base<<" submittedOff="<<a.tri<<" submittedOn="<<b.tri<<" curbChanged="<<change<<" depthChanged="<<depth<<" luminarChanged="<<lumchange<<" texmatSamples="<<b.samples<<" depthMaterialExact=1 repeatExact=1 rgbOff="<<std::hex<<hvec(a.rgb)<<" rgbOn="<<hvec(b.rgb)<<" depthOn="<<hvec(b.depth)<<std::dec<<"\n";
  std::cout<<"FRAME "<<index<<" "<<f->width<<" "<<f->height<<"\n";
  for(auto v:{a.rgb,b.rgb}) for(auto q:v){ unsigned char col[3]={uint8_t(q),uint8_t(q>>8),uint8_t(q>>16)};std::fwrite(col,1,3,stdout);}
 }
}
