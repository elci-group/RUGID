#define main original_wave04_main
#include "native.cpp"
#undef main
#include <filesystem>

// The preceding Wave04 renderer, shelter bytes and placement/slotted owner
// contract are unchanged. This executable tests a new actual schedule payload
// against those exact render entrypoints, not a separate diagram renderer.
std::string seal(const void* bytes,size_t size){
 unsigned char sh[32];SHA256((const unsigned char*)bytes,size,sh);
 const char* h="0123456789abcdef";std::string out;for(unsigned char b:sh){out+=h[b>>4];out+=h[b&15];}return out;
}
std::string pix(const Result&r,const Frame&f){
 std::string header="P6\n"+std::to_string(f.width)+" "+std::to_string(f.height)+"\n255\n";
 std::vector<unsigned char> p(header.begin(),header.end());p.reserve(p.size()+r.rgb.size()*3);
 for(auto x:r.rgb){p.push_back(x&255);p.push_back((x>>8)&255);p.push_back((x>>16)&255);}
 return seal(p.data(),p.size());
}
std::string dep(const Result&r){return seal(r.depth.data(),r.depth.size()*sizeof(float));}
void expectSame(const Result&a,const Result&b){assert(a.rgb==b.rgb&&a.depth==b.depth&&a.tris==b.tris);}
using PPtr=std::shared_ptr<const Payload>;
std::vector<PPtr> group(const Variant&v,size_t model,const std::vector<Bound>&p,const std::string&stop,const std::string&rev="04a"){
 std::vector<PPtr> out(v.slots,select(p,stop,"portrait",rev));
 assert(v.slots>0);
 if(model<4)out[0]=select(p,stop,"wide",rev);
 return out;
}
void warm(Frame&f,const std::string&id,unsigned base,const std::vector<PPtr>&p,double de=0,double dh=0){
 for(unsigned i=0;i<p.size();i++){
  auto name=id+"/slot-"+std::to_string(i);
  assert(f.municipalSlots.slot[base+i].update(true,name,p[i],p[i]->e+de,p[i]->n,dh));
 }
}
int main(int argc,char**argv){
 assert(argc==6||argc==7);
 assert(sizeof(U)==4);
 auto vv=loadGeometry(argv[1]);
 auto oldp=loadPanels(argv[2]),newp=loadPanels(argv[3]);
 // The same external geometry slot ordering used in Wave04.
 const std::array<std::string,4> ids={"490003314R","490012462N","490014373LC","4900001127H"};
 auto park=std::make_unique<Park>();auto fp=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});auto& f=*fp;
 assert(f.texmatBank.enabled());f.resolution(1);f.focus=750;f.fogRamp=0;
 f.eye={.2f,1.85f,-5.f};f.forward=V{-.2f,-.05f,5.f}.normal();f.right=V{f.forward.z,0,-f.forward.x}.normal();f.up=cross(f.forward,f.right).normal();
 const std::string output=argv[5];bool write=argc==7&&std::string(argv[6])=="proof";assert(argc==6||write);
 if(write)std::filesystem::create_directories(output);
 std::map<std::string,std::string> expected;{
   std::ifstream in(argv[4]);std::string hash,fn;while(in>>hash>>fn)expected.emplace(fn,hash);
 }
 assert(expected.size()>=25);
 size_t sourceChanges=0,oldChanges=0,proofScreens=0;
 for(size_t j=0;j<vv.size();++j){
  auto&v=vv[j];const auto& s=ids[j%ids.size()];std::string name="fixture-"+std::to_string(j);
  auto old=group(v,j,oldp,s),fresh=group(v,j,newp,s);
  auto& slots=f.municipalSlots;slots=municipal4::Slots{};
  setupLight(f,v);
  auto baseline=draw(f,v,false,true,true),unbound=draw(f,v,true,true,true);
  expectSame(baseline,unbound);
  assert(slots.admitGroup(name,0,old,0));warm(f,name,0,old);
  auto oldshow=draw(f,v,true,true,true);
  std::string k="variant-"+std::to_string(j);
  assert(pix(baseline,f)==expected.at(k+"-off.ppm"));
  assert(pix(oldshow,f)==expected.at(k+"-on.ppm"));
  assert(dep(baseline)==expected.at(k+"-on.depth")&&dep(oldshow)==dep(baseline));
  assert(slots.admitGroup(name,0,fresh,0));
  for(size_t i=0;i<fresh.size();i++){
   auto o=name+"/slot-"+std::to_string(i);auto& x=slots.slot[i];auto& p=fresh[i];
   assert(!x.update(true,o,old[i],p->e,p->n,0));  // stale source/window revision
   assert(!x.update(true,"wrong/slot-"+std::to_string(i),p,p->e,p->n,0));
   assert(!x.update(true,o,p,p->e+24,p->n,1));
   assert(x.update(true,o,p,p->e+24,p->n,0));
   assert(x.update(true,o,p,p->e+32,p->n,0));
   assert(!x.update(true,o,p,p->e+32,p->n,1));
  }
  expectSame(draw(f,v,true,true,true),baseline);
  warm(f,name,0,fresh);
  auto shown=draw(f,v,true,true,true),again=draw(f,v,true,true,true);
  expectSame(shown,again);assert(shown.tris==baseline.tris);
  auto changed=difference(shown,baseline),oldDiff=difference(shown,oldshow);
  assert(changed>100&&oldDiff>100);
  Variant empty;auto back=draw(f,empty,false,false,true);
  for(size_t i=0;i<shown.rgb.size();i++)if(shown.rgb[i]!=baseline.rgb[i])assert(shown.depth[i]>back.depth[i]);
  auto occ=draw(f,v,true,true,true,true),occ0=draw(f,v,false,true,true,true);
  size_t occult=0;assert(occ.depth==occ0.depth);
  for(size_t i=0;i<occ.depth.size();i++)if(occ0.depth[i]>baseline.depth[i]){++occult;assert(occ.rgb[i]==occ0.rgb[i]);}
  const auto visible=difference(occ,occ0);
  if(j<4)assert(visible<changed&&occult>0);else assert(visible<=changed);
  for(unsigned i=0;i<fresh.size();i++){
   auto p=fresh[i];assert(!slots.slot[i].update(false,name+"/slot-"+std::to_string(i),p,p->e,p->n,0));
  }
  expectSame(draw(f,v,true,true,true),baseline);
  warm(f,name,0,fresh);
  auto physical=draw(f,v,true,true,true,false,nullptr,true),physical0=draw(f,v,false,true,true,false,nullptr,true);
  assert(physical.texSamples>0&&physical.texSamples==physical0.texSamples&&physical.tris==physical0.tris);
  auto nativeMatDiff=difference(physical,physical0);assert(nativeMatDiff>100);
  if(j==0){
   auto revised=group(v,j,newp,s,"04b");assert(revised.size()==2);
   assert(fresh[0]->revision!=revised[0]->revision&&fresh[1]->revision!=revised[1]->revision);
   assert(!slots.admitGroup(name,0,{revised[0],fresh[1]},0));
   assert(slots.slot[0].active==fresh[0]&&slots.slot[1].active==fresh[1]);
   assert(slots.admitGroup(name,0,revised,0));
   assert(!slots.slot[0].update(true,name+"/slot-0",fresh[0],fresh[0]->e,fresh[0]->n,0));
   auto altered=std::make_shared<Payload>(*revised[0]);altered->pixels[0]^=7;
   assert(!slots.slot[0].update(true,name+"/slot-0",altered,altered->e,altered->n,0));
   warm(f,name,0,revised);
   auto newday=draw(f,v,true,true,true,false,nullptr,true);
   const auto dateChanged=difference(newday,physical);assert(dateChanged>100);
   assert(slots.admitGroup(name,0,fresh,0));warm(f,name,0,fresh);
   auto h=select(newp,ids[1],"portrait");
   assert(slots.admitGroup("next-point",8,{h},0));warm(f,"next-point",8,{h});
   assert(!slots.admitGroup("collision",8,{fresh[1]},0));
   auto two=draw(f,v,true,true,false,false,&vv[4],true);
   assert(!slots.slot[8].update(true,name+"/slot-0",h,h->e,h->n,0));
   auto one=draw(f,v,true,true,false,false,&vv[4],true);
   size_t isolation=difference(two,one);assert(isolation>100&&slots.slot[0].active==fresh[0]);
   printf("new_service_query_changed=%zu second_owner_only=%zu altered_content_stale_query_mixed_revision_owner_conflict_rejected=yes\n",dateChanged,isolation);
   if(write){ppm(newday,f,(output+"/A-NewYear.ppm").c_str());proofScreens++;}
   // Actual source-defined wide face, actual same renderer, a near review
   // camera to inspect readable letterforms without substituting source SVG.
   V centre{};unsigned cnt=0;
   for(const auto&r:v.faces)if(r.flag==1&&r.slot==0)for(int a=0;a<3;++a){centre=centre+xyz(r,a);++cnt;}
   assert(cnt>0);centre=centre*(1.f/cnt);
   auto eye=f.eye,fw=f.forward,rt=f.right,up=f.up;auto focus=f.focus;
   f.eye=centre+V{0,.005f,-1.10f};f.forward=(centre-f.eye).normal();
   f.right=V{f.forward.z,0,-f.forward.x}.normal();f.up=cross(f.forward,f.right).normal();f.focus=950.f;
   auto close=draw(f,v,true,true,true,false,nullptr,true),closeoff=draw(f,v,false,true,true,false,nullptr,true);
   auto closeDiff=difference(close,closeoff);assert(closeDiff>100000);
   printf("actual_near_source_panel_changed=%zu closeup_sha256=%s closeup_depth_sha256=%s\n",closeDiff,pix(close,f).c_str(),dep(close).c_str());
   if(write){ppm(close,f,(output+"/A-native-closeup.ppm").c_str());proofScreens++;}
   f.eye=eye;f.forward=fw;f.right=rt;f.up=up;f.focus=focus;
  }
  if(write&&j<4){
   ppm(physical,f,(output+"/"+k+"-dated.ppm").c_str());proofScreens++;
   if(j==0){ppm(physical0,f,(output+"/A-off.ppm").c_str());proofScreens++;}
  }
  auto sha=pix(physical,f),depth=dep(physical);
  printf("variant=%zu stop=%s source_faces=%zu slots=%u dated_changed=%zu old_to_dated_changed=%zu texmat_panel_changed=%zu texmat_samples=%llu occluded=%zu visible=%zu rendered_sha256=%s depth_sha256=%s exact_wave04_legacy_and_optout=yes\n",
     j,s.c_str(),v.faces.size(),v.slots,changed,oldDiff,nativeMatDiff,(unsigned long long)physical.texSamples,occult,visible,sha.c_str(),depth.c_str());
  sourceChanges+=changed;oldChanges+=oldDiff;
  fflush(stdout);
 }
 printf("dated_panel_changed_total=%zu old_to_dated_total=%zu source_shelter_variants=5 physical_placement=no\n",sourceChanges,oldChanges);
}
