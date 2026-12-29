#include <cassert>
#include "render.hpp"
#include "building_detail.hpp"
#include "east_terrain.hpp"
#include "east_structures.hpp"
#include "route-context.hpp"
#include "route-surfaces.hpp"
#include "race.hpp"
#include "canvas.hpp"

#include <chrono>
#include <memory>
#include <iomanip>
#include <iostream>
#include <functional>
double now(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
struct GroundSample{double h;int role;bool valid;};
#include "car2.hpp"
#include "shadow_hull.hpp"
struct World {
 teef_east::TerrainLayer terrain{"assets/route-terrain.tld"};RouteSurfaces surfaces;RouteContext context;
 race::Course course;CarModel car;std::unique_ptr<Park> park;std::unique_ptr<Frame> f;
 bool load(const char*coursepath,const char*carpath){
   if(!terrain.ready||!surfaces.load("assets",terrain)||!context.load("assets/context.txt")||!course.load(coursepath)||!car.load(carpath)||!car.buildVertexCache())return false;
   // Independent full course sample on the very same native surface mesh, using eight 1.4m probes per centre.
   double minH=1e9,maxH=-1e9;
   for(V p:course.p)for(int j=-1;j<8;j++){V q=p+(j<0?V{0,0,0}:dir(j*pi/4)*1.40f);auto at=ground(q);if(!at.valid||at.role!=31)return false;minH=std::min(minH,at.h);maxH=std::max(maxH,at.h);}
   fprintf(stderr,"Course native coverage %zu centre samples, %zu contact-margin samples, height %.3f..%.3fm\n",course.p.size(),course.p.size()*9,minH,maxH);
   const auto& bank=teef_blend::Bundle::landmarks(false);const auto& south=teef_blend::Bundle::south();const auto& stations=teef_blend::Bundle::routeStations();
   if(bank.assets.size()!=192||south.assets.size()!=11||stations.assets.size()!=8)return false;
   park=std::make_unique<Park>();f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});f->resolution(1); // 1280x720
   f->readDistrictArt();f->southMode=true;f->routeMode=true;f->hackneyMode=true;f->routeContinuousGround=true;f->narrowDaylight=true;f->useCharacterShadows=false;
   f->useLuminar=true;f->highburyDay=true;f->routeDusk=false;f->brixtonMode=false;
   if(!f->texmatActive()||!f->useDistrictArt||!f->loadHackney())return false;const char* normal=getenv("TEEF_HATCH_TIRE_NORMAL");if(!normal||!f->loadHatchTireNormal(normal))return false;
   File("font.raw").array(f->font,1024*1024);
   f->haze={164,186,207};f->fogRamp=.0020f;f->wet=0;
   f->routeCoverage=[&](V x){return surfaces.roleAt(x)>=0;};
   return true;
 }
 GroundSample ground(V p)const {auto q=terrain.sample(p);int role=surfaces.roleAt(p);return {q.valid?(role>=0?surfaces.level(p,role,terrain):q.h):0.,role,q.valid};}
 bool reset(race::Vehicle&v,bool ice=false,bool assist=false,bool multi=false){v=race::Vehicle{};v.setup(course,ground(course.p[0]).h);if(multi){if(!v.configureTransmission())return false;}else if(ice&&!v.configureGenericIce(assist))return false;return v.initialise([&](V p){return ground(p);});}
 void render(race::Vehicle&v,bool luminar,bool hud,int cam=0,bool gpu=false,bool retained=false){
   Frame& F=*f;F.useLuminar=luminar;F.t=v.clock;F.gpuExportOnly=gpu;
   V p=v.pos();p.y=float(v.Y0+v.state.q[0]);V front=v.heading(),side=front.side();
   F.eye=cam==1?p+front*5.6f+side*3.3f+Y*2.7f:p-front*8.3f+Y*3.6f;
   auto at=ground(F.eye);if(at.valid)F.eye.y=max(F.eye.y,float(at.h+1.6));
   V look=cam==1?p+Y*.8f:p+front*1.0f+Y*.80f;
   F.forward=(look-F.eye).normal();F.right=F.forward.side().normal();F.up=cross(F.right,F.forward).normal();F.focus=F.width*(cam==1?.83f:.72f);
   F.tris.clear();for(auto&b:F.bins)b.clear();F.glow.clear();F.texmatShaded.fill(0);F.hatchGlassSamples.fill(0);F.brixtonLit.fill(0);F.routeStreetLit.fill(0);F.districtMeshes=0;F.blenderSurveyMeshes=0;F.routeAdmitted.clear();F.districtTesco=false;
   if(!gpu)std::fill(F.depth.begin(),F.depth.end(),0.f);
   if(!gpu)for(int y=0;y<F.height;y++){float q=clamp(float(y)/(.72f*F.height));auto color=lerp(V{91,146,202},V{194,205,215},powf(q,.8f));std::fill(F.image.begin()+size_t(y)*F.width,F.image.begin()+size_t(y+1)*F.width,pack(color));}
   teef_east::drawGround(F,terrain,p,155);
   roadTris=surfaces.draw(F,p);
   teef_blend::districts(F,p,[&](V q,float& h){auto s=terrain.sample(q);h=s.h;return s.valid;},false);
   buildings=context.draw(F,terrain,p);rails=surfaces.drawRails(F,terrain,p);
   auto putMark=[&](V a,V b,float width,V col){V d=(b-a).side().normal()*width*.5f;V q[]={a-d,b-d,b+d,a+d};for(V& v:q){auto g=ground(v);if(!g.valid||g.role!=31)return;v.y=float(g.h+.018);}F.face(q[0],q[1],q[2],q[3],col,Frame::DIESEL_FIRST+73-66,1,1,.03f);};
   // Virtual closed-course overlay, distinct from the authored street itself.
   for(size_t i=0;i<course.p.size();i++){
     V a=course.p[i],b=course.p[(i+1)%course.p.size()],n=(b-a).side().normal();
     if(i%3==0||i%3==1){putMark(a+n*1.16f,b+n*1.16f,.08f,{245,185,31});putMark(a-n*1.16f,b-n*1.16f,.08f,{245,185,31});}
   }
   V start=course.p[0],startDir=(course.at(2)-start).normal(),sn=startDir.side();
   for(int i=0;i<8;i++){float d=-1.1f+.275f*i;putMark(start+sn*d,start+sn*(d+.275f),.32f,i%2?V{31,35,42}:V{241,245,241});}
   // Browser-grade approximate shadow: project each articulated opaque mesh group
   // onto the local sampled road plane, hull per group; depth-tested mask avoids double darkening.
   if(luminar){
     if(!gpu)F.hatchShadowMask.assign(F.image.size(),0);
     auto g0=ground(p),gx=ground(p+V{1,0,0}),gz=ground(p+V{0,0,1});
     if(g0.valid&&gx.valid&&gz.valid){
       float h0=g0.h,hx=gx.h-g0.h,hz=gz.h-g0.h;
       V light=V{.52f,.78f,.34f}.normal();float den=light.y-hx*light.x-hz*light.z;
       if(den>.3f){
         std::array<std::vector<V>,14> hulls;
         for(auto& ij:hullIndices){const auto& tr=car.f[ij[0]];const auto& vt=tr.v[ij[1]];
           V q=car.point(v,tr,vt);float dx=q.x-p.x,dz=q.z-p.z;float d=(q.y-h0-hx*dx-hz*dz)/den;
           hulls[tr.group].push_back({dx-light.x*d,0,dz-light.z*d});
         }
         auto cross2=[](V a,V b,V c){return (b.x-a.x)*(c.z-a.z)-(b.z-a.z)*(c.x-a.x);};
         for(auto& h:hulls){if(h.size()<3)continue;
           std::sort(h.begin(),h.end(),[](V a,V b){return a.x<b.x||(a.x==b.x&&a.z<b.z);});
           h.erase(std::unique(h.begin(),h.end(),[](V a,V b){return a.x==b.x&&a.z==b.z;}),h.end());
           if(h.size()<3)continue;std::vector<V> outline;
           for(V q:h){while(outline.size()>1&&cross2(outline[outline.size()-2],outline.back(),q)<=0)outline.pop_back();outline.push_back(q);}
           size_t lower=outline.size();for(auto it=h.rbegin()+1;it!=h.rend();++it){while(outline.size()>lower&&cross2(outline[outline.size()-2],outline.back(),*it)<=0)outline.pop_back();outline.push_back(*it);}outline.pop_back();
           if(outline.size()<3)continue;
           for(V& q:outline){float dx=q.x,dz=q.z;q.x+=p.x;q.z+=p.z;auto g=ground(q);q.y=float(g.valid?g.h:h0+hx*dx+hz*dz)+.018f;}
           for(size_t j=1;j+1<outline.size();j++){Point q[3]={{F.camera(outline[0]),0,0,{1,1,1}},{F.camera(outline[j]),0,0,{1,1,1}},{F.camera(outline[j+1]),0,0,{1,1,1}}};F.tri(q[0],q[1],q[2],Frame::HATCH_SHADOW);}
         }
       }
     }
   }
   if(gpu){if(!retained)car.drawCached(F,v);}else {car.draw(F,v);F.raster();}
   if(hud){Canvas c(F);c.rect(20,20,460,99,{8,14,20},.85f);c.text(38,32,"HACKNEY HATCHBACKS",25,{240,245,249});c.text(38,68,"CLOSED HANDLING PILOT",16,{248,190,61});c.text(38,91,"W/S ACCEL / BRAKE   A/D STEER   R RESET",12,{194,208,215});c.rect(1050,20,210,151,{8,14,20},.88f);c.text(1068,35,"LAP "+number(v.laps+1),20,{244,245,244});c.text(1068,66,number(int(v.speed()*2.236936))+" MPH",34,{244,245,244});c.text(1068,113,"TIME "+number(int(v.clock-v.lapStart))+" S",15,{244,190,50});c.text(1068,140,"BEST "+number(int(v.best))+" S",14,{213,224,228});
     c.rect(24,646,415,52,{8,14,20},.82f);for(int i=0;i<4;i++){float x=37+i*98;c.rect(x,672,85,10,{53,70,81});c.rect(x,672,85*clamp(float(v.loads[i]/4600.)),10,{242,179,56});c.text(x,651,std::string(i<2?"F":"R")+(i%2?"R ":"L ")+number(int(v.loads[i]))+" N",11,{235,239,240});}
   }
 }
 void ppm(const char*name){FILE*out=fopen(name,"wb");fprintf(out,"P6\n%d %d\n255\n",f->width,f->height);std::vector<unsigned char>b(f->width*3);for(int y=0;y<f->height;y++){for(int x=0;x<f->width;x++){V p=pix(f->image[y*f->width+x]);b[x*3]=uint8_t(p.x);b[x*3+1]=uint8_t(p.y);b[x*3+2]=uint8_t(p.z);}fwrite(b.data(),1,b.size(),out);}fclose(out);}
 void bytes(std::vector<unsigned char>&rgb){rgb.resize(f->width*f->height*3);for(size_t k=0;k<f->image.size();k++){V p=pix(f->image[k]);rgb[k*3]=uint8_t(p.x);rgb[k*3+1]=uint8_t(p.y);rgb[k*3+2]=uint8_t(p.z);}}
 unsigned roadTris=0,buildings=0,rails=0;
};
static std::unique_ptr<World> world; static race::Vehicle vehicle;
static double metrics[22];
static std::array<int16_t,48000> iceAudio{};static unsigned iceSamples=0;
extern "C" int hh_select_generic_ice(int enabled){if(!world||(enabled!=0&&enabled!=1))return 0;race::Vehicle next;if(!world->reset(next,enabled!=0))return 0;vehicle=next;iceSamples=0;return 1;}
// A new explicit selector; legacy generic ICE API still only accepts 0/1.
extern "C" int hh_select_ice_assist(int enabled){if(!world||(enabled!=0&&enabled!=1))return 0;race::Vehicle next;if(!world->reset(next,true,enabled==1))return 0;vehicle=next;iceSamples=0;return 1;}
extern "C" const double* hh_ice_assist_metrics(){static double m[10];if(!vehicle.controlledIce)return nullptr;m[0]=vehicle.ice.rpm();m[1]=vehicle.assist.driveCap;m[2]=vehicle.assist.dragCap;m[3]=vehicle.assist.tcTicks;m[4]=vehicle.assist.absTicks;m[5]=vehicle.assist.stallTicks;m[6]=vehicle.assist.maxHighSpeedSlip;m[7]=vehicle.assist.maxPredictionError;m[8]=vehicle.assist.brakeHeat;m[9]=vehicle.assist.maxPredictedSlip;return m;}
extern "C" int hh_select_ice_transmission(int enabled){if(!world||(enabled!=0&&enabled!=1))return 0;race::Vehicle next;if(!world->reset(next,true,true,enabled==1))return 0;vehicle=next;iceSamples=0;return 1;}
extern "C" int hh_request_ice_gear(int gear){return world&&vehicle.requestGear(gear);}
extern "C" const double* hh_ice_transmission_metrics(){static double m[12];if(!vehicle.multiIce)return nullptr;const auto&t=vehicle.transmission;m[0]=t.gear;m[1]=t.target;m[2]=t.shiftTick;m[3]=t.clutch;m[4]=t.usedRatio;m[5]=t.shifts;m[6]=t.upshifts;m[7]=t.downshifts;m[8]=t.maxResidual;m[9]=t.neutralSamples;m[10]=vehicle.ice.rpm();m[11]=t.requested;return m;}
extern "C" unsigned hh_ice_pcm_count(){return iceSamples;}
extern "C" const int16_t* hh_ice_pcm(){return iceAudio.data();}
extern "C" unsigned hh_ice_pcm_rate(){return 24000;}
extern "C" int hh_init(){world=std::make_unique<World>();if(!world->load("course.txt","rally-detail.triz")||!world->reset(vehicle))return 0;for(auto& ij:hullIndices)if(ij[0]>=world->car.f.size()||ij[1]>=3||world->car.f[ij[0]].flag==1)return 0;return 1;}
extern "C" int hh_step(double steer,double throttle,double brake,int n,int automatic){iceSamples=0;if(!world||n<0||n>480)return 0;for(int i=0;i<n;i++){race::InputCmd u=automatic?vehicle.autopilot(world->course):race::InputCmd{steer,throttle,brake};if(!vehicle.advance(u,world->course,[&](V p){return world->ground(p);}))return 0;
 if(vehicle.candidateIce)for(int j=0;j<100;j++)iceAudio[iceSamples++]=static_cast<int16_t>(std::lround(vehicle.ice.sample((j+.5)/100.)*32767));}return 1;}
