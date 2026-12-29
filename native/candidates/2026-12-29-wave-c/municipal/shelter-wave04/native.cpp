#include "render.hpp"
#include <memory>
#include <fstream>
#include <cassert>
#include <cstdio>
#include <sstream>
#include <map>
#include <chrono>
double now(){return 0;}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
using municipal4::Payload;using municipal4::Admission;
struct Record{uint16_t obj,role;int8_t slot;uint8_t flag,r,g,b,pad[3];float p[9],uv[6];};static_assert(sizeof(Record)==72);
struct Variant{std::vector<Record> faces;unsigned slots=0;};
std::vector<Variant> loadGeometry(const char*path){
 std::ifstream f(path,std::ios::binary);char magic[8];uint32_t count=0;assert(f.read(magic,8)&&memcmp(magic,"SHEL04\0\0",8)==0);assert(f.read((char*)&count,4)&&count==5);std::vector<Variant> v(count);
 for(auto&o:v){uint32_t n;assert(f.read((char*)&n,4)&&f.read((char*)&o.slots,4)&&n<20000&&o.slots<=3);o.faces.resize(n);assert(f.read((char*)o.faces.data(),n*sizeof(Record)));for(auto&r:o.faces){assert(r.flag<=2&&r.role<20&&r.slot>=-1&&r.slot<int(o.slots));if(r.flag==1)assert(r.slot>=0);for(float q:r.p)assert(std::isfinite(q));for(float q:r.uv)assert(std::isfinite(q));}}
 assert(f.peek()==EOF);return v;
}
struct Bound{std::shared_ptr<const Payload> p;std::string label,status;};
std::vector<Bound> loadPanels(std::string dir){
 std::ifstream f(dir+"/manifest.tsv");std::vector<Bound> out;std::string line;
 while(std::getline(f,line)){std::istringstream row(line);auto p=std::make_shared<Payload>();std::string path,status,label;assert(row>>p->stop>>p->format>>p->revision>>p->w>>p->h>>p->digest>>path>>p->e>>p->n>>status>>label);assert(path.find('/')==std::string::npos&&p->w<=800&&p->h<=800);p->pixels.resize(size_t(p->w)*p->h);std::ifstream in(dir+"/"+path,std::ios::binary);assert(in.read((char*)p->pixels.data(),p->pixels.size()*4)&&in.peek()==EOF&&p->verify());out.push_back({p,label,status});}
 assert(out.size()==10);return out;
}
auto select(const std::vector<Bound>&v,std::string stop,std::string fmt,std::string rev="04a"){for(auto&a:v)if(a.p->stop==stop&&a.p->format==fmt&&a.label==rev)return a.p;throw std::runtime_error("missing generated payload");}
Admission admission(std::string owner,const Payload&p){return {owner,p.stop,p.format,p.revision,p.digest,p.e,p.n,0};}
V xyz(const Record&r,int j,V shift={}){return {r.p[j*3]+shift.x,r.p[j*3+1]+shift.y,r.p[j*3+2]+shift.z};}
struct Result{std::vector<U> rgb;std::vector<float> depth;size_t tris=0;uint64_t lit=0,texSamples=0;};
void stage(Frame&f){
 // Explicit local diagnostic backdrop, not a surveyed street or source asset.
 f.face({-7,0,-5},{7,0,-5},{7,0,4},{-7,0,4},{132,136,137});
 for(int i=-8;i<8;i++)f.face({float(i)*.8f,.002f,-4},{float(i)*.8f+.013f,.002f,-4},{float(i)*.8f+.013f,.002f,4},{float(i)*.8f,.002f,4},{105,109,110});
 f.face({-7,0,2.5f},{7,0,2.5f},{7,4,2.5f},{-7,4,2.5f},{82,98,108});
 for(int i=-6;i<6;i++)f.face({float(i),.2f,2.49f},{float(i)+.46f,.2f,2.49f},{float(i)+.46f,2.1f,2.49f},{float(i),2.1f,2.49f},{113,130,135});
}
void setupLight(Frame&f,const Variant&v){
 f.brixtonField=brixton::Field{};f.brixtonField.step=.45f;
 // Controlled two-source studio; actual shelter opaque triangles populate native occlusion BVH.
 f.brixtonField.lamps={{{-2,3.5f,-2},{.95f,.91f,.82f},6,.9f,false},{{2,3.0f,1.5f},{.62f,.78f,1.f},5,.6f,false}};
 for(auto&r:v.faces)if(r.flag!=2)f.brixtonField.add(xyz(r,0),xyz(r,1),xyz(r,2));
 f.regionalLights.clear();for(auto&l:f.brixtonField.lamps)f.regionalLights.push_back({l.p,l.radius});
 f.brixtonField.bake();assert(f.brixtonField.rays>0&&f.brixtonField.blocked>0&&f.brixtonField.lit>0);
}
Result draw(Frame&f,const Variant&v,bool panel,bool glass,bool light,bool occlude=false,const Variant* second=nullptr,bool mat=false){
 f.tris.clear();for(auto&b:f.bins)b.clear();f.image.assign(f.width*f.height,pack({96,116,132}));f.depth.assign(f.image.size(),0);f.brixtonEmission.assign(f.image.size(),0);f.brixtonLit.fill(0);f.texmatShaded.fill(0);f.municipal4Texmat=mat;
 f.brixtonMode=true;f.brixtonTransport=light;f.highburyDay=true;f.routeDusk=false;f.useLuminar=true;
 stage(f);
 auto submit=[&](const Variant& mesh,V shift,int slotBase){for(auto&r:mesh.faces){
  V a=xyz(r,0,shift),b=xyz(r,1,shift),c=xyz(r,2,shift);V col{float(r.r),float(r.g),float(r.b)};auto n=cross(b-a,c-a).normal();
  int tex=Frame::SOLID;float lod=.03f;
  if(r.flag==2){if(!glass)continue;
    // Blender->TEEF coordinate swap reverses winding. Submit outward, camera-facing surface only.
    if(n.dot(f.eye-a)>=0)continue;auto view=(f.eye-a).normal();float cos=clamp(-n.dot(view));
    lod=.055f+.38f*powf(1-cos,5.f);tex=Frame::BRIXTON_GLASS;
  }else if(r.flag==1&&panel)tex=Frame::MUNICIPAL4_FIRST+slotBase+r.slot;else if(r.flag==0&&municipal4::page(r.role)>=0)tex=Frame::MUNICIPAL4_MAT_FIRST+r.role;
  auto point=[&](int j,V pos){return Point{f.camera(pos),r.uv[j*2],r.uv[j*2+1],col};};
  f.tri(point(0,a),point(1,b),point(2,c),tex,lod);
 }};submit(v,{},0);if(second)submit(*second,{3.5f,0,0},8);
 if(occlude)f.face({-.1f,1.1f,-.45f},{1.1f,1.1f,-.45f},{1.1f,2.0f,-.45f},{-.1f,2.0f,-.45f},{44,58,64});
 f.raster();uint64_t samples=0;for(auto x:f.texmatShaded)samples+=x;return {f.image,f.depth,f.tris.size(),f.brixtonLitPixels(),samples};
}
void ppm(const Result&r,Frame&f,const char*p){FILE*out=fopen(p,"wb");assert(out);fprintf(out,"P6\n%d %d\n255\n",f.width,f.height);for(auto x:r.rgb){unsigned char px[]={static_cast<unsigned char>(x),static_cast<unsigned char>(x>>8),static_cast<unsigned char>(x>>16)};fwrite(px,1,3,out);}fclose(out);}
size_t difference(const Result&a,const Result&b){assert(a.depth==b.depth);size_t n=0;for(size_t i=0;i<a.rgb.size();i++)if(a.rgb[i]!=b.rgb[i]){assert(a.depth[i]>0);++n;}return n;}
int main(int argc,char**argv){
 assert(argc==4||argc==5);bool noBank=argc==5&&std::string(argv[4])=="no-bank";assert(argc==4||noBank);auto v=loadGeometry(argv[1]);auto panels=loadPanels(argv[2]);std::vector<std::string> stops;for(auto&b:panels)if(b.p->format=="wide"&&b.label=="04a")stops.push_back(b.p->stop);assert(stops.size()==4);
 auto park=std::make_unique<Park>();auto fp=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});auto& f=*fp;assert(f.texmatBank.enabled()!=noBank);f.resolution(1);f.focus=750;f.fogRamp=0;f.eye={.2f,1.85f,-5.0f};f.forward=V{-.2f,-.05f,5.f}.normal();f.right=V{f.forward.z,0,-f.forward.x}.normal();f.up=cross(f.forward,f.right).normal();
 for(size_t j=0;j<v.size();j++){f.municipalSlots=municipal4::Slots{};auto&var=v[j];auto stop=stops[j%stops.size()];setupLight(f,var);
  auto wide=select(panels,stop,"wide"),portrait=select(panels,stop,"portrait");auto&slots=f.municipalSlots.slot;
  std::vector<std::shared_ptr<const Payload>> assigned(var.slots,portrait);if(j<4)assigned[0]=wide;
  // Slot ordinals follow source object names, not geometric guesses; C slot1 is glass display, slot2 portrait flag.
  assert(f.municipalSlots.admitGroup("fixture-"+std::to_string(j),0,assigned,0));
  for(unsigned i=0;i<var.slots;i++){auto p=assigned[i];auto owner="fixture-"+std::to_string(j)+"/slot-"+std::to_string(i);assert(!slots[i].update(true,"wrong",p,p->e,p->n,0));assert(!slots[i].update(true,owner,p,p->e,p->n,25));assert(slots[i].update(true,owner,p,p->e,p->n,24));assert(slots[i].update(true,owner,p,p->e,p->n,32));assert(!slots[i].update(true,owner,p,p->e,p->n,32.01));assert(slots[i].update(true,owner,p,p->e,p->n,0));}
  auto baseline=draw(f,var,false,true,true),on=draw(f,var,true,true,true),again=draw(f,var,true,true,true);assert(on.rgb==again.rgb&&on.depth==again.depth&&on.tris==again.tris);
  auto d=difference(baseline,on);assert(d>100);Variant stageOnly;auto stageFrame=draw(f,stageOnly,false,false,true);for(size_t i=0;i<on.rgb.size();i++)if(on.rgb[i]!=baseline.rgb[i])assert(on.depth[i]>stageFrame.depth[i]);
  auto material=draw(f,var,true,true,true,false,nullptr,true);auto matD=difference(on,material);assert((noBank?(matD==0&&material.texSamples==0):(matD>0&&material.texSamples>0))&&on.texSamples==0);for(size_t i=0;i<on.rgb.size();i++)if(on.rgb[i]!=material.rgb[i])assert(on.depth[i]>stageFrame.depth[i]);
  auto noGlass=draw(f,var,true,false,true);auto glassD=difference(on,noGlass);if(j<4)assert(glassD>0);else assert(!glassD);
  auto noLight=draw(f,var,true,true,false);auto lightD=difference(on,noLight);assert(lightD>0&&on.lit>0&&noLight.lit==0);
  for(unsigned i=0;i<var.slots;i++){auto p=assigned[i];auto owner="fixture-"+std::to_string(j)+"/slot-"+std::to_string(i);assert(!slots[i].update(false,owner,p,p->e,p->n,0));}
  auto disabled=draw(f,var,true,true,true);assert(disabled.rgb==baseline.rgb&&disabled.depth==baseline.depth);
  for(unsigned i=0;i<var.slots;i++){auto p=assigned[i];auto owner="fixture-"+std::to_string(j)+"/slot-"+std::to_string(i);assert(slots[i].update(true,owner,p,p->e,p->n,0));}
  auto occOff=draw(f,var,false,true,true,true),occOn=draw(f,var,true,true,true,true);assert(occOff.depth==occOn.depth);size_t occ=0;for(size_t i=0;i<on.depth.size();i++)if(occOff.depth[i]>baseline.depth[i]){++occ;assert(occOff.rgb[i]==occOn.rgb[i]);}
  auto vis=difference(occOff,occOn);if(j<4)assert(occ>0&&vis<d);else assert(vis<=d);
  for(unsigned i=0;i<var.slots;i++){auto p=assigned[i];auto wrong=select(panels,stops[(j+1)%stops.size()],p->format);auto owner="fixture-"+std::to_string(j)+"/slot-"+std::to_string(i);assert(!slots[i].update(true,owner,wrong,p->e,p->n,0));}
  auto rejected=draw(f,var,true,true,true);assert(rejected.rgb==baseline.rgb&&rejected.depth==baseline.depth);
  if(j==0){
   auto nw=select(panels,stop,"wide","04b"),np=select(panels,stop,"portrait","04b");
   auto otherW=select(panels,stops[1],"wide"),otherP=select(panels,stops[1],"portrait");
   assert(!f.municipalSlots.admitGroup("fixture-0",0,{nw,portrait},0)); // mixed revision
   assert(!f.municipalSlots.admitGroup("fixture-0",0,{wide,otherP},0)); // mixed stop
   assert(!f.municipalSlots.admitGroup("fixture-0",15,{wide,portrait},0)); // bound
   assert(f.municipalSlots.admitGroup("fixture-0",0,{nw,np},0));
   assert(!slots[0].update(true,"fixture-0/slot-0",wide,wide->e,wide->n,0));
   assert(slots[0].update(true,"fixture-0/slot-0",nw,nw->e,nw->n,0));
   assert(slots[1].update(true,"fixture-0/slot-1",np,np->e,np->n,0));
   auto revised=draw(f,var,true,true,true);auto revD=difference(on,revised);assert(revD>0);
   assert(f.municipalSlots.admitGroup("fixture-0",0,{otherW,otherP},0));
   assert(slots[0].update(true,"fixture-0/slot-0",otherW,otherW->e,otherW->n,0));
   assert(slots[1].update(true,"fixture-0/slot-1",otherP,otherP->e,otherP->n,0));
   auto other=draw(f,var,true,true,true);auto switchD=difference(on,other);assert(switchD>0);
   auto tamper=std::make_shared<Payload>(*otherW);tamper->pixels[0]^=1;assert(!slots[0].update(true,"fixture-0/slot-0",tamper,otherW->e,otherW->n,0));
   // Separate source-layout fixtures, two independently admitted stop owners in same frame.
   assert(f.municipalSlots.admitGroup("fixture-0",0,{wide,portrait},0));assert(f.municipalSlots.admitGroup("fixture-B",8,{otherP},0));
   assert(!f.municipalSlots.admitGroup("fixture-C",8,{portrait},0));
   assert(slots[0].update(true,"fixture-0/slot-0",wide,wide->e,wide->n,0));
   assert(slots[1].update(true,"fixture-0/slot-1",portrait,portrait->e,portrait->n,0));
   assert(slots[8].update(true,"fixture-B/slot-0",otherP,otherP->e,otherP->n,0));
   auto pair=draw(f,var,true,true,false,false,&v[4]);assert(!slots[8].update(true,"fixture-0/slot-0",otherP,otherP->e,otherP->n,0));
   auto single=draw(f,var,true,true,false,false,&v[4]);auto pairD=difference(pair,single);assert(pairD>0);
   assert(slots[0].active==wide&&slots[1].active==portrait&&!slots[8].active);
   printf("group_revision_changed=%zu stop_switch_changed=%zu simultaneous_second_owner_changed=%zu mixed_stop_revision_slot_overlap_tamper_rejected=yes depth_exact=yes\n",revD,switchD,pairD);
  }
  if(!noBank){std::string path=std::string(argv[3])+"/variant-"+std::to_string(j);ppm(on,f,(path+"-on.ppm").c_str());ppm(baseline,f,(path+"-off.ppm").c_str());ppm(noGlass,f,(path+"-noglass.ppm").c_str());ppm(material,f,(path+"-texmat.ppm").c_str());std::ofstream depth(path+"-on.depth",std::ios::binary);depth.write((const char*)on.depth.data(),on.depth.size()*sizeof(float));}
  printf("variant=%zu source_faces=%zu slots=%u submitted=%zu panel_changed=%zu glass_changed=%zu direct_changed=%zu texmat_changed=%zu texmat_samples=%llu lit_writes=%llu occluder_pixels=%zu visible_panel_changed=%zu rays=%llu blocked=%llu lit_rays=%llu optout_depth_repeat_exact=yes panel_and_texmat_scope_only=yes\n",j,var.faces.size(),var.slots,on.tris,d,glassD,lightD,matD,(unsigned long long)material.texSamples,(unsigned long long)on.lit,occ,vis,(unsigned long long)f.brixtonField.rays,(unsigned long long)f.brixtonField.blocked,(unsigned long long)f.brixtonField.lit);
  fflush(stdout);
 }
}
