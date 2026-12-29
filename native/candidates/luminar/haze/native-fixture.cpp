#include "haze.hpp"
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
#include "multifleet.hpp"
#include "fleet-data.hpp"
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
#include "viewport-effects-haze.hpp"
int main(int argc,char**argv){
 assert(argc>=2);std::string dir=argv[1];std::ifstream in(dir+"/scene.tri",std::ios::binary);char h[8];uint32_t n=0;in.read(h,8);in.read((char*)&n,4);assert(!memcmp(h,"WLTRI01",7)&&n==90520);std::vector<T> ts(n);in.read((char*)ts.data(),sizeof(T)*n);assert(in.good()&&in.peek()==EOF);
 auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});f->resolution(getenv("UHD")?4:2);
 bool side=getenv("SIDE")!=nullptr;f->eye=side?V{-26,3.0f,31}:V{4,3.2f,38};V look=side?V{4,11,-16}:V{0,12,-18};f->forward=(look-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=f->width*(side?.68f:.73f);f->t=0;f->wet=.78f;f->fogRamp=0.f; // isolated Haze path; production opt-out preserves original fog.f->routeDusk=false;f->fullFX=true;
 f->useLuminar=true;assert(f->texmatActive());loadScreen();
 astral_native::Catalogue cat;assert(cat.load("stars.csv")&&cat.stars.size()==15537);astral::Ephemeris ep;assert(ep.load("ephemeris.bin"));double utc=1798416000.;auto ob=astral::observe(ep,utc,51.5101,-.1348,25);assert(ob.valid);
 astral_native::SkyState sky;sky.enabled=true;sky.unixUtcSeconds=utc;sky.latitudeDeg=51.5101;sky.longitudeDeg=-.1348;sky.observerAltitudeM=25;sky.sun={{ob.sun.enu.x,ob.sun.enu.y,ob.sun.enu.z},ob.sun.angularRadiusRad};sky.moon={{ob.moon.enu.x,ob.moon.enu.y,ob.moon.enu.z},ob.moon.angularRadiusRad};sky.lunarIlluminatedFraction=ob.lunarIlluminatedFraction;sky.aerosolOpticalDepth=.18;sky.skyglowScale=6;
 auto env=astral_environment::evaluate(astral_environment::geometry(ob));assert(env.valid);
 std::cout<<"astral_sun_alt_deg "<<asin(ob.sun.enu.z)/astral_native::Rad<<" moon_alt_deg "<<asin(ob.moon.enu.z)/astral_native::Rad<<" moon_phase "<<sky.lunarIlluminatedFraction<<" moon_direct_lux_proxy "<<env.moon.directNormalLux<<"\n";
 piccadilly::City city;for(int i=0;i<791;i++)city.step();std::unordered_map<unsigned,teef_lamps::State> signals;
 FleetDraw mini;assert(mini.load("mini.triz","mini-atlas.rgbz","adapters/mini.mask"));auto fleet=loadAll();
 struct ACar{V at;float yaw,dist;unsigned type,id;teef_lamps::Input ctl;teef_lamps::State st;};std::vector<ACar> carsToDraw;
  f->brixtonField=brixton::Field{};f->brixtonField.step=2.0f;
 for(int i=0;i<16;i++){auto a=cue(i,0);V col{powf(a[0]/255.f,2.2f),powf(a[1]/255.f,2.2f),powf(a[2]/255.f,2.2f)};f->brixtonField.lamps.push_back({lampPos[i],col,39,64,false,lampAxis[i],1});sky.emitters.push_back({astral_native::worldENU(lampPos[i]),5200*(col.x+col.y+col.z)/3,.36+.35*col.x});f->regionalLights.push_back({lampPos[i],39});}
 for(auto&tr:ts)if(tr.role!=77)f->brixtonField.add(pos(tr.p[0]),pos(tr.p[1]),pos(tr.p[2]));f->brixtonField.bake();
 std::cout<<"city_population "<<city.people.size()<<" cars "<<city.cars.size()<<" static_direct_rays "<<f->brixtonField.rays<<"\n";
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
 std::vector<Source> sources;for(unsigned i=0;i<16;i++)sources.push_back({D(lampPos[i]+lampAxis[i]*.10f),D(lampAxis[i]),sp(i,0),true});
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
 // The cycle prefix (scene, immutable DLT/LED graph, receiver stencils and
 // actual ephemeris) is unchanged. This is a fixed-camera differential test.
 assert(argc==3);std::string out=argv[2];
 f->resolution(1);f->eye={4.f,3.2f,38.f};look={0,12,-18};f->forward=(look-f->eye).normal();
 f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=f->width*.73f;
 f->t=0;f->wet=.42f;f->fogRamp=0.f; // isolated Haze path; production opt-out preserves original fog.f->routeDusk=false;f->fullFX=true;
 const unsigned miniType=fleet.size();
 auto extent=[&](unsigned type){return type==miniType?V{1.90f,.75f,.95f}:fleet[type].extent;};
 auto normalLight=[&](const astral_environment::Source&src,float exposure){return V{float(src.relativeTransmittance[0]),float(src.relativeTransmittance[1]),float(src.relativeTransmittance[2])}*exposure;};
 auto lightDirection=[&](const auto&v){return V{float(v.x),float(v.z),-float(v.y)};};
 auto hash=[&](const void *p,size_t n,uint64_t h=1469598103934665603ULL){auto a=(const unsigned char*)p;for(size_t i=0;i<n;i++){h^=a[i];h*=1099511628211ULL;}return h;};
 auto addHash=[&](uint64_t&h,const auto&v){h=hash(&v,sizeof(v),h);};
 struct Head{V pos,aim;};
 struct Foot{V c,a,b,e;};
 struct Snapshot {std::vector<U> rgbBefore,rgb;std::vector<float> depth;std::vector<uint8_t> mask,wetMask;uint64_t skyHash=0,geometry=0,actor=0,lightMask=0,wetHash=0,tex=0,dlt=0,carTex=0,sr=0,sb=0,sl=0,mr=0,mb=0,ml=0,hr=0,hb=0,hl=0,sh=0,mh=0;unsigned nh=0;size_t ntri=0;size_t reflections=0,visibleMoon=0,skyMoonWrites=0;std::vector<uint8_t> sunVisibility,moonVisibility;};
 auto freezeCars=[&](bool night){
  std::vector<Foot> occupied;std::unordered_map<unsigned,teef_lamps::State> frozenSignals;carsToDraw.clear();
  for(size_t i=0;i<city.cars.size();i++){
   auto&car=city.cars[i];auto p=city.carPos(car);V at={p.x+7037.75f,.08f,p.z-5456.5f};unsigned type=unsigned(i%(fleet.size()+1));V ex=extent(type);
   if(at.z< -14||at.z>43||hypotf(at.x-12,at.z-9)<6.1f+ex.x||fabs(at.x)>44||!f->visible(at+Y,2.6f+ex.x,115))continue;
   auto next=car;next.s+=.4f;auto q=city.carPos(next);float yaw=atan2f(q.z-p.z,q.x-p.x);
   Foot ff={at,{cosf(yaw),0,sinf(yaw)},{-sinf(yaw),0,cosf(yaw)},ex};bool coll=false;
   for(auto&o:occupied){bool apart=false;for(V ax:{ff.a,ff.b,o.a,o.b}){float rad=ex.x*fabs(ax.dot(ff.a))+ex.z*fabs(ax.dot(ff.b))+o.e.x*fabs(ax.dot(o.a))+o.e.z*fabs(ax.dot(o.b))+.24f;if(fabs((at-o.c).dot(ax))>=rad){apart=true;break;}}if(!apart){coll=true;break;}}
   if(coll)continue;occupied.push_back(ff);teef_lamps::Input ctl;ctl.serviceBrake=car.brake?1.f:0.f;ctl.signal=car.turn>0?teef_lamps::Right:car.turn<0?teef_lamps::Left:teef_lamps::None;ctl.dipped=night;auto&st=frozenSignals[car.id];st.tick(ctl,city.tick*24);
   carsToDraw.push_back({at,yaw,car.s,type,car.id,ctl,st});
  }
  assert(carsToDraw.size()>0);
 };
 uint64_t timeHash=0;auto cameraHash=[&](){uint64_t h=1469598103934665603ULL;addHash(h,f->eye);addHash(h,f->forward);addHash(h,f->focus);addHash(h,f->t);addHash(h,f->wet);return h;};
 auto celestial=[&](double hour){return astral::observe(ep,1798416000.+hour*3600.,51.5101,-.1348,25);};
 const auto actual14=celestial(14);assert(actual14.valid);
 struct TestCase {const char*name;double hour;bool solarFlag,moonFlag,substituteDirection;};
 const TestCase cases[]={{"solar-10",10.,true,false,false},{"lunar-04",4.,false,true,false}};
 std::vector<Snapshot> onTests,offTests;
 for(auto spec:cases){
  if(std::string(spec.name)=="lunar-visible-04"){
   f->eye={4.f,3.2f,-18.f};look=f->eye+V{0,.43f,1.f}*45.f;f->forward=(look-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=f->width*.50f;
  }
  utc=1798416000.+spec.hour*3600.;ob=astral::observe(ep,utc,51.5101,-.1348,25);assert(ob.valid);env=astral_environment::evaluate(astral_environment::geometry(ob));assert(env.valid);
  sky.unixUtcSeconds=utc;sky.sun={{ob.sun.enu.x,ob.sun.enu.y,ob.sun.enu.z},ob.sun.angularRadiusRad};sky.moon={{ob.moon.enu.x,ob.moon.enu.y,ob.moon.enu.z},ob.moon.angularRadiusRad};sky.lunarIlluminatedFraction=ob.lunarIlluminatedFraction;
  float alt=asin(ob.sun.enu.z)/astral_native::Rad,day=float(env.twilightEnvelope);
  float daylight=clamp(float(env.globalHorizontalSolarWm2)/185.f,0.f,1.f);float night=1.f-.85f*day;
  // Preserve the cycle's exact physically driven exposure and ambience.
  f->cycleNight=night;f->cycleAmbient=lerp(V{.17f,.20f,.24f},V{1.10f,1.23f,1.40f},.55f*day+.45f*daylight);
  V sunDir=lightDirection(spec.substituteDirection?actual14.sun.enu:ob.sun.enu),moonDir=lightDirection(ob.moon.enu);
  V sunL=normalLight(env.sun,float(env.sun.directNormalLux*.000060));V moonL=V{.76f,.86f,1.f}*float(env.moon.directNormalLux*.17);
  // The actor-only approximate unoccluded solar tint is zero for every test.
  // This test isolates directional direct light in the static DLT receiver,
  // never adds another sun term to an already illuminated static receiver.
  f->cycleSunDir=lightDirection(ob.sun.enu);f->cycleSunTint={};f->haze=lerp(V{24,32,45},V{151,182,211},day);
  freezeCars(alt<.5f);std::vector<Head> headlights;
  sky.emitters.clear();for(int i=0;i<16;i++){auto a=cue(i,0);sky.emitters.push_back({astral_native::worldENU(lampPos[i]),5200*night*(a[0]+a[1]+a[2])/(3.*255),.36});}
  if(alt<.5f)for(auto&v:carsToDraw){V a{cosf(v.yaw),0,sinf(v.yaw)};for(int k=0;k<2;k++){V local=v.type==miniType?mini.head[k]:fleet[v.type].head[k];if(v.type!=miniType&&!fleet[v.type].headCount[k])continue;V p=FleetDraw::world(local,v.at,v.yaw);headlights.push_back({p+a*.08f,(a-Y*.08f).normal()});sky.emitters.push_back({astral_native::worldENU(p),210,.5});}}
  uint64_t actorHash=1469598103934665603ULL;addHash(actorHash,city.tick);for(auto&v:carsToDraw){addHash(actorHash,v.id);addHash(actorHash,v.at);addHash(actorHash,v.yaw);addHash(actorHash,v.type);addHash(actorHash,v.dist);}
  uint64_t lockHash=cameraHash();addHash(lockHash,utc);addHash(lockHash,f->cycleAmbient);addHash(lockHash,f->cycleNight);addHash(lockHash,f->haze);
  const auto graphStats=G.stats;
  std::cout<<std::setprecision(9)<<"CASE "<<spec.name<<" hour "<<spec.hour<<" UTC "<<utc<<" sunAlt "<<alt<<" moonAlt "<<asin(ob.moon.enu.z)/astral_native::Rad<<" moonFraction "<<ob.lunarIlluminatedFraction<<" solarLux "<<env.sun.directNormalLux<<" lunarLux "<<env.moon.directNormalLux<<" receiverSunDir "<<sunDir.x<<","<<sunDir.y<<","<<sunDir.z<<" lunarDir "<<moonDir.x<<","<<moonDir.y<<","<<moonDir.z<<" sunRGB "<<sunL.x<<","<<sunL.y<<","<<sunL.z<<" moonRGB "<<moonL.x<<","<<moonL.y<<","<<moonL.z<<" lock "<<std::hex<<lockHash<<std::dec<<" cars "<<carsToDraw.size()<<" heads "<<headlights.size()<<std::endl;
  assert(spec.solarFlag?env.sun.directNormalLux>0:env.moon.directNormalLux>0);
  auto render=[&](bool enableSun,bool enableMoon,std::string label)->Snapshot{
   Snapshot S;S.actor=actorHash;S.sunVisibility.resize(patches.size());S.moonVisibility.resize(patches.size());
   f->useLuminar=true;f->dltMode=2;f->brixtonMode=true;f->brixtonTransport=true;f->fullFX=true;reset(*f);
   f->dltPixels.fill(0);f->carMaterialPixels.fill(0);f->fullEmission.assign(f->image.size(),0);f->wetVisible.assign(f->image.size(),0);
   auto sk=astral_native::render(*f,cat,sky);assert(sk.applied);S.skyMoonWrites=sk.moonPixels;S.skyHash=hash(f->image.data(),f->image.size()*sizeof(U));
   const auto&o=G.output();
   for(unsigned i=0;i<patches.size();i++){
    auto&patch=patches[i];V p=vv(patch.p),n=vv(patch.n);V direct=vv(o.direct[i]*(night/patch.area)),indirect=vv(o.indirect[i]*(night/patch.area));float cs=n.dot(sunDir),cm=n.dot(moonDir);
    if(cs>0&&env.sun.directNormalLux>0){++S.sr;bool blocked=bvh.dltHit(0,p+n*.035f,sunDir*250.f,.0001f,.9999f);S.sunVisibility[i]=blocked?1:2;if(blocked)++S.sb;else{++S.sl;if(enableSun)direct=direct+sunL*cs;}}
    if(cm>0&&env.moon.directNormalLux>0){++S.mr;bool blocked=bvh.dltHit(0,p+n*.035f,moonDir*250.f,.0001f,.9999f);S.moonVisibility[i]=blocked?1:2;if(blocked)++S.mb;else{++S.ml;if(enableMoon)direct=direct+moonL*cm;}}
    for(auto&h:headlights){V d=p-h.pos;float dist=d.length();if(dist<.2f||dist>30)continue;V fwd=d/dist;float beam=h.aim.dot(fwd),receive=-n.dot(fwd);if(beam<.72f||receive<=0)continue;++S.hr;if(bvh.dltHit(0,h.pos,d,.005f,.995f))++S.hb;else{++S.hl;float c=receive*powf(beam,12)*9/(dist*dist+1.f);direct=direct+V{1.f,.88f,.73f}*c;}}
    f->dltReceivers[i]={direct,indirect,wet[i]*.55f};
   }
   for(unsigned k=0;k<spans.size();k++){V sum{};for(unsigned i=spans[k].start;i<spans[k].end;i++){auto&r=f->dltReceivers[targets[i]];sum=sum+(r.direct+r.indirect)*weights[i];}vertexLighting[k]=sum*spans[k].scale;}
   for(unsigned i=0;i<parts.size();i++){auto&p=parts[i];if(p.t.role==77){draw(*f,p.t);continue;}int id=p.id>=0?p.id:int(patches.size());std::array<V,3>L{};for(int j=0;j<3;j++)L[j]=vertexLighting[vertexRefs[i][j]];draw(*f,p.t,id,&L);}
   S.nh=piccadilly::drawActors(*f,city,{0,0,0},72,true);for(auto&v:carsToDraw){if(v.type==miniType)mini.draw(*f,v.at,v.yaw,v.ctl,v.st,city.tick*24);else{fleet[v.type].draw(*f,v.at,v.yaw,v.dist,v.ctl,v.st,city.tick*24);if(fleet[v.type].two)drawRider(*f,fleet[v.type],v.at,v.yaw,v.dist,v.id);}}
   S.ntri=f->tris.size();uint64_t geom=1469598103934665603ULL;for(auto&t:f->tris){for(auto*q:{&t.a,&t.b,&t.c}){addHash(geom,q->p);addHash(geom,q->u);addHash(geom,q->v);}addHash(geom,t.tex);addHash(geom,t.dltPatch);}S.geometry=geom;
   f->raster();S.rgbBefore=f->image;S.depth=f->depth;S.mask=f->fullEmission;S.wetMask=f->wetVisible;
   // Count physically projected lunar-disc sky pixels not covered by scene depth.
   // Projection uses actual local ENU direction; no artificial moon sprite or size.
   float mdepth=moonDir.dot(f->forward);
   if(mdepth>0 && sky.moon.enu.z>0 && S.skyMoonWrites){
    float mx=f->cx+moonDir.dot(f->right)*f->focus/mdepth,my=f->cy-moonDir.dot(f->up)*f->focus/mdepth;
    float radius=float(f->focus*std::tan(sky.moon.angularRadiusRad)/mdepth);
    for(int yy=std::max(0,int(my-radius-1));yy<std::min(f->height,int(my+radius+2));yy++)for(int xx=std::max(0,int(mx-radius-1));xx<std::min(f->width,int(mx+radius+2));xx++){
     V ray=(f->forward+f->right*((xx+.5f-f->cx)/f->focus)-f->up*((yy+.5f-f->cy)/f->focus)).normal();
     if(ray.dot(moonDir)>=std::cos(sky.moon.angularRadiusRad)&&S.depth[size_t(yy)*f->width+xx]==0)++S.visibleMoon;
    }
   }
   if(std::string(spec.name)=="lunar-visible-04")assert(S.visibleMoon>3);
   S.lightMask=hash(S.mask.data(),S.mask.size());S.wetHash=hash(S.wetMask.data(),S.wetMask.size());
   for(auto x:f->dltPixels)S.dlt+=x;for(auto x:f->carMaterialPixels)S.carTex+=x;S.tex=f->texmatPixels();

   // Same native scene, TexMat, direct Luminar and Astral results are used for all variants.
   // Reflection is composited at the surface; volume runs BEFORE depth-tested source bloom and lens.
   auto ref=applyEffects(*f,ts,true,false);auto base=f->image;auto depthBefore=f->depth;
   auto oldEmission=f->fullEmission;auto oldWet=f->wetVisible;
   f->image=base;applyEffects(*f,ts,false,true);f->raster(true);auto clear=f->image;
   f->image=S.rgbBefore;auto oldfx=applyEffects(*f,ts,true,true);f->raster(true);
   assert(f->image==clear); // splitting native reflection and glare is byte-identical when Haze is off
   auto v=[](V q){return haze::Vec{q.x,q.y,q.z};};
   haze::Camera camera{v(f->eye),v(f->forward.normal()),v(f->right.normal()),v(f->up.normal()),f->width,f->height,f->cx,f->cy,f->focus};
   haze::Config cfg;cfg.workers=6;
   const bool nightScene=alt<.0f;
   haze::Light daylight;daylight.towardSource=v((nightScene?moonDir:sunDir).normal());if(daylight.towardSource.len()<.9)daylight.towardSource={0,1,0};
   if(nightScene){daylight.ambient={.017f,.023f,.040f};daylight.directional={.00035f,.0004f,.0005f};}
   else {daylight.ambient={.37f,.46f,.57f};daylight.directional={.026f,.025f,.020f};}
   std::vector<haze::PointLight> lightPts;
   if(nightScene)for(int k=0;k<16;k++){auto a=cue(k,0);lightPts.push_back({v(lampPos[k]),{float(a[0])/255*.75f,float(a[1])/255*.75f,float(a[2])/255*.75f},2,32});}
   haze::Weather baseWeather;baseWeather.enabled=true;baseWeather.wind={2,0,1};baseWeather.time=6;baseWeather.noiseStrength=.45f;
   struct W{std::string name;haze::Weather w;haze::Light l;};std::vector<W> ws;
   auto push=[&](std::string name,haze::Weather w,haze::Light l){ws.push_back({name,w,l});};
   auto off=baseWeather;off.enabled=false;push("clear-control",off,daylight);
   auto c=baseWeather;c.visibilityM=14000;c.humidity=.80f;c.cloudCover=.9f;c.cloudBaseM=320;c.cloudDepthM=270;c.cloudExtinction=.025f;auto cl=daylight;if(!nightScene){cl.ambient={.38f,.40f,.43f};cl.directional={.003f,.003f,.003f};}push("cloudy",c,cl);
   auto h=baseWeather;h.visibilityM=1300;h.humidity=.82f;h.pm25=30;push("hazy",h,daylight);
   auto fgy=baseWeather;fgy.visibilityM=115;fgy.humidity=.99f;fgy.fogStrength=.94f;fgy.fogScaleM=33;fgy.noiseStrength=.64f;auto fl=daylight;if(!nightScene){fl.ambient={.43f,.47f,.50f};fl.directional={.006f,.006f,.006f};}push("foggy",fgy,fl);
   auto poll=baseWeather;poll.visibilityM=10000;poll.pm25=220;poll.blackCarbonFraction=.22f;poll.humidity=.91f;auto pl=daylight;if(!nightScene){pl.ambient={.45f,.39f,.32f};pl.directional={.018f,.016f,.012f};}push("polluted",poll,pl);
   auto smoke=baseWeather;smoke.visibilityM=35000;smoke.plumes.push_back({{0,6,3},{29,15,29},{0,0,0},0,90,.11f});auto sl=daylight;push("smoky",smoke,sl);
   if(nightScene){ws.erase(std::remove_if(ws.begin(),ws.end(),[](const W&x){return x.name!="clear-control"&&x.name!="foggy"&&x.name!="smoky";}),ws.end());}
   auto writeJpeg=[&](const std::string&fn){std::string cmd="convert -size "+std::to_string(f->width)+"x"+std::to_string(f->height)+" -depth 8 RGB:- -quality 91 '"+fn+"'";FILE* p=popen(cmd.c_str(),"w");assert(p);std::vector<unsigned char> row(size_t(f->width)*3);for(int y=0;y<f->height;y++){for(int x=0;x<f->width;x++){auto q=f->image[size_t(y)*f->width+x];row[x*3]=q&255;row[x*3+1]=(q>>8)&255;row[x*3+2]=(q>>16)&255;}assert(fwrite(row.data(),1,row.size(),p)==row.size());}assert(pclose(p)==0);};
   for(auto&w:ws){
    haze::Volume v;auto t0=now();assert(v.build(camera,w.w,w.l,lightPts,cfg));auto t1=now();
    f->image=base;assert(v.apply(f->image.data(),f->depth.data(),f->image.size()));auto t2=now();
    auto pre=f->image;auto st=v.stats;
    // Exact repeated transport and unchanged depth, wet and source masks.
    f->image=base;assert(v.apply(f->image.data(),f->depth.data(),f->image.size()));assert(f->image==pre);
    assert(f->depth==depthBefore&&f->fullEmission==oldEmission&&f->wetVisible==oldWet);
    applyEffects(*f,ts,false,true);f->raster(true);size_t diff=0,skyDiff=0,sourceDiff=0;
    if(!w.w.enabled)assert(f->image==clear);else for(size_t i=0;i<clear.size();i++)if(f->image[i]!=clear[i]){diff++;skyDiff+=!f->depth[i];sourceDiff+=f->fullEmission[i]!=0;}
    if(w.w.enabled)assert(diff>1000&&st.changed>1000);
    auto tNear=v.lookup(f->cx,f->cy,5),tFar=v.lookup(f->cx,f->cy,100);
    std::cout<<std::setprecision(8)<<"HAZE "<<spec.name<<" "<<w.name<<" res "<<f->width<<"x"<<f->height<<" build_ms "<<(t1-t0)*1000<<" apply_ms "<<(t2-t1)*1000<<" froxel_bytes "<<st.bytes<<" samples "<<st.evaluations<<" changed_pre_bloom "<<st.changed<<" changed_final "<<diff<<" sky_changed "<<skyDiff<<" emissive_changed "<<sourceDiff<<" depth_exact 1 source_mask_exact 1 repeat_exact 1 split_optout_exact 1 centre_T_5m "<<tNear.T[1]<<" centre_T_100m "<<tFar.T[1]<<" rgb_hash "<<std::hex<<hash(f->image.data(),f->image.size()*sizeof(U))<<std::dec<<std::endl;
    writeJpeg(out+"/"+spec.name+"-"+w.name+".jpg");
   }
   f->image=clear;S.rgb=clear;S.reflections=ref.reflectionRays;
   S.sh=hash(S.sunVisibility.data(),S.sunVisibility.size());S.mh=hash(S.moonVisibility.data(),S.moonVisibility.size());
   assert(S.dlt>10000&&S.carTex>0&&S.nh>0&&G.stats.rays==graphStats.rays&&G.stats.sourceBuilds==graphStats.sourceBuilds);
   assert(S.sr==S.sb+S.sl&&S.mr==S.mb+S.ml&&S.hr==S.hb+S.hl);
   std::cout<<"RUN "<<spec.name<<" "<<label<<" Sun "<<enableSun<<" Moon "<<enableMoon<<" depth "<<std::hex<<hash(S.depth.data(),S.depth.size()*sizeof(float))<<" geometry "<<S.geometry<<" sky "<<S.skyHash<<" actors "<<S.actor<<" emission "<<S.lightMask<<" wet "<<S.wetHash<<" rgb "<<hash(S.rgb.data(),S.rgb.size()*sizeof(U))<<" sunVis "<<S.sh<<" moonVis "<<S.mh<<std::dec<<" sr "<<S.sr<<" sb "<<S.sb<<" sl "<<S.sl<<" mr "<<S.mr<<" mb "<<S.mb<<" ml "<<S.ml<<" hr "<<S.hr<<" hb "<<S.hb<<" hl "<<S.hl<<" tex "<<S.tex<<" dlt "<<S.dlt<<" car "<<S.carTex<<" people "<<S.nh<<" tris "<<S.ntri<<" reflections "<<S.reflections<<" rawMoonDiscWrites "<<S.skyMoonWrites<<" visibleUnoccludedMoonDiscSamples "<<S.visibleMoon<<std::endl;
   (void)label;
   return S;
  };
  // Hold the other celestial source ON in both. In lunar test the Sun is below horizon.
  auto snapshot=render(true,true,"baseline");assert(snapshot.ntri>100000&&snapshot.nh>0&&snapshot.tex>0&&snapshot.dlt>0);
 }
 return 0;
}
