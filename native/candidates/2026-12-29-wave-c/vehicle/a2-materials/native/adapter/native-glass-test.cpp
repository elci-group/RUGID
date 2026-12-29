#include <numeric>
#include "render-piccadilly.hpp"
#include "adapters/crowd.hpp"
#define TEEF_PICCADILLY_HUMAN_RENDER "human-render.hpp"
#include "adapters/draw.hpp"
#include "fleetdraw.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <chrono>
#include <iomanip>
#include "multifleet.hpp"
#include "fleet-data.hpp"
double now(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
void Frame::lensBand(int lo,int hi){}
void ppm(Frame&f,const std::string&file){std::ofstream o(file,std::ios::binary);o<<"P6\n"<<f.width<<" "<<f.height<<"\n255\n";for(auto x:f.image){unsigned char rgb[3]={uint8_t(x),uint8_t(x>>8),uint8_t(x>>16)};o.write((char*)rgb,3);}}
uint64_t hash(const void*data,size_t n){uint64_t h=1469598103934665603ULL;auto p=(const unsigned char*)data;for(size_t i=0;i<n;i++)h=(h^p[i])*1099511628211ULL;return h;}
int main(){if(const char* ex=getenv("A2_CHECK_LOAD")){FleetMesh z;std::array<FleetMesh::Pivot,4> pv{};const char* nm=getenv("A2_FIXTURE_NAME");assert(nm);bool ok=FleetMesh::load(z,nm,{3.705369f,1.549050f,1.788679f},pv,false);bool exp=std::string(ex)=="1";assert(ok==exp);assert(z.a2SourceVerified==(ok&&std::string(nm)=="AudiA2"));std::cout<<"load="<<ok<<" verified="<<z.a2SourceVerified<<" name="<<nm<<std::endl;return 0;}
 FleetDraw mini;auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});f->resolution(1);assert(f->texmatBank.enabled());f->useLuminar=true;f->brixtonMode=true;f->brixtonTransport=false;f->cycleAmbient={.70f,.81f,.95f};f->cycleSunDir=V{-.45f,.78f,-.44f}.normal();f->cycleSunTint={1.9f,1.62f,1.32f};f->cycleNight=0;f->focus=f->width*.93f;
 teef_lamps::Input ctl{};teef_lamps::State st{};
 auto render=[&](const FleetMesh* p,const char*name,int mode,int pose,float wet){
  V e=p?p->extent:V{1.9f,.75f,.95f};float d=std::max(e.x*1.72f,.95f);
  f->eye=V{(pose?-.7f:1.0f)*d,.58f*d,(pose?1.0f:.86f)*d};V look{0,e.y,0};f->forward=(look-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();
  f->a2FilmSeen.assign(f->image.size(),0);f->a2PaneTouched.assign(f->image.size(),0);f->a2Laminated.fill(0);f->a2Tempered.fill(0);f->wet=wet;f->tris.clear();for(auto&b:f->bins)b.clear();std::fill(f->depth.begin(),f->depth.end(),0.f);f->texmatShaded.fill(0);f->carMaterialPixels.fill(0);std::fill(f->image.begin(),f->image.end(),pack(V{98,115,135}));
#ifndef LEGACY_TEST
  f->usePaintLayers=mode!=0;f->forceMattePaint=mode==2;f->vehiclePaintDirt=mode==3?.65f:0.f;f->paintVisible.assign(f->image.size(),0);f->vehiclePaintWrites.fill(0);f->vehicleMatteWrites.fill(0);
#endif
  if(p)p->draw(*f,{0,0,0},.15f,1.75f,ctl,st,120);else mini.draw(*f,{0,0,0},.15f,ctl,st,120);
  f->raster();uint64_t gh=0;for(auto&t:f->tris){gh^=hash(&t.a.p,sizeof(t.a.p))+hash(&t.b.p,sizeof(t.b.p))*3+hash(&t.c.p,sizeof(t.c.p))*5;}
  if(mode==0&&pose==0)std::cout<<"BASE "<<name<<" tris "<<f->tris.size()<<" geo "<<gh<<" image "<<hash(f->image.data(),f->image.size()*4)<<" depth "<<hash(f->depth.data(),f->depth.size()*4)<<"\n";
  return std::make_tuple(f->image,f->depth,gh);
 };
 FleetMesh car;std::array<FleetMesh::Pivot,4> pv={};assert(FleetMesh::load(car,"AudiA2",{3.705369f,1.549050f,1.788679f},pv,false));assert(!car.paint.empty());assert(car.a2SourceVerified&&f->a2Glass);const bool defaultGl=f->a2Glass;f->a2Glass=false;auto a=render(&car,"AudiA2",0,0,0);auto b=render(&car,"AudiA2",1,0,0); assert(std::get<1>(a)==std::get<1>(b)&&std::get<2>(a)==std::get<2>(b));int changed=0,nonpaint=0;for(size_t i=0;i<f->image.size();i++){bool x=std::get<0>(a)[i]!=std::get<0>(b)[i];changed+=x;nonpaint+=x&&!f->paintVisible[i];}assert(changed>0&&nonpaint==0);ppm(*f,"native-stock.ppm");auto repeat=render(&car,"AudiA2",1,0,0);assert(repeat==b);auto matte=render(&car,"AudiA2",2,0,0);assert(std::get<1>(matte)==std::get<1>(b)&&std::get<0>(matte)!=std::get<0>(b));f->focus*=.70f;render(&car,"AudiA2-review",1,0,0);ppm(*f,"native-review.ppm");std::cout<<"PASS native host triangles "<<car.faces.size()<<" A/B changed pixels "<<changed<<" nonpaint changed "<<nonpaint<<" same depth and geometry; repeat exact; stock and forced matte differ\n"; 
 f->a2Glass=defaultGl;auto gl=render(&car,"A2-glass",1,0,0);auto mask=f->a2PaneTouched;auto fm=f->a2FilmSeen;
 auto lam=std::accumulate(f->a2Laminated.begin(),f->a2Laminated.end(),0ull),temp=std::accumulate(f->a2Tempered.begin(),f->a2Tempered.end(),0ull);
 assert(lam>0&&temp>0);ppm(*f,"native-transparent.ppm");
 f->a2DropFilm=true;auto plain=render(&car,"A2-clear-no-film",1,0,0);f->a2DropFilm=false;
 int film=0,filmOutside=0;for(size_t i=0;i<fm.size();++i){if(std::get<0>(gl)[i]!=std::get<0>(plain)[i]){++film;if(!fm[i])++filmOutside;}}
 assert(film>0&&filmOutside==0&&std::get<1>(plain)==std::get<1>(gl));std::cout<<"PASS film-only differential "<<film<<" changed, "<<filmOutside<<" outside film fragments, depth exact."<<std::endl;
 f->a2SkipGlass=true;auto holes=render(&car,"A2-no-panes",1,0,0);f->a2SkipGlass=false;
 int on=0,off=0;for(size_t i=0;i<mask.size();i++)if(std::get<0>(gl)[i]!=std::get<0>(holes)[i]) (++(mask[i]?on:off));assert(on>0&&!off);
 assert(std::get<1>(holes)==std::get<1>(gl));auto replay=render(&car,"A2-repeat",1,0,0);assert(replay==gl);
 f->a2CabinMarker=true;auto visible=render(&car,"A2-cabin-colour",1,0,0);int behind=0;
 for(size_t i=0;i<mask.size();i++)if(mask[i]&&std::get<0>(visible)[i]!=std::get<0>(gl)[i])++behind;
 assert(behind>0&&std::get<1>(gl)==std::get<1>(visible));f->a2CabinMarker=false;f->a2Glass=true;assert(render(&car,"A2-explicit-on",1,0,0)==gl);
 std::cout<<"PASS layered native A2 panes: "<<on<<" through-pane pixels changed vs no panes; "<<off<<" non-pane pixels changed; identical opaque depth; "<<lam<<" windscreen / "<<temp<<" other pane writes; changing only seats reached "<<behind<<" through-pane pixels; repeat exact.\n"; }
