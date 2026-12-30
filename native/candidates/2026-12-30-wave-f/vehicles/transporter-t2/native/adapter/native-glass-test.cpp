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
int main(){if(const char* ex=getenv("T2VAN_CHECK_LOAD")){FleetMesh z;std::array<FleetMesh::Pivot,4> pv{};const char* nm=getenv("T2VAN_FIXTURE_NAME");assert(nm);bool ok=FleetMesh::load(z,nm,{4.48043680f,2.0377920f,2.06931520f},pv,false);bool exp=std::string(ex)=="1";assert(ok==exp);assert(z.spSourceVerified==(ok&&std::string(nm)=="TransporterT2"));std::cout<<"load="<<ok<<" verified="<<z.spSourceVerified<<" name="<<nm<<std::endl;return 0;}
 FleetDraw mini;auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});f->resolution(1);assert(f->texmatBank.enabled());f->useLuminar=true;f->brixtonMode=true;f->brixtonTransport=false;f->cycleAmbient={.70f,.81f,.95f};f->cycleSunDir=V{-.45f,.78f,-.44f}.normal();f->cycleSunTint={1.9f,1.62f,1.32f};f->cycleNight=0;f->focus=f->width*.93f;
 teef_lamps::Input ctl{};teef_lamps::State st{};
 auto render=[&](const FleetMesh* p,const char*name,int mode,int pose,float wet){
  V e=p?p->extent:V{1.9f,.75f,.95f};float d=std::max(e.x*1.72f,.95f);
  f->eye=V{(pose?-.7f:1.0f)*d,.58f*d,(f->spSourceAxes?-1.f:1.f)*(pose?1.0f:.86f)*d};V look{0,e.y,0};f->forward=(look-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();
  f->spCoverSeen.assign(f->image.size(),0);f->spFilmSeen.assign(f->image.size(),0);f->spPaneTouched.assign(f->image.size(),0);f->spLaminated.fill(0);f->spTempered.fill(0);f->wet=wet;f->tris.clear();for(auto&b:f->bins)b.clear();std::fill(f->depth.begin(),f->depth.end(),0.f);f->texmatShaded.fill(0);f->carMaterialPixels.fill(0);std::fill(f->image.begin(),f->image.end(),pack(V{98,115,135}));
#ifndef LEGACY_TEST
  f->usePaintLayers=mode!=0;f->forceMattePaint=mode==2;f->vehiclePaintDirt=mode==3?.65f:0.f;f->paintVisible.assign(f->image.size(),0);f->vehiclePaintWrites.fill(0);f->vehicleMatteWrites.fill(0);
#endif
  if(p)p->draw(*f,{0,0,0},.15f,1.75f,ctl,st,120);else mini.draw(*f,{0,0,0},.15f,ctl,st,120);
  f->raster();uint64_t gh=0;for(auto&t:f->tris){gh^=hash(&t.a.p,sizeof(t.a.p))+hash(&t.b.p,sizeof(t.b.p))*3+hash(&t.c.p,sizeof(t.c.p))*5;}
  if(mode==0&&pose==0)std::cout<<"BASE "<<name<<" tris "<<f->tris.size()<<" geo "<<gh<<" image "<<hash(f->image.data(),f->image.size()*4)<<" depth "<<hash(f->depth.data(),f->depth.size()*4)<<"\n";
  return std::make_tuple(f->image,f->depth,gh);
 };
 FleetMesh car;std::array<FleetMesh::Pivot,4> pv={};pv[0]={{1.16692f,.346823f,.75925f},.352f,1};pv[1]={{-1.27674f,.346823f,.75925f},.352f,1};pv[2]={{1.16692f,.346823f,-.740364f},.352f,1};pv[3]={{-1.27674f,.346823f,-.740364f},.352f,1};assert(FleetMesh::load(car,"TransporterT2",{4.48043680f,2.0377920f,2.06931520f},pv,false));assert(!car.paint.empty());assert(car.spSourceVerified&&f->spGlass);const bool defaultGl=f->spGlass;f->spGlass=false;
 f->spSourceAxes=true;auto a=render(&car,"TransporterT2",0,0,0);auto b=render(&car,"TransporterT2",1,0,0); assert(std::get<1>(a)==std::get<1>(b)&&std::get<2>(a)==std::get<2>(b));int changed=0,nonpaint=0;for(size_t i=0;i<f->image.size();i++){bool x=std::get<0>(a)[i]!=std::get<0>(b)[i];changed+=x;nonpaint+=x&&!f->paintVisible[i];}assert(changed>0&&nonpaint==0);ppm(*f,"native-stock.ppm");auto repeat=render(&car,"TransporterT2",1,0,0);assert(repeat==b);auto matte=render(&car,"TransporterT2",2,0,0);assert(std::get<1>(matte)==std::get<1>(b)&&std::get<0>(matte)!=std::get<0>(b));f->focus*=.70f;render(&car,"TransporterT2-review",1,0,0);ppm(*f,"native-review.ppm");std::cout<<"PASS native host triangles "<<car.faces.size()<<" A/B changed pixels "<<changed<<" nonpaint changed "<<nonpaint<<" same depth and geometry; repeat exact; stock and forced matte differ\n"; 
 f->spGlass=defaultGl;auto gl=render(&car,"T2VAN-glass",1,0,0);auto mask=f->spPaneTouched;auto fm=f->spFilmSeen;
 auto lam=std::accumulate(f->spLaminated.begin(),f->spLaminated.end(),0ull),temp=std::accumulate(f->spTempered.begin(),f->spTempered.end(),0ull);
 assert(lam>0&&temp>0);ppm(*f,"native-transparent.ppm");
 f->spDropFilm=true;auto plain=render(&car,"T2VAN-clear-no-film",1,0,0);f->spDropFilm=false;
 int film=0,filmOutside=0;for(size_t i=0;i<fm.size();++i){if(std::get<0>(gl)[i]!=std::get<0>(plain)[i]){++film;if(!fm[i])++filmOutside;}}
 assert(film>0&&filmOutside==0&&std::get<1>(plain)==std::get<1>(gl));std::cout<<"PASS film-only differential "<<film<<" changed, "<<filmOutside<<" outside film fragments, depth exact."<<std::endl;
 f->spSkipGlass=true;auto holes=render(&car,"T2VAN-no-panes",1,0,0);f->spSkipGlass=false;
 int on=0,off=0;for(size_t i=0;i<mask.size();i++)if(std::get<0>(gl)[i]!=std::get<0>(holes)[i]) (++(mask[i]?on:off));assert(on>0&&!off);
 assert(std::get<1>(holes)==std::get<1>(gl));auto replay=render(&car,"T2VAN-repeat",1,0,0);assert(replay==gl);
 f->spCabinMarker=true;auto visible=render(&car,"T2VAN-cabin-colour",1,0,0);int behind=0;
 for(size_t i=0;i<mask.size();i++)if(mask[i]&&std::get<0>(visible)[i]!=std::get<0>(gl)[i])++behind;
 assert(behind>0&&std::get<1>(gl)==std::get<1>(visible));f->spCabinMarker=false;f->spGlass=true;assert(render(&car,"T2VAN-explicit-on",1,0,0)==gl);
 std::cout<<"PASS layered native T2VAN panes: "<<on<<" through-pane pixels changed vs no panes; "<<off<<" non-pane pixels changed; identical opaque depth; "<<lam<<" windscreen / "<<temp<<" other pane writes; changing only selected seat parts reached "<<behind<<" through-pane pixels; repeat exact.\n";
 assert(f->spCovers);auto real=render(&car,"covered",1,0,0);auto seen=f->spCoverSeen;
 f->spNoCover=true;auto none=render(&car,"bare optics",1,0,0);f->spNoCover=false;
 unsigned dif=0,outside=0,through=0;for(size_t i=0;i<seen.size();i++)if(std::get<0>(real)[i]!=std::get<0>(none)[i]){++dif;outside+=!seen[i];}
 assert(dif>0&&!outside&&std::get<1>(real)==std::get<1>(none));
 f->spMarkerLamps=true;auto energy=render(&car,"backing-marker",1,0,0);f->spMarkerLamps=false;for(size_t i=0;i<seen.size();i++)through+=seen[i]&&std::get<0>(energy)[i]!=std::get<0>(real)[i];
 assert(through&&std::get<1>(real)==std::get<1>(energy));f->spCovers=false;auto legacy=render(&car,"opaque-source-covers",1,0,0);f->spCovers=true;
 unsigned legacyDelta=0;for(size_t i=0;i<seen.size();i++)legacyDelta+=std::get<0>(legacy)[i]!=std::get<0>(real)[i];assert(legacyDelta>0&&render(&car,"repeat-source-covers",1,0,0)==real);

 // Matched-pose user control, not diagnostic magenta. Head and brake backings derive from the separate source lamp mesh.
 auto testLamp=[&](bool rear){int pose=rear?1:0;ctl.dipped=false;ctl.main=false;ctl.serviceBrake=0;auto baseline=render(&car,"lamps off",1,pose,0);auto covers=f->spCoverSeen;
 if(rear)ctl.serviceBrake=1;else ctl.dipped=true;auto on=render(&car,"actual lamp on",1,pose,0);unsigned delta=0,seen=0;
 for(size_t i=0;i<covers.size();i++){if(std::get<0>(baseline)[i]!=std::get<0>(on)[i]){++delta;seen+=covers[i]!=0;}}
 assert(delta>0&&seen>0&&std::get<1>(baseline)==std::get<1>(on)&&std::get<2>(baseline)==std::get<2>(on));std::cout<<"PASS "<<(rear?"service brake":"dipped headlamps")<<" "<<delta<<" pixels changed, "<<seen<<" under source cover; geometry and opaque depth exact."<<std::endl;
 };testLamp(false);testLamp(true);ctl.serviceBrake=0;ctl.dipped=true;render(&car,"verified-final",1,0,0);
 ppm(*f,"native-transparent.ppm");std::cout<<"PASS polycarbonate source covers "<<dif<<" changed vs bare, "<<outside<<" off-target; no opaque depth change; "<<through<<" backing-marker pixels visible through covers; "<<legacyDelta<<" opaque-to-clear RGB pixels; repeat exact. No photometric beam or material certification."<<std::endl; }
