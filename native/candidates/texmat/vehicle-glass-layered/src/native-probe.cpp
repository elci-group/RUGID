#include "render-piccadilly.hpp"
#include <cassert>
#define TEEF_PICCADILLY_HUMAN_RENDER "human-render.hpp"
#include "adapters/draw.hpp"
#include "adapters/fleetdraw.hpp"
#include "multifleet.hpp"
#include "fleet-data.hpp"
#include <chrono>
#include <memory>
#include <cassert>
#include <fstream>
#include <set>
#include <map>
double now(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
void Frame::lensBand(int lo,int hi){}
void ppm(Frame&f,const char*name){std::ofstream p(name,std::ios::binary);p<<"P6\n"<<f.width<<" "<<f.height<<"\n255\n";for(auto c:f.image){unsigned char rgb[3]={uint8_t(c),uint8_t(c>>8),uint8_t(c>>16)};p.write((char*)rgb,3);}assert(p.good());}
void clear(Frame&f,V background){f.tris.clear();for(auto& b:f.bins)b.clear();std::fill(f.depth.begin(),f.depth.end(),0.f);std::fill(f.image.begin(),f.image.end(),pack(background));f.texmatShaded.fill(0);f.carMaterialPixels.fill(0);}
void card(Frame&f,float x,float y,float z,float w,float h,int tex,V col,float angle=0){
 V p[4]={{x-w,y-h,z-w*angle},{x+w,y-h,z+w*angle},{x+w,y+h,z+w*angle},{x-w,y+h,z-w*angle}};
 auto q=[&](int j){return Point{f.camera(p[j]),float(j%2),float(j/2),col};};f.tri(q(0),q(1),q(2),tex,.5f);f.tri(q(0),q(2),q(3),tex,.5f);
}
int main(int argc,char**argv){
 assert(argc>=2);auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});f->useLuminar=true;assert(f->texmatActive());f->resolution(0);f->eye={0,0,0};f->forward={0,0,1};f->right={1,0,0};f->up={0,1,0};f->focus=480;f->haze={120,140,160};
 auto fixture=[&](bool on,V B,V R,bool occ){f->vehicleGlassEnabled=on;f->vehicleReflectionOverride=true;f->vehicleReflectionRadiance=R;clear(*f,B);
  card(*f,-1.25f,0,5.5f,.72f,.72f,Frame::SOLID,B);
  card(*f,-1.25f,0,4,.50f,.50f,Frame::vehicleGlassTex(vehicle_texmat::Profile::Laminated),{64,74,82},.32f);
  card(*f,-1.25f,0,4.65f,.50f,.50f,Frame::vehicleGlassTex(vehicle_texmat::Profile::Tempered),{64,74,82},.22f);
  card(*f,0,0,4,.50f,.50f,Frame::CAR_LAMP,{230,210,180});
  card(*f,1.4f,0,4,.50f,.50f,Frame::BRIXTON_GLASS,{209,227,237});
  if(occ)card(*f,-1.25f,0,3.2f,.16f,.23f,Frame::SOLID,{120,90,72});
  f->raster();return f->image;};
 auto dark=fixture(true,{20,230,35},{0,0,0},false);auto mask=f->vehicleGlassMask;auto d=f->depth;
 auto refl=fixture(true,{20,230,35},{255,0,0},false);assert(f->depth==d&&f->vehicleGlassMask==mask);
 auto tran=fixture(true,{230,20,220},{255,0,0},false);assert(f->depth==d&&f->vehicleGlassMask==mask);
 auto onMask=f->vehicleGlassMask;auto n=f->glassCount(f->vehicleGlassPixels),frags=f->glassCount(f->vehicleGlassFragments);assert(n>1000&&frags>n&&f->glassCount(f->vehicleGlassOverflow)==0);
 size_t reflDelta=0,transDelta=0,otherDelta=0;for(size_t i=0;i<mask.size();i++){if(mask[i]){reflDelta+=dark[i]!=refl[i];transDelta+=refl[i]!=tran[i];}else otherDelta+=dark[i]!=refl[i];}
 assert(reflDelta>1000&&transDelta>1000&&otherDelta==0);ppm(*f,(std::string(argv[1])+"/cards-trans.ppm").c_str());
 auto blocked=fixture(true,{20,230,35},{255,0,0},true);size_t occluded=0;for(size_t i=0;i<mask.size();i++)occluded+=mask[i]&&!f->vehicleGlassMask[i];assert(occluded>1000);ppm(*f,(std::string(argv[1])+"/cards-blocked.ppm").c_str());
 auto legacy=fixture(false,{20,230,35},{255,0,0},true);auto oldDepth=f->depth;
 auto legacy2=fixture(false,{20,230,35},{0,0,0},true);assert(legacy==legacy2&&oldDepth==f->depth);
 // Exact building/lamp unaffected by switching glass optical state for separate panes.
 auto enabled=fixture(true,{20,230,35},{255,0,0},true);size_t other=0;for(size_t i=0;i<enabled.size();i++)if(i%f->width>410)other+=enabled[i]!=legacy[i]||f->depth[i]!=oldDepth[i];assert(other==0);
 printf("fixture vehicle glass pixels=%zu ordered fragment_count=%zu independent_reflect_delta=%zu independent_transmit_delta=%zu reflection_nonglass_delta=%zu occluded_vehicle_pixels=%zu lamp_shop_exact=%zu\n",n,frags,reflDelta,transDelta,otherDelta,occluded,other);fflush(stdout);
 // Actual existing native mesh families, no synthetic vehicle geometry.
 auto fleet=loadAll();FleetDraw mini;assert(mini.load("mini.triz","mini-atlas.rgbz","adapters/mini.mask"));
 printf("loaded actual fleet=%zu MINI source_triangles=%zu\n",fleet.size(),mini.triangles.size());fflush(stdout);
 unsigned totalWindowModels=0,totalNoWindow=0;uint64_t pixels=0,fragments=0,rayHit=0,rayMiss=0;std::map<unsigned,size_t> profileFaces;
 auto test=[&](const std::string&name,V size,auto draw,size_t expected,unsigned view){
  float L=max(size.x,max(size.y,size.z));V look{0,size.y*.54f,0};
  f->eye=look+(view?V{.32f, .19f,1.55f}:V{1.18f,.32f,1.1f})*L; f->forward=(look-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=f->width*.87f;
  f->vehicleReflectionOverride=false;f->haze={120,140,160};
  auto render=[&](bool on,V backdrop){f->vehicleGlassEnabled=on;clear(*f,backdrop);
   V centre=look+f->forward*(L*2.4f),r=f->right*L*.8f,u=f->up*L*.65f;
   // Source receiver physically outside vehicle; contrasting geometry behind and beside the real model.
   f->face(centre-r-u,centre+r-u,centre+r+u,centre-r+u,backdrop,Frame::SOLID);
   // Two external reflectors in screen view (rich coloured actual shaded source faces).
   V base=look-f->right*(L*.75f)+f->forward*(L*.45f);f->face(base-f->up*(L*.45f),base+f->up*(L*.45f),base+f->up*(L*.45f)+f->right*(L*.3f),base-f->up*(L*.45f)+f->right*(L*.3f),{226,123,54},Frame::SOLID);
   f->face({-L*3,-.025f,-L*3},{L*3,-.025f,-L*3},{L*3,-.025f,L*3},{-L*3,-.025f,L*3},{151,155,163},Frame::SOLID);
   draw();size_t window=0;for(auto&t:f->tris)if(Frame::layeredVehicleID(t.tex)){++window;if(view==0)++profileFaces[t.tex-Frame::VEHICLE_GLASS_FIRST];}
   f->raster();return std::pair<std::vector<U>,size_t>(f->image,window);};
  auto old=render(false,{44,185,94});auto oldD=f->depth;auto A=render(true,{44,185,94});auto m=f->vehicleGlassMask;auto depthA=f->depth;auto count=f->glassCount(f->vehicleGlassPixels),frag=f->glassCount(f->vehicleGlassFragments),hits=f->glassCount(f->vehicleGlassRaysHit),miss=f->glassCount(f->vehicleGlassRaysMiss),overflow=f->glassCount(f->vehicleGlassOverflow);
  uint64_t shifted=f->glassCount(f->vehicleGlassTransmittedShift),coalesced=f->glassCount(f->vehicleGlassCoalesced);
  assert(overflow==0);auto B=render(true,{219,61,75});
  size_t changed=0,backgroundSensitive=0,nonglass=0,nonglassDepth=0;for(size_t i=0;i<A.first.size();i++){bool g=!m.empty()&&m[i];if(g){changed+=old.first[i]!=A.first[i];backgroundSensitive+=A.first[i]!=B.first[i];}else if(expected||old.first.size()==A.first.size()){nonglass+=old.first[i]!=A.first[i];nonglassDepth+=oldD[i]!=depthA[i];}}
  assert(nonglass==0&&nonglassDepth==0);if(!expected){assert(count==0&&A.first==old.first&&depthA==oldD);if(view==0)totalNoWindow++;}else {
   assert(A.second>0);if(count){assert(changed>0&&frag>=count);pixels+=count;fragments+=frag;rayHit+=hits;rayMiss+=miss;}if(view==0)totalWindowModels++;
  }
  if(view==0){render(false,{44,185,94});if(name=="Bus"||name=="Prius"||name=="MINI"||name=="TX"||name=="Truck"||name=="Tesla"){ppm(*f,(std::string(argv[1])+"/"+name+"-old.ppm").c_str());render(true,{44,185,94});ppm(*f,(std::string(argv[1])+"/"+name+"-new.ppm").c_str());}}
  printf("model=%s view=%u source_window_faces=%zu visible_glass_triangles=%zu pixels=%llu fragments=%llu background_sensitive=%zu old_to_new=%zu nondraw_changed=%zu nondraw_depth=%zu reflected_hit=%llu reflected_miss=%llu shifted=%llu coalesced=%llu overflow=%llu\n",name.c_str(),view,expected,A.second,(unsigned long long)count,(unsigned long long)frag,backgroundSensitive,changed,nonglass,nonglassDepth,(unsigned long long)hits,(unsigned long long)miss,(unsigned long long)shifted,(unsigned long long)coalesced,(unsigned long long)overflow);fflush(stdout);
 };
 teef_lamps::Input input{};teef_lamps::State state{};
 for(auto&m:fleet){size_t w=0;for(auto&t:m.faces)w+=t.role==79&&t.lamp==0;
  for(unsigned view=0;view<2;view++)test(m.name,m.extent*2.f,[&](){m.draw(*f,{0,0,0},0,0,input,state,0);},w,view);
 }
 size_t wm=0;for(auto&t:mini.triangles)wm+=t.window;assert(wm==1284);
 for(unsigned view=0;view<2;view++)test("MINI",{3.9f,1.45f,1.85f},[&](){mini.draw(*f,{0,0,0},0,input,state,0);},wm,view);
 assert(totalWindowModels==18&&totalNoWindow==4&&pixels>10000&&rayHit>0);
 printf("PASS actual_window_models=%u actual_glassless_models=%u visible_glass_pixels=%llu layer_resolved_fragments=%llu scene_reflection_hits=%llu ambient_miss=%llu\n",totalWindowModels,totalNoWindow,(unsigned long long)pixels,(unsigned long long)fragments,(unsigned long long)rayHit,(unsigned long long)rayMiss);
 for(auto q:profileFaces)printf("profile=%u native_visible_faces=%zu\n",q.first,q.second);
}