extern "C" int hh_reset(){iceSamples=0;return world&&world->reset(vehicle,vehicle.candidateIce,vehicle.controlledIce,vehicle.multiIce);}
extern "C" int hh_resolution(int mode){if(!world||mode<0||mode>1)return 0;world->f->resolution(mode);return 1;}
extern "C" int hh_draw(int luminar,int cam){if(!world)return 0;world->render(vehicle,luminar,false,cam);return 1;}

struct GpuVertex{float p[3],uv[2],rgb[3],inc[4],halfway[3],norm[3],tex,lod;};
static_assert(sizeof(GpuVertex)==80);
static std::vector<GpuVertex> gpuVerts;
static std::array<unsigned,4> gpuRanges{};
static std::array<unsigned,112> gpuRoles{};
static float gpuView[12];
extern "C" int hh_gpu_draw(int luminar,int cam,int retained){
 if(!world)return 0;world->render(vehicle,luminar,false,cam,true,retained!=0);
 Frame& F=*world->f;
 gpuVerts.clear();gpuRoles.fill(0);gpuRanges.fill(0);
 auto add=[&](const Tri&t){
  int id=t.tex;if(id<0||id>=112)return false;
  if(!(id==Frame::SOLID||(id>=50&&id<=65)||(id>=Frame::NARROW_CLAY&&id<=Frame::HATCH_SHADOW)||id==Frame::BRIXTON_GLASS))return false;
  ++gpuRoles[id];
  for(auto&v:{t.a,t.b,t.c}){
   if(v.p.z<=0||!std::isfinite(v.p.z))return false;
   float z=1/v.p.z;
   gpuVerts.push_back({{v.p.x,v.p.y,v.p.z},{v.u*z,v.v*z},{v.l.x*z/255.f,v.l.y*z/255.f,v.l.z*z/255.f},{t.material.incident.x,t.material.incident.y,t.material.incident.z,t.material.direct},{t.material.halfway.x,t.material.halfway.y,t.material.halfway.z},{t.normal.x,t.normal.y,t.normal.z},float(id),t.lod});
  }return true;
 };
 // Preserve original opaque order. Shadow stencil is applied once to visible road;
 // transparent geometry stays sorted back-to-front using canonical reciprocal depth.
 std::vector<const Tri*> glass;
 for(const auto&t:F.tris){if(t.tex==Frame::HATCH_GLASS||t.tex==Frame::BRIXTON_GLASS)glass.push_back(&t);
  else if(t.tex!=Frame::HATCH_SHADOW&&!add(t))return 0;}
 gpuRanges[1]=gpuVerts.size();
 for(const auto&t:F.tris)if(t.tex==Frame::HATCH_SHADOW&&!add(t))return 0;
 gpuRanges[2]=gpuVerts.size();
 std::stable_sort(glass.begin(),glass.end(),[](auto*a,auto*b){return a->a.p.z+a->b.p.z+a->c.p.z<b->a.p.z+b->b.p.z+b->c.p.z;});
 for(auto*t:glass)if(!add(*t))return 0;
 gpuRanges[3]=gpuVerts.size();
 float vals[]={F.right.x,F.right.y,F.right.z,F.up.x,F.up.y,F.up.z,F.forward.x,F.forward.y,F.forward.z,F.focus,F.fogRamp,float(F.useLuminar)};
 std::copy(vals,vals+12,gpuView);
 return 1;
}

