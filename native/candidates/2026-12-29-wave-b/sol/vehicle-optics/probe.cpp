#include "render-piccadilly.hpp"
#include <cassert>
#define TEEF_PICCADILLY_HUMAN_RENDER "human-render.hpp"
#include "adapters/draw.hpp"
#include "adapters/fleetdraw.hpp"
#include "multifleet.hpp"
#include "fleet-data.hpp"
#include <chrono>
#include <memory>
double now(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
void Frame::lensBand(int,int){}
void clear(Frame&f,V background){f.tris.clear();for(auto& b:f.bins)b.clear();std::fill(f.depth.begin(),f.depth.end(),0.f);std::fill(f.image.begin(),f.image.end(),pack(background));f.texmatShaded.fill(0);f.carMaterialPixels.fill(0);}
int main(){
 auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});f->useLuminar=true;assert(f->texmatActive());f->resolution(1);assert(f->width==1280&&f->height==720);
 assert(sol_lens::enabled());
 auto fleet=loadAll();
 uint64_t energyChecks=0;
 for(unsigned p=10;p<=13;p++)for(unsigned i=1;i<=1000;i++){
  auto st=vehicle_texmat::stack(vehicle_texmat::Profile(p));assert(st.n==1);auto a=vehicle_texmat::solve(st,i/1000.);auto q=Frame::glassOptics(p,i/1000.,false);for(int c=0;c<3;c++){assert(a.R[c]>=0&&a.T[c]>0&&a.A[c]>=0&&std::abs(a.R[c]+a.T[c]+a.A[c]-1)<1e-12);assert(std::abs(q.R[c]+q.T[c]+q.A[c]-1)<1e-12);energyChecks+=2;}
 }
 uint64_t totalChanged=0,totalVisible=0,totalRoles=0,views=0;
 for(auto&m:fleet)if(auto o=m.lensOwner){
  auto bytes=m.faces;assert(sol_lens::validate(o,m.faces.data(),m.faces.size(),o->crc));assert(!sol_lens::validate(o,m.faces.data(),m.faces.size(),o->crc^1));assert(!sol_lens::validate(o,m.faces.data(),m.faces.size()-1,o->crc));for(auto r:o->ranges)if(r.count){auto old=m.faces[r.first];m.faces[r.first].role=80;assert(!sol_lens::validate(o,m.faces.data(),m.faces.size(),o->crc));m.faces[r.first]=old;m.faces[r.first].lamp=2;assert(!sol_lens::validate(o,m.faces.data(),m.faces.size(),o->crc));m.faces[r.first]=old;}
  assert(std::memcmp(bytes.data(),m.faces.data(),bytes.size()*sizeof(FleetMesh::Tri))==0);totalRoles+=o->lens;
  V size=m.extent*2;float L=max(size.x,max(size.y,size.z));V look{0,size.y*.54f,0};
  for(unsigned view=0;view<3;view++){
   const V eyes[]={{1.18f,.22f,.60f},{.42f,.17f,1.25f},{-1.18f,.24f,.64f}};
   f->eye=look+eyes[view]*L;f->forward=(look-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=f->width*.87f;f->vehicleReflectionOverride=false;f->haze={120,140,160};
   teef_lamps::Input input{};teef_lamps::State state{};const V bg{44,185,94};
   auto render=[&](bool repair,bool layered){
    m.lensRepair=repair;f->vehicleGlassEnabled=layered;clear(*f,bg);
    V centre=look+f->forward*(L*2.4f),r=f->right*L*.8f,u=f->up*L*.65f;
    f->face(centre-r-u,centre+r-u,centre+r+u,centre-r+u,bg,Frame::SOLID);
    V base=look-f->right*(L*.75f)+f->forward*(L*.45f);f->face(base-f->up*(L*.45f),base+f->up*(L*.45f),base+f->up*(L*.45f)+f->right*(L*.3f),base-f->up*(L*.45f)+f->right*(L*.3f),{226,123,54},Frame::SOLID);
    f->face({-L*3,-.025f,-L*3},{L*3,-.025f,-L*3},{L*3,-.025f,L*3},{-L*3,-.025f,L*3},{151,155,163},Frame::SOLID);
    m.draw(*f,{0,0,0},0,0,input,state,0);f->raster();
   };
   render(false,false);auto legacy=f->image;auto ld=f->depth;render(true,false);assert(legacy==f->image&&ld==f->depth);
   render(false,true);auto old=f->image;auto od=f->depth;auto om=f->vehicleGlassMask;auto nt=f->tris.size();std::vector<int> ot;for(auto&t:f->tris)ot.push_back(t.tex);assert(f->glassCount(f->vehicleGlassOverflow)==0);
   render(true,true);auto A=f->image;auto ad=f->depth;auto am=f->vehicleGlassMask;auto ray=f->glassCount(f->vehicleGlassRaysHit);assert(f->glassCount(f->vehicleGlassOverflow)==0);assert(od==ad&&om==am&&nt==f->tris.size());
   size_t retyped=0;for(size_t i=0;i<nt;i++){auto&t=f->tris[i];if(t.tex!=ot[i]){assert(Frame::layeredVehicleID(ot[i])&&t.tex==Frame::VEHICLE_GLASS_FIRST+o->profile);++retyped;}}
   std::vector<uint8_t> visible(A.size());
   // Exact same raster fragment collector, only corrected lens profile; independently scope delta.
   for(int lo=0;lo<f->height;lo+=f->lines){int hi=std::min(lo+f->lines,f->height);std::vector<Frame::VehicleFrag> g;bool over=false;
    for(int i:f->bins[lo/f->lines])if(f->tris[i].tex==Frame::VEHICLE_GLASS_FIRST+o->profile)f->collectVehicle(f->tris[i],lo,hi,g,size_t(f->width)*(hi-lo)*Frame::MaxFragmentsPerPixel,over);
    assert(!over);for(auto q:g)visible[q.pixel]=1;
   }
   size_t changed=0,vis=0,outside=0,otherGlass=0;
   for(size_t i=0;i<A.size();i++){changed+=old[i]!=A[i];vis+=visible[i];outside+=!visible[i]&&old[i]!=A[i];otherGlass+=!visible[i]&&am[i];}
   assert(outside==0&&retyped>0&&vis>=changed);if(m.name!="BMW"||view==0)assert(changed>0);render(true,true);assert(A==f->image&&ad==f->depth&&am==f->vehicleGlassMask);
   assert(std::memcmp(bytes.data(),m.faces.data(),bytes.size()*sizeof(FleetMesh::Tri))==0);
   totalChanged+=changed;totalVisible+=vis;++views;
   printf("%s view=%u repaired_source=%u postclip_retyped=%zu visible_lens_pixels=%zu lens_changed=%zu unaffected_cabin_glass_pixels=%zu outside_lens_delta=%zu depth_delta=0 legacy_exact=1 repeat_exact=1 actual_reflection_hits=%llu overflow=0\n",m.name.c_str(),view,o->lens,retyped,vis,changed,otherGlass,outside,(unsigned long long)ray);fflush(stdout);
  }
 }
 assert(totalRoles==7212&&views==12);printf("PASS roles=%llu views=%llu lens_changed=%llu visible_lens=%llu energy_checks=%llu\n",(unsigned long long)totalRoles,(unsigned long long)views,(unsigned long long)totalChanged,(unsigned long long)totalVisible,(unsigned long long)energyChecks);
}
