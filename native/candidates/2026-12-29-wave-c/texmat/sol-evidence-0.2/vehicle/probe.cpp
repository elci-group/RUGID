#include "render-piccadilly.hpp"
#include <cassert>
#define TEEF_PICCADILLY_HUMAN_RENDER "human-render.hpp"
#include "adapters/draw.hpp"
#include "adapters/fleetdraw.hpp"
#include "multifleet.hpp"
#include <chrono>
#include <memory>
double now(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
void Frame::lensBand(int,int){}
void clear(Frame&f,V background){f.tris.clear();for(auto& b:f.bins)b.clear();std::fill(f.depth.begin(),f.depth.end(),0.f);std::fill(f.image.begin(),f.image.end(),pack(background));f.texmatShaded.fill(0);f.carMaterialPixels.fill(0);}
struct Out{std::vector<U> image;std::vector<float> depth;std::vector<uint8_t> front;size_t submitted;size_t emit;};
int main(int argc,char**argv){
 if(argc>1&&!strcmp(argv[1],"profiles")){for(unsigned p=0;p<14;p++)for(unsigned i=1;i<=1000;i++)for(bool reverse:{false,true}){auto q=Frame::glassOptics(p,i/1000.f,reverse);for(auto&v:{q.R,q.T,q.A})fwrite(v.data(),sizeof(double),3,stdout);fwrite(&q.lateralOffsetM,sizeof(double),1,stdout);}return 0;}
 auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});f->useLuminar=true;assert(f->texmatActive());f->resolution(1);assert(f->width==1280&&f->height==720);
 FleetMesh m;assert(FleetMesh::load(m,"Mustang",V{4.48380280f,1.23648691f,1.80095077f},std::array<FleetMesh::Pivot,4>{},false));assert(m.faces.size()==16927);
#ifdef MUSTANG_PROBE
 assert(m.mustangFrontTrusted);
 assert(mustang_front::validate(m.faces,719715788));assert(!mustang_front::validate(m.faces,719715789));
 auto orig=m.faces[16187];m.faces[16187].role=80;assert(!mustang_front::validate(m.faces,719715788));m.faces[16187]=orig;
 for(unsigned i=1;i<=1000;i++){auto a=vehicle_texmat::solve(vehicle_texmat::stack(vehicle_texmat::Profile::LampMustang),i/1000.);auto q=Frame::glassOptics(14,i/1000.,false);for(int c=0;c<3;c++){assert(a.R[c]>=0&&a.T[c]>0&&a.A[c]>=0&&std::abs(a.R[c]+a.T[c]+a.A[c]-1)<1e-12);assert(std::abs(q.R[c]+q.T[c]+q.A[c]-1)<1e-12);}}
#endif
 auto source=m.faces;
 auto emitRaw=[&](const Out&o){fwrite(o.image.data(),sizeof(U),o.image.size(),stdout);fwrite(o.depth.data(),sizeof(float),o.depth.size(),stdout);};
 V size=m.extent*2;float L=max(size.x,max(size.y,size.z));V look{0,size.y*.50f,0};const V eyes[]={{1.18f,.10f,.02f},{1.18f,.18f,.68f},{-1.18f,.18f,.50f}};
 size_t total=0,lampDelta=0;
 for(unsigned view=0;view<3;view++){
 f->eye=look+eyes[view]*L;f->forward=(look-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=f->width*.87f;f->vehicleReflectionOverride=false;f->haze={120,140,160};
 auto render=[&](bool active,bool layered,bool dipped,bool omit){
#ifdef MUSTANG_PROBE
 m.mustangFrontOptic=active;m.omitFrontProbe=omit;
#endif
 f->vehicleGlassEnabled=layered;const V bg{44,185,94};clear(*f,bg);
 V centre=look+f->forward*(L*2.4f),r=f->right*L*.8f,u=f->up*L*.65f;f->face(centre-r-u,centre+r-u,centre+r+u,centre-r+u,bg,Frame::SOLID);
 f->face({-L*3,-.025f,-L*3},{L*3,-.025f,-L*3},{L*3,-.025f,L*3},{-L*3,-.025f,L*3},{151,155,163},Frame::SOLID);
 teef_lamps::Input ctl{};ctl.dipped=dipped;teef_lamps::State state{};m.draw(*f,{0,0,0},0,0,ctl,state,0);
 unsigned front=0,em=0;for(auto&t:f->tris){em+=t.tex==Frame::CAR_LAMP;
#ifdef MUSTANG_PROBE
 front+=t.tex==Frame::vehicleGlassTex(vehicle_texmat::Profile::LampMustang);
#endif
 }
 f->raster();assert(f->glassCount(f->vehicleGlassOverflow)==0);std::vector<uint8_t> pix(f->image.size());
#ifdef MUSTANG_PROBE
 if(active&&layered&&!omit)for(int lo=0;lo<f->height;lo+=f->lines){int hi=std::min(lo+f->lines,f->height);std::vector<Frame::VehicleFrag> g;bool over=false;
 for(int i:f->bins[lo/f->lines])if(f->tris[i].tex==Frame::vehicleGlassTex(vehicle_texmat::Profile::LampMustang))f->collectVehicle(f->tris[i],lo,hi,g,size_t(f->width)*(hi-lo)*Frame::MaxFragmentsPerPixel,over);
 assert(!over);for(auto q:g)pix[q.pixel]=1;
 }
#endif
 return Out{f->image,f->depth,pix,front,em};
 };
 auto legacy=render(false,false,true,false),off=render(false,true,true,false);
 if(argc>1&&!strcmp(argv[1],"baseline")){emitRaw(legacy);emitRaw(off);continue;}
#ifdef MUSTANG_PROBE
 auto legacyOpt=render(true,false,true,false);assert(legacy.image==legacyOpt.image&&legacy.depth==legacyOpt.depth);
 auto on=render(true,true,true,false),repeat=render(true,true,true,false),none=render(true,true,true,true),unlit=render(true,true,false,false);
 assert(on.image==repeat.image&&on.depth==repeat.depth&&on.front==repeat.front&&on.depth==none.depth);
 assert(on.emit==none.emit&&on.emit<=off.emit);size_t changed=0,outside=0,seen=0,litchange=0;
 for(size_t i=0;i<on.image.size();i++){bool d=on.image[i]!=none.image[i];changed+=d;outside+=d&&!on.front[i];seen+=on.front[i];litchange+=on.front[i]&&on.image[i]!=unlit.image[i];}
 // Other glazing receives its own independently resolved ambient/reflection;
 // the isolated front lens can only change its receiver mask.
 assert(outside==0);if(view<2)assert(changed&&seen&&litchange);total+=changed;lampDelta+=litchange;
 assert(memcmp(source.data(),m.faces.data(),source.size()*sizeof(FleetMesh::Tri))==0);
 fprintf(stderr,"view=%u tagged=%zu visible_front=%zu changed_vs_no_front=%zu outside=%zu emitter_draws=%zu old_emitter_draws=%zu on_off_front_pixels=%zu depth_no_front_exact=1 legacy_exact=1 replay=1\n",view,on.submitted,seen,changed,outside,on.emit,off.emit,litchange);
 if(argc>1&&!strcmp(argv[1],"pair")){emitRaw(off);emitRaw(on);emitRaw(none);emitRaw(unlit);}
#endif
 }
#ifdef MUSTANG_PROBE
 if(!(argc>1&&!strcmp(argv[1],"baseline")))assert(total&&lampDelta);
#endif
}