// Retained vertex path: exact authored corner data, canonical solver group matrices.
// Matrices are computed from the same CarModel point/normal transform, never JS physics.
static std::vector<float> carStatic;
static std::vector<unsigned> glassOrder,opaqueOrder;
static std::vector<std::pair<float,unsigned>> glassDepth;
static std::array<float,14*16> carMatrices;
static bool carBuilt=false;
extern "C" unsigned hh_retained_build(){
 if(!world)return 0;if(carBuilt)return carStatic.size()/16;
 const auto&car=world->car;
 carStatic.reserve(car.f.size()*3*16);
 for(unsigned i=0;i<car.f.size();++i){auto&t=car.f[i];for(unsigned j=0;j<3;j++){
  auto&p=t.v[j];float v[]={p.p[0],p.p[1],p.p[2],p.uv[0],p.uv[1],p.n[0]/32767.f,p.n[1]/32767.f,p.n[2]/32767.f,p.ao/65535.f,t.r/255.f,t.g/255.f,t.b/255.f,float(t.role),float(t.group),float(t.flag),float(t.rough)+256.f*float(t.metal)};
  carStatic.insert(carStatic.end(),v,v+16);
  if(t.flag!=1)opaqueOrder.push_back(i*3+j);
 }}
 carBuilt=true;return carStatic.size()/16;
}
extern "C" const void* hh_retained_vertices(){return carStatic.data();}
extern "C" unsigned hh_retained_opaque_count(){return opaqueOrder.size();}
extern "C" const void* hh_retained_opaque(){return opaqueOrder.data();}
extern "C" const void* hh_retained_matrices(){
 if(!world)return nullptr;auto&f=*world->f;auto&car=world->car;
 for(unsigned g=0;g<14;g++){CarTri2 t{};t.group=g;CarVertex2 p{};V origin=f.camera(car.point(vehicle,t,p));float* m=carMatrices.data()+g*16;
  // Use exact engine axes via the normal transform to avoid subtracting large world coordinates.
  for(int i=0;i<3;i++){p.n[0]=p.n[1]=p.n[2]=0;p.n[i]=32767;V n=car.normal(vehicle,t,p);m[i*4]=n.dot(f.right);m[i*4+1]=-n.dot(f.up);m[i*4+2]=n.dot(f.forward);m[i*4+3]=0;}
  m[12]=origin.x;m[13]=origin.y;m[14]=origin.z;m[15]=1;
 }
 return carMatrices.data();
}
extern "C" unsigned hh_retained_glass_count(){
 if(!world)return 0;auto&f=*world->f;auto&car=world->car;glassDepth.clear();glassOrder.clear();
 for(unsigned i=0;i<car.f.size();++i){const auto&t=car.f[i];if(t.flag!=1)continue;float z=0;
  for(const auto&v:t.v)z+=1.f/max(.148f,f.camera(car.point(vehicle,t,v)).z);
  glassDepth.emplace_back(z,i);
 }
 std::stable_sort(glassDepth.begin(),glassDepth.end(),[](auto&a,auto&b){return a.first<b.first;});
 for(auto&i:glassDepth)for(unsigned j=0;j<3;j++)glassOrder.push_back(i.second*3+j);
 return glassOrder.size();
}
extern "C" const void* hh_retained_glass(){return glassOrder.data();}
extern "C" const void* hh_gpu_data(){return gpuVerts.data();}
extern "C" const void* hh_gpu_ranges(){return gpuRanges.data();}
extern "C" const void* hh_gpu_roles(){return gpuRoles.data();}
extern "C" const void* hh_gpu_view(){return gpuView;}
extern "C" const void* hh_gpu_texmat(int id,int mip){return world?world->f->texmatBank.tile(id,mip):nullptr;}
extern "C" const void* hh_gpu_art(int id,int mip,int optical){
 if(!world||mip<0||mip>6)return nullptr;auto&f=*world->f;
 if(id>=50&&id<=65&&!optical)return f.art[id][mip].empty()?nullptr:f.art[id][mip].data();
 if(id==70&&f.narrowClayReady)return optical?(const void*)f.narrowClayMaterial[mip].data():f.narrowClayColour[mip].data();
 if(id>=71&&id<=75&&f.highburyReady[id-71])return optical?(const void*)f.highburyMaterial[id-71][mip].data():f.highburyColour[id-71][mip].data();
 if(id>=76&&id<=89&&f.hackneyReady[id-76])return optical?(const void*)f.hackneyMaterial[id-76][mip].data():f.hackneyColour[id-76][mip].data();
 return nullptr;
}
extern "C" int hh_gpu_roadsize(){return world?world->f->hackneySize[5]:0;}
extern "C" const void* hh_gpu_tire(){return world?world->f->hatchTireNormal.data():nullptr;}
extern "C" unsigned* hh_pixels(){return world?world->f->image.data():nullptr;}
extern "C" int hh_width(){return world?world->f->width:0;}
extern "C" int hh_height(){return world?world->f->height:0;}
extern "C" double* hh_metrics(){if(!world)return nullptr;double m[]={vehicle.clock,vehicle.X,vehicle.Z,vehicle.U,vehicle.W,vehicle.yaw,vehicle.state.q[1],vehicle.state.q[2],vehicle.loads[0],vehicle.loads[1],vehicle.loads[2],vehicle.loads[3],double(vehicle.laps),double(vehicle.off),double(vehicle.barrier),double(vehicle.rejected),double(vehicle.invalid),vehicle.best,world->course.length,double(world->f->texmatPixels()),double(world->f->hatchGlassPixels()),double(world->f->tris.size())};std::copy(m,m+22,metrics);return metrics;}
#if !defined(__wasi__) && !defined(TEEF_P0_ABI_TEST)
int main(){if(!hh_init())return 2;for(int n=0;n<1200;n+=120)if(!hh_step(0,0,0,120,1))return 3;for(int i=0;i<3;i++){if(!hh_draw(i!=0,1))return 4;char path[64];sprintf(path,"native-%d.ppm",i);world->ppm(path);}auto*q=hh_metrics();for(int i=0;i<22;i++)printf("%.12g%s",q[i],i==21?"\n":","); return 0;}
#endif
