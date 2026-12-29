#include "render.hpp"
#include "native-adapter.hpp"
#include <chrono>
#include <cassert>
double now(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
int main(int argc,char**argv){
 using namespace teef_roadlife;assert(argc==2);Adapter adapter;assert(adapter.admitFox(argv[1]));auto&bank=adapter.fox;auto&gate=adapter.population.assets;
 Cell cell;cell.id=1;cell.mode=Authority::Physical;assert(adapter.population.add(cell));Animal actor;actor.id=555;actor.kind=Species::Fox;actor.cell=1;actor.p={0,.24,0};assert(adapter.population.add(actor)&&adapter.beginTick(1));
 assert(adapter.actorPose(555,V{0,.24f,0},V{},1));auto hit=adapter.contact(555,444,1,V{-1.26f,.24f,0},V{-1.16f,.24f,0},V{12.f,0,0},V{1,.5f,1},0,1000,true);assert(hit.contact&&hit.event);
 unsigned staged=0;assert(adapter.draw(555,[&](const FoxTriangle&){staged++;})&&staged==FoxTriangles);assert(adapter.observation(555,{true,true,1}).observed==Seen::Witness);assert(adapter.beginTick(1501));assert(adapter.observation(555,{true,false,1501}).observed==Seen::Discovered);assert(adapter.population.events.size()==1);
 printf("NATIVE_ADAPTER contact=1 incident=%llu sharedWitnessDiscovery=1 drawFaces=%u\n",(unsigned long long)hit.event,staged);
 auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});f->resolution(0);f->useLuminar=true;assert(f->texmatActive()&&f->texmatBank.tile(83));
 f->useLuminar=true;f->t=12;f->wet=0;f->fogRamp=0;f->haze={137,153,164};V target{0,.25f,.17f};f->eye=target+V{-1.30f,.3f,.65f};f->forward=(target-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=f->width*.94f;
 V light=target+V{-2.2f,3.2f,1.7f};f->regionalLights.push_back({light,100.f});std::vector<unsigned> original,changed;
 // Intact standing source mesh in plain test space, not an incident or carcass illustration.
 // Render baseline, bounded deformation at a canonical field value, repeat.
 Animal a;a.kind=Species::Fox;a.p={0,.23,.18};a.compressionAxis={1,0,0};
 for(int k=0;k<4;k++){
  auto start=now();a.compression=k==0?0:.07;f->useLuminar=k!=3;
  f->tris.clear();for(auto&b:f->bins)b.clear();f->image.assign(f->width*f->height,pack(V{54,62,73}));f->depth.assign(f->image.size(),0);f->texmatShaded.fill(0);
  unsigned emitted=0;assert(bank.forEach(a,gate,[&](const FoxTriangle&t){auto point=[&](int i){const auto&q=t.pts[i];V p{q.x,q.y,q.z};V n{q.nx,q.ny,q.nz};float lum=.72f+.36f*::clamp(n.dot((light-p).normal()));return Point{f->camera(p),q.u,q.v,V{q.r,q.g,q.b}*lum};};f->tri(point(0),point(1),point(2),Frame::DIESEL_FIRST+t.role-66,.03f);emitted++;}));assert(emitted==FoxTriangles);
  f->raster();uint64_t h=14695981039346656037ull;size_t pixels=0,diff=0;for(size_t i=0;i<f->image.size();i++){auto q=f->image[i];h=(h^q)*1099511628211ull;pixels+=q!=pack(V{54,62,73});if(k)diff+=q!=original[i];}
  if(k==0)original=f->image;else if(k==1){changed=f->image;assert(diff>100);}else if(k==2)assert(f->image==changed);else{assert(f->image!=changed);assert(f->texmatPixels()==0);}
  printf("NATIVE_FRAME pass=%d Luminar=%d submitted=%zu visible=%zu baselineChanged=%zu texmatSamples=%llu hash=%016llx elapsedMS=%.2f\n",k,f->useLuminar,f->tris.size(),pixels,diff,(unsigned long long)f->texmatPixels(),(unsigned long long)h,(now()-start)*1000);
 }
 // No requested graphic incident imagery produced; proof is exact numeric/RGB hash.
}
