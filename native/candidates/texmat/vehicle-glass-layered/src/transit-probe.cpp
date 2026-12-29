#include "render-piccadilly.hpp"
#include "transit-layered-adapter.hpp"
#include <cassert>
#include <chrono>
#include <fstream>
#include <memory>
double now(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
void Frame::lensBand(int,int){}
void ppm(Frame&f,const std::string&name){std::ofstream p(name,std::ios::binary);p<<"P6\n"<<f.width<<" "<<f.height<<"\n255\n";for(auto c:f.image){unsigned char a[3]={uint8_t(c),uint8_t(c>>8),uint8_t(c>>16)};p.write((char*)a,3);}assert(p.good());}
int main(int argc,char**argv){assert(argc==4);std::string name=argv[1];auto cab=name=="London2026"||name=="IFS-baseline";using transit_glazing::Source;Source type=name=="B07"?Source::B07:name=="B92"?Source::B92:name=="B23"?Source::B23:name=="London2026"?Source::London2026:Source::IFSBaseline;
 std::vector<transit_glazing::Face> src;assert(transit_glazing::load(argv[2],src,type));
 std::vector<transit_glazing::Face> negative;assert(!transit_glazing::load(argv[2],negative,type==Source::B07?Source::B92:Source::B07));
 { std::ifstream fi(argv[2],std::ios::binary);std::string bytes((std::istreambuf_iterator<char>(fi)),{});bytes[25]^=1;std::string bad=std::string(argv[3])+"/source-tamper.tri";std::ofstream fo(bad,std::ios::binary);fo.write(bytes.data(),bytes.size());fo.close();assert(!transit_glazing::load(bad.c_str(),negative,type));std::remove(bad.c_str());}
 printf("SOURCE_ADMISSION %s exact count/CRC role, wrong model and one-byte tamper rejected\n",name.c_str());
 auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});f->resolution(0);f->useLuminar=true;assert(f->texmatActive());f->haze={179,205,217};f->fogRamp=.0014f;
 const auto expected=std::count_if(src.begin(),src.end(),[](auto t){return t.role==69;});assert(expected>0);
 for(unsigned view=0;view<2;view++){
   // Source rider viewpoints when inside; actual source meshes unchanged.
   V e,target;if(!cab){if(view==0){if(name=="B92"){e={-11.82f,2.25f,.30f};target={e.x-2.55f,1.97f,e.z-2.35f};}else if(name=="B07"){e={-5.35f,2.23f,-.34f};target={e.x+2.95f,2.03f,e.z+2.4f};}else {e={-4.8f,2.28f,.33f};target={e.x+4.25f,2.12f,e.z-2.2f};}}
   else {e={4,4.5f,8.2f};target={2,1.8f,0};}}
   else{if(view==0){e={0,1.33f,-1.16f};target={.85f,1.45f,.70f};}else{e={4.55f,3.25f,5.65f};target={0,1.6f,0};}}
   f->eye=e;f->forward=(target-e).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=f->width*(view==0?.73f:.85f);
   auto render=[&](bool on,V bg,V source,bool overrideR){f->vehicleGlassEnabled=on;f->vehicleReflectionOverride=overrideR;f->vehicleReflectionRadiance=source;f->tris.clear();for(auto&b:f->bins)b.clear();f->texmatShaded.fill(0);std::fill(f->depth.begin(),f->depth.end(),0);std::fill(f->image.begin(),f->image.end(),pack(bg));
     V c=e+f->forward*22.f,r=f->right*18.f,u=f->up*12.f;f->face(c-r-u,c+r-u,c+r+u,c-r+u,bg,Frame::SOLID);
     // One physically positioned source receiver outside the real vehicle, not a postprocess overlay.
     V x=c-f->right*3.5f,rr=f->right*2.f,uu=f->up*4.f;f->face(x-rr-uu,x+rr-uu,x+rr+uu,x-rr+uu,{235,145,48},Frame::SOLID);
     auto s=transit_glazing::draw(*f,src,type,view==0);assert(s.sourceGlass==size_t(expected)&&s.unchangedNonGlass==src.size()-expected);f->raster();return s;
   };
   auto a=render(true,{40,164,108},{0,0,0},true);auto A=f->image;auto dep=f->depth;auto mask=f->vehicleGlassMask;assert(f->glassCount(f->vehicleGlassOverflow)==0);
   auto count=f->glassCount(f->vehicleGlassPixels),frags=f->glassCount(f->vehicleGlassFragments);
   assert(count>50&&frags>=count);
   render(true,{205,60,90},{0,0,0},true);auto B=f->image;assert(dep==f->depth&&mask==f->vehicleGlassMask);
   render(true,{40,164,108},{255,128,12},true);auto R=f->image;assert(dep==f->depth&&mask==f->vehicleGlassMask);
   size_t td=0,rd=0,outside=0;for(size_t i=0;i<A.size();i++){if(mask[i]){td+=A[i]!=B[i];rd+=A[i]!=R[i];}else outside+=A[i]!=R[i];}assert(td>0&&rd>0&&outside==0);
   render(true,{40,164,108},{0,0,0},false);size_t hit=f->glassCount(f->vehicleGlassRaysHit);auto native=f->image;auto nativeDepth=f->depth;ppm(*f,std::string(argv[3])+"/"+name+"-"+std::to_string(view)+"-new.ppm");
   render(false,{40,164,108},{0,0,0},false);auto legacy=f->image;ppm(*f,std::string(argv[3])+"/"+name+"-"+std::to_string(view)+"-old.ppm");
   size_t other=0,otherDepth=0;for(size_t i=0;i<A.size();i++)if(!mask[i]){other+=native[i]!=legacy[i];otherDepth+=nativeDepth[i]!=f->depth[i];}
   // Native rendering changed only the source glazing; legacy transit alpha
   // surfaces might double-face-cover a few boundary pixels; report rather than conceal.
   printf("%s view=%u source_faces=%zu explicit_glass_role69=%zu source_front_faces=%zu source_back_culled=%zu visible_pixels=%llu resolved_fragments=%llu transmit_changed=%zu reflect_changed=%zu non_glass_reflection_control_delta=%zu actual_reflect_hits=%zu old_other_pixels=%zu old_other_depth=%zu overflow=0\n",name.c_str(),view,src.size(),size_t(expected),a.submittedGlass,a.culledRear,(unsigned long long)count,(unsigned long long)frags,td,rd,outside,hit,other,otherDepth);fflush(stdout);
 }
}
