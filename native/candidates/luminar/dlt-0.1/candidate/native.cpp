#include "render-piccadilly.hpp"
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
std::array<uint8_t,3> cue(int i,int phase){if(phase==0)return i<8?std::array<uint8_t,3>{248,208,152}:std::array<uint8_t,3>{240,240,235};if(phase==1)return i<8?std::array<uint8_t,3>{45,155,248}:std::array<uint8_t,3>{248,75,105};return {242,242,242};}
void screen(int phase){for(int y=0;y<adH;y++)for(int x=0;x<adW;x++){auto q=cue(std::min(7,x*8/adW)*2+std::min(1,y*2/adH),phase);size_t i=(size_t(y)*adW+x)*3;for(int j=0;j<3;j++)adPixels[i+j]=q[j];}}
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
int main(int argc,char**argv){
 assert(argc>=2);std::string dir=argv[1];std::ifstream in(dir+"/scene.tri",std::ios::binary);char h[8];uint32_t n=0;in.read(h,8);in.read((char*)&n,4);assert(!memcmp(h,"WLTRI01",7)&&n==90520);std::vector<T> ts(n);in.read((char*)ts.data(),sizeof(T)*n);assert(in.good()&&in.peek()==EOF);
 auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});f->resolution(argc>2?4:1);
 f->eye={4,3.2f,38};V look={0,10,-18};f->forward=(look-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=f->width*.83f;f->t=18;f->wet=0;f->fogRamp=0;f->routeDusk=false;
 f->useLuminar=true;assert(f->texmatActive());screen(0);reset(*f);f->useLuminar=false;f->brixtonMode=false;for(auto&t:ts)draw(*f,t);f->raster();ppm(*f,"legacy-off.ppm");
 f->useLuminar=true;f->brixtonMode=true;f->brixtonTransport=false;reset(*f);for(auto&t:ts)draw(*f,t);f->raster();ppm(*f,"legacy-ambient.ppm");
 // Match the pre-existing direct optical path with the feature disabled.
 f->brixtonField=brixton::Field{};f->brixtonField.step=2.f;
 for(int i=0;i<16;i++){auto a=cue(i,0);f->brixtonField.lamps.push_back({lampPos[i],{powf(a[0]/255.f,2.2f),powf(a[1]/255.f,2.2f),powf(a[2]/255.f,2.2f)},39,64,false,lampAxis[i],1});}
 for(auto& t:ts)if(t.role!=77)f->brixtonField.add(pos(t.p[0]),pos(t.p[1]),pos(t.p[2]));f->brixtonField.bake();
 f->brixtonTransport=true;reset(*f);for(auto&t:ts)draw(*f,t);f->raster();ppm(*f,"legacy-direct.ppm");assert(f->brixtonLitPixels()>10000);

#ifdef LEGACY
 return 0;
#else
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
  Material m=fromCooked(b.rgb*(1/b.area),b.rough/b.area,0,false);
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
 f->dltReceivers.resize(patches.size()+1);std::vector<float> wet(patches.size());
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
 auto render=[&](std::string name,int mode,int phase){
   screen(phase);f->dltMode=mode;f->useLuminar=true;f->brixtonMode=true;f->brixtonTransport=false;reset(*f);f->dltPixels.fill(0);
   auto irradiance=[&](int patch){auto&r=f->dltReceivers[size_t(patch)];return r.direct+(mode==2?r.indirect:V{});};
   const auto& o=G.output();RGB dib{},inb{};for(unsigned i=0;i<patches.size();i++){
    double mul=1/patches[i].area;f->dltReceivers[i]={vv(o.direct[i]*mul),vv(o.indirect[i]*mul),wet[i]};dib=dib+o.direct[i];inb=inb+o.indirect[i];}
   // Evaluate immutable geometry stencils using only updated optical values.
   auto rs=now();for(unsigned k=0;k<spans.size();k++){V sum{};for(unsigned i=spans[k].start;i<spans[k].end;i++)sum=sum+irradiance(targets[i])*weights[i];vertexLighting[k]=sum*spans[k].scale;}
   for(unsigned i=0;i<parts.size();i++){auto& p=parts[i];if(p.t.role==77){draw(*f,p.t);continue;}int id=p.id>=0?p.id:int(patches.size());std::array<V,3> L{};for(int j=0;j<3;j++)L[j]=vertexLighting[vertexRefs[i][j]];draw(*f,p.t,id,&L);}
   auto re=now();f->raster();auto rr=now();ppm(*f,name+".ppm");
   std::cout<<"surface_interpolation_keys="<<spans.size()<<" submit_interpolate_ms="<<(re-rs)*1000<<" raster_ms="<<(rr-re)*1000<<"\n";uint64_t writes=0;for(auto x:f->dltPixels)writes+=x;
   std::cout<<"mode="<<name<<" submitted="<<f->tris.size()<<" dlt_writes="<<writes<<" texmat="<<f->texmatPixels()<<" direct="<<dib.r<<","<<dib.g<<","<<dib.b<<" indirect="<<inb.r<<","<<inb.g<<","<<inb.b<<"\n";
   assert(writes>10000&&f->texmatPixels()>10000);return f->image;
 };
 auto direct=render("warm-direct",1,0);auto bounce=render("warm-bounced",2,0);size_t delta=0;for(size_t i=0;i<direct.size();i++)delta+=direct[i]!=bounce[i];assert(delta>100);std::cout<<"warm_bounce_changed="<<delta<<"\n";
 auto t0=now();for(unsigned i=0;i<16;i++)assert(G.updateSource(i,sp(i,1),17));auto t1=now();assert(G.stats.rays==oldStats.rays&&G.stats.sourceBuilds==oldStats.sourceBuilds);std::cout<<"16_source_delta_ms="<<(t1-t0)*1000<<"\n";
 auto cool=render("cool-bounced",2,1);Graph reference;auto rb0=now();assert(reference.bake(patches,[&](){auto q=sources;for(unsigned i=0;i<q.size();i++)q[i].flux=sp(i,1);return q;}(),cfg,17,visible));std::cout<<"source_full_rebake_ms="<<(now()-rb0)*1000<<"\n";double err=0;for(unsigned j=0;j<patches.size();j++)for(int c=0;c<3;c++){err=std::max(err,std::abs(reference.output().direct[j][c]-G.output().direct[j][c]));err=std::max(err,std::abs(reference.output().indirect[j][c]-G.output().indirect[j][c]));}assert(err<1e-8);std::cout<<"incremental_full_rebuild_error="<<err<<"\n";
 // Material-only change local to one patch (wet road), no rays. 
 size_t selected=0;double closest=1e30;for(unsigned i=0;i<patches.size();i++)if(roles[i]==71){auto p=patches[i].p;double d=p.x*p.x+(p.z-5)*(p.z-5);if(d<closest){selected=i;closest=d;}}
 auto mat=fromCooked(patchAlbedos[selected],patchRough[selected],1,false);assert(mat.sane());auto before=G.stats;auto tm=now();assert(G.editMaterial(selected,mat,17));wet[selected]=1;auto tn=now();
 assert(G.stats.rays==before.rays&&G.stats.sourceBuilds>before.sourceBuilds);std::cout<<"material_patch="<<selected<<" material_source_rebuilds="<<G.stats.sourceBuilds-before.sourceBuilds<<" material_ms="<<(tn-tm)*1000<<"\n";render("cool-wet-patch",2,1);
 patches[selected].m=mat;Graph editRef;auto updated=sources;for(unsigned i=0;i<updated.size();i++)updated[i].flux=sp(i,1);assert(editRef.bake(patches,updated,cfg,17,visible));double me=0;for(unsigned j=0;j<patches.size();j++)for(int c=0;c<3;c++)me=std::max(me,std::abs(editRef.output().indirect[j][c]-G.output().indirect[j][c]));assert(me<1e-8);std::cout<<"material_full_rebuild_error="<<me<<"\n";
 assert(!G.updateSource(0,{1,1,1},18));G.invalidate();assert(!G.isReady(17));
 return 0;
#endif
}
