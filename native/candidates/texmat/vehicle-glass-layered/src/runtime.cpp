#include "render-piccadilly.hpp"
#include "astral-native.hpp"
#include "astral-ephemeris-bridge.hpp"
#include "adapters/crowd.hpp"
#define TEEF_PICCADILLY_HUMAN_RENDER "human-render.hpp"
#include "adapters/draw.hpp"
#include "adapters/fleetdraw.hpp"
#ifndef LEGACY
#include "luminar-dlt.hpp"
#endif
#include <cassert>
#include <fstream>
#include <map>
#include <tuple>
#include <iostream>
#include <chrono>
#include <iomanip>
double now(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
struct Vert{float x,y,z,u,v;};struct T{unsigned char role,r,g,b;Vert p[3];};static_assert(sizeof(T)==64);
V pos(const Vert&v){return {v.x,v.y,v.z};}
void ppm(Frame&f,const std::string& fn){std::ofstream out(fn,std::ios::binary);out<<"P6\n"<<f.width<<" "<<f.height<<"\n255\n";for(auto x:f.image){unsigned char a[3]={static_cast<unsigned char>(x),static_cast<unsigned char>(x>>8),static_cast<unsigned char>(x>>16)};out.write((char*)a,3);}assert(out.good());}
static const V lampPos[]={{-19.00480369f,19.7f,-23.73118173f},{-19.00480369f,10.92f,-23.73118173f},{-13.53118001f,19.7f,-22.65975743f},{-13.53118001f,10.92f,-22.65975743f},{-8.05755633f,19.7f,-21.58833313f},{-8.05755633f,10.92f,-21.58833313f},{-2.58393264f,19.7f,-20.51690883f},{-2.58393264f,10.92f,-20.51690883f},{2.96368604f,19.7f,-19.75583117f},{2.96368604f,10.92f,-19.75583117f},{8.56580051f,19.7f,-19.92455488f},{8.56580051f,10.92f,-19.92455488f},{14.05944993f,19.7f,-21.03449643f},{14.05944993f,10.92f,-21.03449643f},{19.28764393f,19.7f,-23.05393737f},{19.28764393f,10.92f,-23.05393737f}};
static const V lampAxis[]={{-.19209759f,0,.98137583f},{-.19209759f,0,.98137583f},{-.19209759f,0,.98137583f},{-.19209759f,0,.98137583f},{-.19209759f,0,.98137583f},{-.19209759f,0,.98137583f},{-.19209759f,0,.98137583f},{-.19209759f,0,.98137583f},{-.05448843f,0,.9985144f},{-.05448843f,0,.9985144f},{.1144814f,0,.99342539f},{.1144814f,0,.99342539f},{.28017972f,0,.95994756f},{.28017972f,0,.95994756f},{.43787143f,0,.8990376f},{.43787143f,0,.8990376f}};
std::array<std::array<uint8_t,3>,16> sceneCue{};
std::array<uint8_t,3> cue(int i,int phase){(void)phase;return sceneCue[i];}
void screen(int phase){(void)phase;}
void loadScreen(){adW=5490;adH=2160;adPixels.resize(size_t(adW)*adH*3);FILE*fp=popen("convert LED-master-5490x2160.png -depth 8 RGB:-","r");assert(fp&&fread(adPixels.data(),1,adPixels.size(),fp)==adPixels.size()&&pclose(fp)==0);for(int i=0;i<16;i++){double sum[3]={};int count=0;for(int y=(i%2)*adH/2;y<(i%2+1)*adH/2;y+=8)for(int x=(i/2)*adW/8;x<(i/2+1)*adW/8;x+=8){size_t p=(size_t(y)*adW+x)*3;for(int k=0;k<3;k++)sum[k]+=std::pow(adPixels[p+k]/255.,2.2);count++;}for(int k=0;k<3;k++)sceneCue[i][k]=uint8_t(std::round(255*std::pow(sum[k]/count,1/2.2)));}}
void reset(Frame& f){f.tris.clear();for(auto&b:f.bins)b.clear();f.texmatShaded.fill(0);f.brixtonLit.fill(0);f.depth.assign(f.width*f.height,0);f.image.resize(f.width*f.height);for(int y=0;y<f.height;y++){float s=float(y)/f.height;std::fill(f.image.begin()+y*f.width,f.image.begin()+(y+1)*f.width,pack(V{19+43*s,26+31*s,52+28*s}));}}
void draw(Frame&f,const T&t,int id=-1,const std::array<V,3>* irradiance=nullptr){V tint{float(t.r),float(t.g),float(t.b)};auto q=[&](int j){return Point{f.camera(pos(t.p[j])),t.p[j].u,t.p[j].v,irradiance?(*irradiance)[j]:tint};};
#ifndef LEGACY
 f.tri(q(0),q(1),q(2),t.role==77?129:Frame::DIESEL_FIRST+t.role-66,.03f,id,tint);
#else
 f.tri(q(0),q(1),q(2),t.role==77?129:Frame::DIESEL_FIRST+t.role-66,.03f);
#endif
}
#ifndef LEGACY
using namespace luminar_dlt;
Dir D(V v){return {v.x,v.y,v.z};}V vv(Dir v){return {float(v.x),float(v.y),float(v.z)};}
V vv(RGB v){return {float(v.r),float(v.g),float(v.b)};}
struct Part{T t;int id=-1;};struct Bucket{double area=0,rough=0;RGB rgb{};V sum{},nsum{};std::vector<unsigned> members;};
Vert mid(Vert a,Vert b){return {(a.x+b.x)*.5f,(a.y+b.y)*.5f,(a.z+b.z)*.5f,(a.u+b.u)*.5f,(a.v+b.v)*.5f};}
double area(const T&t){auto c=cross(pos(t.p[1])-pos(t.p[0]),pos(t.p[2])-pos(t.p[0]));return .5*std::sqrt(double(c.dot(c)));}
void split(const T& t,std::vector<Part>& out,int d=0){
 double a=area(t);if(t.role==77||a<14||d>=7){out.push_back({t});return;}
 Vert A=t.p[0],B=t.p[1],C=t.p[2],AB=mid(A,B),BC=mid(B,C),CA=mid(C,A);
 for(auto trip:{std::array<Vert,3>{A,AB,CA},std::array<Vert,3>{AB,B,BC},std::array<Vert,3>{CA,BC,C},std::array<Vert,3>{AB,BC,CA}}){T q=t;for(int j=0;j<3;j++)q.p[j]=trip[j];split(q,out,d+1);}
}
RGB sp(int i,int phase){auto a=cue(i,phase);return {1800*srgb(a[0]/255.),1800*srgb(a[1]/255.),1800*srgb(a[2]/255.)};}
#endif
#include "viewport-effects.hpp"
#include "video-wall.hpp"
int main(int argc,char**argv){
 assert(argc>=2);std::string dir=argv[1];std::ifstream in(dir+"/scene.tri",std::ios::binary);char h[8];uint32_t n=0;in.read(h,8);in.read((char*)&n,4);assert(!memcmp(h,"WLTRI01",7)&&n==90520);std::vector<T> ts(n);in.read((char*)ts.data(),sizeof(T)*n);assert(in.good()&&in.peek()==EOF);
 auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});f->resolution(argc>2?4:1);
 bool side=getenv("SIDE")!=nullptr;f->eye=side?V{-26,3.0f,31}:V{4,3.2f,38};V look=side?V{4,11,-16}:V{0,12,-18};f->forward=(look-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=f->width*(side?.68f:.73f);f->t=0;f->wet=.78f;f->fogRamp=.00045f;f->routeDusk=false;f->fullFX=true;
 f->useLuminar=true;assert(f->texmatActive());std::unique_ptr<teef_ad::Wall> wall;const char* adRoot=getenv("TEEF_AD_DIRECTORY");
 if(adRoot){unsigned count=getenv("TEEF_AD_COUNT")?std::stoul(getenv("TEEF_AD_COUNT")):100;wall=std::make_unique<teef_ad::Wall>(adRoot,count,teef_ad::MediaContract::env(),getenv("TEEF_AD_MANIFEST")?getenv("TEEF_AD_MANIFEST"):"");assert(wall->publish(0));adW=teef_ad::WallW;adH=teef_ad::WallH;adPixels=wall->picture();}
 else loadScreen();
 astral_native::Catalogue cat;assert(cat.load("stars.csv")&&cat.stars.size()==15537);astral::Ephemeris ep;assert(ep.load("ephemeris.bin"));double utc=1798416000.;auto ob=astral::observe(ep,utc,51.5101,-.1348,25);assert(ob.valid);
 astral_native::SkyState sky;sky.enabled=true;sky.unixUtcSeconds=utc;sky.latitudeDeg=51.5101;sky.longitudeDeg=-.1348;sky.observerAltitudeM=25;sky.sun={{ob.sun.enu.x,ob.sun.enu.y,ob.sun.enu.z},ob.sun.angularRadiusRad};sky.moon={{ob.moon.enu.x,ob.moon.enu.y,ob.moon.enu.z},ob.moon.angularRadiusRad};sky.lunarIlluminatedFraction=ob.lunarIlluminatedFraction;sky.aerosolOpticalDepth=.18;sky.skyglowScale=6;
 auto env=astral_environment::evaluate(astral_environment::geometry(ob));assert(env.valid);
 std::cout<<"astral_sun_alt_deg "<<asin(ob.sun.enu.z)/astral_native::Rad<<" moon_alt_deg "<<asin(ob.moon.enu.z)/astral_native::Rad<<" moon_phase "<<sky.lunarIlluminatedFraction<<" moon_direct_lux_proxy "<<env.moon.directNormalLux<<"\n";
 piccadilly::City city;for(int i=0;i<791;i++)city.step();std::unordered_map<unsigned,teef_lamps::State> signals;FleetDraw fleet;assert(fleet.load("mini.triz","mini-atlas.rgbz","adapters/mini.mask"));
 struct ACar{V at;float yaw;teef_lamps::Input ctl;teef_lamps::State st;};std::vector<ACar> carsToDraw;
 float sx=0,sz=0;for(auto&t:fleet.triangles)for(auto p:t.p){sx=fmaxf(sx,fabs(p.x));sz=fmaxf(sz,fabs(p.z));}
 struct Foot{V c,a,b;};std::vector<Foot> occupied;unsigned rejects=0;int nc=0;for(auto&car:city.cars){auto p=city.carPos(car);V ground={p.x+7037.75f,.08f,p.z-5456.5f}; if(ground.z < -14||ground.z>24||hypotf(ground.x-12,ground.z-9)<7.95||fabs(ground.x)>34||!f->visible(ground+Y,2.6f,110))continue;
 auto next=car;next.s+=.3f;auto q=city.carPos(next);float yaw=atan2f(q.z-p.z,q.x-p.x);Foot ff={ground,{cosf(yaw),0,sinf(yaw)},{-sinf(yaw),0,cosf(yaw)}};bool coll=false;for(auto&other:occupied){bool apart=false;for(V ax:{ff.a,ff.b,other.a,other.b}){float rad=sx*(fabs(ax.dot(ff.a))+fabs(ax.dot(other.a)))+sz*(fabs(ax.dot(ff.b))+fabs(ax.dot(other.b)))+.32f;if(fabs((ff.c-other.c).dot(ax))>=rad){apart=true;break;}}if(!apart){coll=true;break;}}if(coll){rejects++;continue;}occupied.push_back(ff);
 teef_lamps::Input ctl;ctl.serviceBrake=car.brake?1.f:0.f;auto turn=car;turn.s+=8.f;auto future=city.carPos(turn);float fyaw=atan2f(future.z-p.z,future.x-p.x);float turnintent=remainderf(fyaw-yaw,6.2831853f);ctl.signal=turnintent>.14f?teef_lamps::Right:turnintent<-.14f?teef_lamps::Left:teef_lamps::None;
 auto&st=signals[car.id];st.tick(ctl,city.tick*24);carsToDraw.push_back({ground,yaw,ctl,st});nc++;}
 f->brixtonField=brixton::Field{};f->brixtonField.step=2.0f;if(wall)f->brixtonField.dynamicLedCount=16;
 for(int i=0;i<16;i++){auto a=cue(i,0);V col{powf(a[0]/255.f,2.2f),powf(a[1]/255.f,2.2f),powf(a[2]/255.f,2.2f)};if(wall){auto c=wall->cue()[i];col={float(c[0]),float(c[1]),float(c[2])};}f->brixtonField.lamps.push_back({lampPos[i],col,39,64,false,lampAxis[i],1});sky.emitters.push_back({astral_native::worldENU(lampPos[i]),5200*(col.x+col.y+col.z)/3,.36+.35*col.x});f->regionalLights.push_back({lampPos[i],39});}
 for(auto&v:carsToDraw)for(auto l:fleet.head){auto p=FleetDraw::world(l,v.at,v.yaw);f->brixtonField.lamps.push_back({p,{1.f,.88f,.73f},29.f,34.f,false,{cosf(v.yaw),0,sinf(v.yaw)},2});sky.emitters.push_back({astral_native::worldENU(p),210,.5});f->regionalLights.push_back({p,29});}
 for(auto&tr:ts)if(tr.role!=77)f->brixtonField.add(pos(tr.p[0]),pos(tr.p[1]),pos(tr.p[2]));f->brixtonField.bake();
 std::cout<<"city_population "<<city.people.size()<<" cars "<<city.cars.size()<<" drawn_car_sources "<<nc<<" rejected_overlap "<<rejects<<" direct_rays "<<f->brixtonField.rays<<" direct_blocked "<<f->brixtonField.blocked<<"\n";
 auto start=now();std::vector<Part> parts;for(auto&t:ts)split(t,parts);
 double area0=0,area1=0;for(auto&t:ts)area0+=area(t);for(auto& t:parts)area1+=area(t.t);
 assert(std::abs(area0-area1)<.02);
 using Key=std::tuple<int,int,int,int,int>;
 std::map<Key,Bucket> buckets;double admittedArea=0;
 const float step=7.5f;
 for(unsigned i=0;i<parts.size();i++){
  auto&tr=parts[i].t;if(tr.role==77)continue;V c=(pos(tr.p[0])+pos(tr.p[1])+pos(tr.p[2]))*(1.f/3);double a=area(tr);if(a<1e-9||std::abs(c.x)>48||c.z<-30||c.z>40||c.y<-.25||c.y>28)continue;
  V nn=cross(pos(tr.p[1])-pos(tr.p[0]),pos(tr.p[2])-pos(tr.p[0])).normal();if(tr.role==71&&nn.y<.5f)continue;if(tr.role==74)nn={0,1,0};
  if(nn.dot(nn)<.5f)continue;int axis=std::abs(nn.x)>std::abs(nn.y)?(std::abs(nn.x)>std::abs(nn.z)?0:2):(std::abs(nn.y)>std::abs(nn.z)?1:2);int sign=(axis==0?nn.x:axis==1?nn.y:nn.z)>0?1:0;
  Key key{tr.role,int(floor(c.x/step)),int(floor(c.y/step)),int(floor(c.z/step)),axis*2+sign};auto& b=buckets[key];
  float u=(tr.p[0].u+tr.p[1].u+tr.p[2].u)/3,v=(tr.p[0].v+tr.p[1].v+tr.p[2].v)/3;
  const auto* mat=f->texmatBank.sample(tr.role,u,v,3);assert(mat);
  b.area+=a;b.sum=b.sum+c*float(a);b.nsum=b.nsum+nn*float(a);b.rough+=a*mat[2]/255.;
  b.rgb=b.rgb+RGB{srgb(tr.r/255.),srgb(tr.g/255.),srgb(tr.b/255.)}*a;b.members.push_back(i);admittedArea+=a;
 }
 std::vector<Patch> patches;std::map<int,unsigned> roleCounts;std::vector<int> roles;std::vector<RGB> patchAlbedos;std::vector<double> patchRough;
 for(auto&[key,b]:buckets){
  V mean=b.sum/float(b.area),norm=b.nsum.normal();if(norm.dot(norm)<.5f)continue;unsigned pick=b.members.front();float best=1e10;for(unsigned i:b.members){const auto& t=parts[i].t;V c=(pos(t.p[0])+pos(t.p[1])+pos(t.p[2]))*(1.f/3);float l=(c-mean).dot(c-mean);if(l<best){best=l;pick=i;}}
  auto&t=parts[pick].t;V center=(pos(t.p[0])+pos(t.p[1])+pos(t.p[2]))*(1.f/3)+norm*.025f;
  int role=std::get<0>(key); // Only opaque diffuse pass; glass in this art stream is treated as an opaque proxy, not optical transmission.
  Material m=fromCooked(b.rgb*(1/b.area),b.rough/b.area,(role==71||role==76||role==74)?.78:0,false);
  for(unsigned i:b.members)parts[i].id=int(patches.size());patches.push_back({D(center),D(norm),b.area,m});roles.push_back(role);patchAlbedos.push_back(b.rgb*(1/b.area));patchRough.push_back(b.rough/b.area);roleCounts[role]++;
 }
 std::vector<Source> sources;for(unsigned i=0;i<16;i++)sources.push_back({D(lampPos[i]+lampAxis[i]*.10f),D(lampAxis[i]),wall?RGB{wall->cue()[i][0]*1800,wall->cue()[i][1]*1800,wall->cue()[i][2]*1800}:sp(i,0),true});for(auto&v:carsToDraw)for(auto l:fleet.head){if(sources.size()>=32)break;auto p=FleetDraw::world(l,v.at,v.yaw);sources.push_back({D(p+V{cosf(v.yaw),0,sinf(v.yaw)}*.10f),D(V{cosf(v.yaw),-.08f,sinf(v.yaw)}.normal()),{410.,330.,240.},true});}
 brixton::Field bvh;for(auto&t:ts)if(t.role!=77)bvh.add(pos(t.p[0]),pos(t.p[1]),pos(t.p[2]));bvh.build(0,bvh.faces.size());
 auto visible=[&](Dir from,Dir to){V a=vv(from),d=vv(to)-a;float len=std::sqrt(d.dot(d));float e=std::min(.10f,.035f/std::max(.001f,len));return !bvh.dltHit(0,a,d,e,1-e);};
 std::cout<<"patches="<<patches.size()<<" parts="<<parts.size()<<" bvh_faces="<<bvh.faces.size()<<" area_original="<<area0<<" area_parts="<<area1<<" admitted_area="<<admittedArea<<"\n";
 for(auto [k,v]:roleCounts)std::cout<<"role="<<k<<" patches="<<v<<"\n";std::cout.flush();
 Config cfg;cfg.maxNodes=1400;cfg.maxRays=2000000;cfg.bounces=5;cfg.minDistance=2.5;
 Graph G;assert(G.bake(patches,sources,cfg,17,visible));auto baked=now();auto oldStats=G.stats;
 std::cout<<"bake_ms="<<(baked-start)*1000<<" rays="<<G.stats.rays<<" blocked="<<G.stats.blocked<<" edges="<<G.stats.edges<<" max_row="<<G.stats.maxRowSum<<" max_energy_residual="<<G.stats.maxEnergyResidual<<" truncated_coefficient="<<G.stats.maxTruncatedCoefficient<<" cache_bytes="<<G.cacheBytes()<<" cache_capacity_bytes="<<G.cacheCapacityBytes()<<" edge_bytes="<<G.edgeBytes()<<"\n";
 std::array<size_t,5> codecs{};for(auto&r:G.responses())for(int i=0;i<5;i++)codecs[i]+=r.direct.stats.records[i]+r.indirect.stats.records[i];std::cout<<"codecs zero/id/scalar/rgb/sparse=";for(auto c:codecs)std::cout<<c<<"/";std::cout<<"\n";
 for(unsigned k=0;k<=cfg.bounces;k++){RGB total{};for(unsigned i=0;i<sources.size();i++)total=total+sources[i].flux.mul(G.responses()[i].orderTotals[k]);std::cout<<"order="<<k<<" incident_flux="<<total.r<<","<<total.g<<","<<total.b<<"\n";}
 f->dltReceivers.resize(patches.size()+1);std::vector<float> wet(patches.size());for(unsigned k=0;k<wet.size();k++)wet[k]=(roles[k]==71||roles[k]==76||roles[k]==74)?.78f:0.f;
 // Cache receiver interpolation once for this mesh/geometry generation.
 struct Stencil{std::vector<std::pair<uint16_t,float>> entries;float scale=1;};
 std::vector<Stencil> stencils(patches.size()+1);
 for(unsigned i=0;i<stencils.size();i++)stencils[i].entries.push_back({uint16_t(i),1.f});
 std::vector<std::array<uint32_t,3>> vertexRefs(parts.size());
 using SmoothKey=std::tuple<int,int,int,int,int,int,int>;
 std::map<SmoothKey,uint32_t> spatial;
 auto s0=now();
 auto mapVertex=[&](int id,V pos,int role,Dir n)->uint32_t{
    if(!(role==71||role==74||role==68||role==76||role==66||role==72))return unsigned(id);
    int want=role==74?71:role;if(role==74)n={0,1,0};const bool ground=n.y>.92&&pos.y>-.15&&pos.y<.22;if(ground)want=-1;
    SmoothKey key{want,int(std::lround(pos.x*1000)),int(std::lround(pos.y*1000)),int(std::lround(pos.z*1000)),int(std::lround(n.x*20)),int(std::lround(n.y*20)),int(std::lround(n.z*20))};
    auto it=spatial.find(key);if(it!=spatial.end())return it->second;
    Dir q=D(pos);Stencil st;double w=0,nearest=1e30;
    for(unsigned j=0;j<patches.size();j++){
     if((!ground&&roles[j]!=want)||(ground&&(patches[j].p.y<-.15||patches[j].p.y>.35||patches[j].n.y<.92))||n.dot(patches[j].n)<.92)continue;
     Dir delta=patches[j].p-q;if(std::abs(delta.dot(n))>1.0)continue;
     double d2=delta.dot(delta);if(d2>196)continue;nearest=std::min(nearest,d2);
     double wt=std::pow(std::max(0.,1-std::sqrt(d2)/14),2)/(d2+2.0);
     st.entries.push_back({uint16_t(j),float(wt)});w+=wt;
    }
    float coverage=float(std::clamp((14-std::sqrt(nearest))/5,0.,1.));coverage=coverage*coverage*(3-2*coverage);
    uint32_t index=uint32_t(id);
    if(w>1e-8){st.scale=coverage/float(w);index=uint32_t(stencils.size());stencils.push_back(std::move(st));}
    spatial.emplace(key,index);return index;
 };
 for(unsigned i=0;i<parts.size();i++){auto& p=parts[i];if(p.t.role==77)continue;int id=p.id>=0?p.id:int(patches.size());Dir n=D(cross(pos(p.t.p[1])-pos(p.t.p[0]),pos(p.t.p[2])-pos(p.t.p[0])).normal());for(int j=0;j<3;j++)vertexRefs[i][j]=mapVertex(id,pos(p.t.p[j]),p.t.role,n);}
 size_t spatialCount=spatial.size();spatial.clear();
 struct StencilSpan{uint32_t start,end;float scale;};
 size_t stencilEntries=0;for(auto&st:stencils)stencilEntries+=st.entries.size();
 std::vector<StencilSpan> spans;spans.reserve(stencils.size());std::vector<uint16_t> targets;std::vector<float> weights;targets.reserve(stencilEntries);weights.reserve(stencilEntries);
 for(auto&st:stencils){uint32_t begin=uint32_t(targets.size());for(auto e:st.entries){targets.push_back(e.first);weights.push_back(e.second);}spans.push_back({begin,uint32_t(targets.size()),st.scale});}
 std::vector<Stencil>().swap(stencils);
 size_t stencilBytes=vertexRefs.capacity()*sizeof(vertexRefs[0])+spans.capacity()*sizeof(StencilSpan)+targets.capacity()*sizeof(uint16_t)+weights.capacity()*sizeof(float);
 std::vector<V> vertexLighting(spans.size());
 std::cout<<"spatial_stencil_build_ms="<<(now()-s0)*1000<<" stencil_keys="<<spatialCount<<" stencil_count="<<spans.size()<<" stencil_entries="<<stencilEntries<<" stencil_capacity_bytes="<<stencilBytes<<"\n";
 // Celestial illumination is separate from graph emitters. Actual DE441 topocentric direction and scene BVH visibility.
 V moonDir={float(ob.moon.enu.x),float(ob.moon.enu.z),-float(ob.moon.enu.y)};std::vector<V> moon(patches.size());unsigned lunarBlocked=0,lunarLit=0;
 for(unsigned i=0;i<patches.size();++i){auto&p=patches[i];V pt=vv(p.p);V n=vv(p.n);double c=std::max(0.f,n.dot(moonDir));if(c<=0||env.moon.directNormalLux<=0)continue;V d=moonDir*250.f;if(bvh.dltHit(0,pt+n*.035f,d,.0001f,.9999f)){lunarBlocked++;continue;} // display conversion, not lux-calibrated exposure
  moon[i]=V{.76f,.86f,1.f}*float(env.moon.directNormalLux*.17*c);lunarLit++;}
 std::cout<<"lunar_patch_lit "<<lunarLit<<" lunar_occluded "<<lunarBlocked<<"\n";
 auto render=[&](const char*name,int mode,bool astral,bool effects,bool save){
   f->dltMode=mode;f->useLuminar=mode!=0;f->brixtonMode=mode!=0;f->brixtonTransport=mode!=0;reset(*f);f->dltPixels.fill(0);f->carMaterialPixels.fill(0);f->boardWrites.fill(0);if(wall)f->boardVisible.assign(f->image.size(),0);f->fullEmission.assign(f->image.size(),0);f->wetVisible.assign(f->image.size(),0);
   sky.enabled=astral;auto sk=astral_native::render(*f,cat,sky);assert(sk.applied==astral);f->haze={24,32,45};
   auto irradiance=[&](int patch){auto&r=f->dltReceivers[size_t(patch)];return r.direct+(mode==2?r.indirect:V{});};
   const auto&o=G.output();for(unsigned i=0;i<patches.size();i++){double mul=1/patches[i].area;f->dltReceivers[i]={vv(o.direct[i]*mul)+(astral?moon[i]:V{}),vv(o.indirect[i]*mul),wet[i]};}
   for(unsigned k=0;k<spans.size();k++){V sum{};for(unsigned i=spans[k].start;i<spans[k].end;i++)sum=sum+irradiance(targets[i])*weights[i];vertexLighting[k]=sum*spans[k].scale;}
   for(unsigned i=0;i<parts.size();i++){auto&p=parts[i];if(p.t.role==77||mode==0){draw(*f,p.t);continue;}int id=p.id>=0?p.id:int(patches.size());std::array<V,3>L{};for(int j=0;j<3;j++)L[j]=vertexLighting[vertexRefs[i][j]];draw(*f,p.t,id,&L);}
   int nh=piccadilly::drawActors(*f,city,{0,0,0},96,true);assert(nh>0);for(auto&v:carsToDraw)fleet.draw(*f,v.at,v.yaw,v.ctl,v.st,city.tick*24);
   f->raster();uint64_t dw=0,cw=0;for(auto x:f->dltPixels)dw+=x;for(auto x:f->carMaterialPixels)cw+=x;
   auto fx=effects?applyEffects(*f,ts):FxStats{};if(effects)f->raster(true);
   std::cout<<name<<" astral "<<sk.applied<<" erfa "<<sk.apparentERFA<<" sky_background "<<sk.backgroundPixels<<" stars "<<sk.drawnStars<<" moon_px_pre_geometry "<<sk.moonPixels<<" skyglow "<<sk.localSkyglowZenith<<" submitted "<<f->tris.size()<<" crowd "<<nh<<" cars "<<nc<<" texmat "<<f->texmatPixels()<<" car_texmat "<<cw<<" dlt "<<dw<<" actor_direct "<<f->brixtonLitPixels()<<" reflection_pixels "<<fx.reflection<<" reflection_rays "<<fx.reflectionRays<<" reflection_blocked "<<fx.reflectionBlocked<<" glow_pixels "<<fx.bloom<<"\n";std::cout.flush();
   if(mode)assert(dw>10000&&cw>0&&f->texmatPixels()>10000);if(save)ppm(*f,std::string(name)+".ppm");return f->image;
 };
 if(wall){
  assert(f->brixtonField.ledTerms.size()>0);
  auto updateLights=[&](){
   std::array<V,16> actor{};
   for(unsigned i=0;i<16;i++){auto c=wall->cue()[i];actor[i]={float(c[0]),float(c[1]),float(c[2])};assert(G.updateSource(i,{1800*c[0],1800*c[1],1800*c[2]},17));
    // Replace only the first 16 board emitter colors; leave all other emitter sources intact.
    sky.emitters[i]={astral_native::worldENU(lampPos[i]),5200*(c[0]+c[1]+c[2])/3,.36+.35*c[0]};
   }assert(f->brixtonField.updateLed(actor));
  };
  auto advance=[&](uint64_t ns){if(!wall->publish(ns))return false;adPixels=wall->picture();updateLights();return true;};
  updateLights();const auto initial=G.output();const uint64_t rays=G.stats.rays,actorRays=f->brixtonField.rays,builds=G.stats.sourceBuilds;
  auto geomHash=[&](){uint64_t h=1469598103934665603ULL;for(auto&t:f->tris)for(auto *p:{&t.a.p,&t.b.p,&t.c.p}){unsigned char b[sizeof(V)];memcpy(b,p,sizeof(V));for(auto a:b)h=(h^a)*1099511628211ULL;}return h;};
  auto imageHash=[](const std::vector<U>&im){uint64_t h=1469598103934665603ULL;for(auto a:im)h=(h^a)*1099511628211ULL;return h;};
  auto writes=[&](){uint64_t n=0;for(auto a:f->boardWrites)n+=a;return n;};
  auto A=render("wall-A",2,true,false,true);auto mask=f->boardVisible;auto geometry=geomHash();auto depth=f->depth;
  assert(!advance(10000000));assert(render("held-A",2,true,false,false)==A&&f->depth==depth&&geomHash()==geometry);
  assert(advance(500000000ULL));auto B=render("wall-B",2,true,false,true);assert(f->depth==depth&&geomHash()==geometry&&f->boardVisible==mask);
  size_t on=0,off=0,visible=0;for(size_t i=0;i<A.size();++i){visible+=mask[i]!=0;if(A[i]!=B[i]){if(mask[i])++on;else ++off;}}
  double lightDelta=0;for(size_t i=0;i<initial.direct.size();i++)for(unsigned c=0;c<3;c++)lightDelta=std::max(lightDelta,std::abs(G.output().direct[i][c]-initial.direct[i][c]));
  assert(on>1000&&off>1000&&lightDelta>0&&G.stats.rays==rays&&f->brixtonField.rays==actorRays&&G.stats.sourceBuilds==builds);
  // Frozen wall and original full stack: compare pixels from light cues only (no wall texture swap).
  // Keep same B texture below, change only source cues.
  std::array<V,16> zeroActor{};for(unsigned i=0;i<16;i++)assert(G.updateSource(i,{0,0,0},17));assert(f->brixtonField.updateLed(zeroActor));
  auto C=render("wall-B-dark-light",2,true,false,true);size_t sourceOnly=0,wallDrift=0;for(size_t i=0;i<B.size();i++){if(mask[i])wallDrift+=B[i]!=C[i];else sourceOnly+=B[i]!=C[i];}assert(sourceOnly>1000&&wallDrift==0);
  updateLights();assert(render("restore-B",2,true,false,false)==B); // periodic graph drift below framebuffer quantization
  // Arbitrary backwards seek restores the exact video pixels; light publication also restores actual pixels.
  assert(advance(0));auto seek=render("seek-A",2,true,false,false);assert(seek==A);
  std::cout<<"VIDEO visible "<<visible<<" board_writes "<<writes()<<" changed_board "<<on<<" changed_other "<<off<<" source_only_changed "<<sourceOnly<<" source_only_wall_delta "<<wallDrift<<" source_delta "<<lightDelta<<" geometry "<<geometry<<" A_hash "<<imageHash(A)<<" B_hash "<<imageHash(B)<<" rays_unchanged "<<rays<<" actor_rays_unchanged "<<actorRays<<" delta_updates "<<G.stats.deltaSourceUpdates<<" led_coefficients "<<f->brixtonField.ledTerms.size()<<" led_cells "<<f->brixtonField.ledCells.size()<<" playback_pixel_bytes "<<wall->pixelBufferBound()<<" native_playback_buffers "<<wall->rendererPixelBufferBound()<<" led_term_reserved_bytes "<<f->brixtonField.ledTerms.capacity()*sizeof(brixton::Field::LedTerm)<<" led_grid_bytes "<<f->brixtonField.ledCells.size()*sizeof(brixton::Field::Cell)<<" decoded_frames "<<wall->stats.decodes<<" published "<<wall->stats.presented<<" held "<<wall->stats.held<<" coalesced "<<wall->stats.coalesced<<" fallback "<<wall->stats.fallback<<"\n";
  if(getenv("TEEF_AD_COUNT")&&std::stoul(getenv("TEEF_AD_COUNT"))==100){
   assert(advance((wall->timeline().findCampaign(100)*1000000000ULL+23)/24));assert(wall->stats.fallback==0);bool has100=false;for(auto a:wall->active())has100|=a.campaign==100;assert(has100);render("wall-campaign100",2,true,false,true);
   std::cout<<"actual late registry campaign100 decoded, fallback "<<wall->stats.fallback<<"\n";assert(advance(0));
  }
  if(const char* demo=getenv("TEEF_AD_DEMO_FRAMES")){
   unsigned count=std::min(120u,unsigned(std::stoul(demo)));FILE* vid=popen("ffmpeg -nostdin -hide_banner -loglevel error -y -f rawvideo -pixel_format rgba -video_size 1280x720 -framerate 24 -i - -an -threads 2 -c:v libx264 -preset ultrafast -crf 21 -pix_fmt yuv420p native-wall.mp4","w");assert(vid&&f->width==1280&&f->height==720);
   for(unsigned i=0;i<count;i++){advance((uint64_t(i)*1000000000ULL+23)/24);auto im=render("demo",2,true,true,false);assert(fwrite(im.data(),sizeof(U),im.size(),vid)==im.size());}
   assert(pclose(vid)==0);
  }
  return 0;
 }
 auto full=render("TEEF-Piccadilly-Full-Stack",2,true,true,true);auto again=render("_repeat",2,true,true,false);assert(full==again);again.clear();again.shrink_to_fit();
 auto compare=[&](const std::vector<U>&a){size_t n=0;for(size_t i=0;i<a.size();i++)n+=a[i]!=full[i];return n;};
 auto off=render("_astral_off",2,false,true,false);auto skyDelta=compare(off);off.clear();off.shrink_to_fit();auto direct=render("_direct_only",1,true,true,false);auto bounceDelta=compare(direct);direct.clear();direct.shrink_to_fit();auto dry=render("_fx_off",2,true,false,false);auto fxDelta=compare(dry);dry.clear();dry.shrink_to_fit();auto no=render("_luminar_off",0,false,false,false);auto offDelta=compare(no);
 std::cout<<"full_repeat_exact 1 astral_delta "<<skyDelta<<" diffuse_bounce_delta "<<bounceDelta<<" wet_reflection_glare_lens_delta "<<fxDelta<<" luminar_texmat_off_delta "<<offDelta<<"\n";
 assert(skyDelta>1000&&bounceDelta>1000&&fxDelta>1000&&offDelta>10000);
 return 0;
}
