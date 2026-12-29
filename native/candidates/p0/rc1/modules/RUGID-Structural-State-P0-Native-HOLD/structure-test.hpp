#pragma once
#include "structure.hpp"
#include <fstream>
#include <iostream>
#include <iomanip>
#include <chrono>
#include <string>
#include <set>
#include <zlib.h>
namespace teef_structure_test {
using namespace rugid::structure;
inline unsigned long long checks=0;
inline void req(bool ok,const char*why){++checks;if(!ok)throw std::runtime_error(why);}
inline Face3 face(V a,V b,V c){return {a,b,c,low3(a,low3(b,c)),high3(a,high3(b,c)),WALL};}
inline void room(Definition&d){
 // Non-geographic tabletop collision floor and benign lab boundary.
 d.staticFaces={face({-10,0,-10},{10,0,-10},{10,0,10}),face({-10,0,-10},{10,0,10},{-10,0,10})};
}
inline Definition fixture(){
 Definition f;room(f);
 f.nodes={{10,10001,0,{-1.0f,.26f,0},2,.22f,.5f,true},{20,10001,0,{1.0f,.26f,0},2,.22f,.5f,true},
 {30,10002,1,{0,1.7f,0},1.4f,.22f,1,false},{40,10003,2,{0,2.2f,0},.6f,.21f,1,false}};
 f.bonds={{110,30,10,1,1.3f,4},{120,30,20,1,6.5f,4},{130,40,30,1,30,1}};
 return f;
}
inline Definition pairFixture(){
 Definition f;room(f);
 f.nodes={{10,10001,0,{-1.2f,.3f,0},2,.15f,.5f,true},{20,10001,0,{1.2f,.3f,0},2,.15f,.5f,true},
 {30,10002,1,{-.9f,3.f,0},1.4f,.22f,1,false},{40,10003,1,{.9f,3.f,0},.6f,.21f,1,false}};
 f.bonds={{110,30,10,1,2,50},{120,40,20,1,2,50}};
 return f;
}
struct Totals{uint64_t staticHits=0,pairHits=0,sweeps=0,toi=0,contacts=0,responses=0,iterations=0;double maxLoadResidual=0,maxSep=0,maxMomentum=0,maxEnergy=0;};
inline void collect(Totals&t,Stats x){
 t.staticHits+=x.staticHits;t.pairHits+=x.pairHits;t.sweeps+=x.sweeps;t.toi+=x.pairTOIs;
 t.contacts+=x.nativeContacts;t.responses+=x.nativePairImpulses;t.iterations+=x.iterations;
 t.maxLoadResidual=std::max(t.maxLoadResidual,x.loadResidual);t.maxSep=std::max(t.maxSep,x.maxSeparationError);t.maxMomentum=std::max(t.maxMomentum,x.pairMomentumResidual);t.maxEnergy=std::max(t.maxEnergy,x.pairEnergyIncrease);
 req(x.loadResidual<1e-8,"load transfer conservation");req(x.maxSeparationError<.001,"contact correction");req(x.pairEnergyIncrease<=.0001,"pair energy not injected");req(x.pairMomentumResidual<.0001,"pair momentum conserved");
}
inline unsigned bits(uint64_t n){return __builtin_popcountll(n);}
inline void stateInvariant(World&w,const Stats&st){
 auto&s=w.state();double total=0,mass=0;uint64_t used=0;for(auto n:w.definition().nodes)total+=n.massKg;
 for(auto g:s.islands){req(!(used&g.mask),"duplicate island membership");used|=g.mask;req(g.id>0,"stable island id");req(finite(g.offset)&&finite(g.velocity),"finite fragment state");
  for(unsigned i=0;i<w.definition().nodes.size();i++)if(g.mask&bit(i))mass+=w.definition().nodes[i].massKg;
 }
 req(st.rooted+st.detached==w.definition().nodes.size(),"complete state coverage");req(st.detached==bits(used),"fragment identity coverage");
 req(std::abs(st.massKg-total)<1e-6&&std::abs(st.detachedMassKg-mass)<1e-6,"mass retention");
 for(float d:s.damage)req(std::isfinite(d)&&d>=0&&d<=1,"damage finite");
}
inline void save(const std::string&p,const std::vector<uint8_t>&b){std::ofstream f(p,std::ios::binary|std::ios::trunc);f.write((const char*)b.data(),b.size());req(bool(f),"file write");}
inline std::vector<uint8_t>load(const std::string&p){std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),std::istreambuf_iterator<char>()};}
inline int qualification(){
 checks=0;Totals t;World w(fixture());Stats st;std::vector<float> loadScore(4,0);
 const auto initial=w.snapshot();req(initial.size()==32,"zero delta wire");
 // Distinct synthetic material layer roles affect interface state; all
 // geometry and authored bond values held equal in this isolated unit test.
 auto rigidDef=fixture();rigidDef.nodes[2].role=10001;
 auto compliantDef=fixture();compliantDef.nodes[2].role=10002;
 World rigid(rigidDef),compliant(compliantDef);Stats aStats,bStats;std::vector<float> layerLoad(4,0);layerLoad[3]=3;
 req(rigid.tick(layerLoad,aStats)&&compliant.tick(layerLoad,bStats),"role interface controls");
 req(rigid.state().damage[0]>compliant.state().damage[0]&&std::abs(compliant.state().damage[0]/rigid.state().damage[0]-.9f)<1e-6,"role-specific interface state");
 req(std::abs(aStats.transfer[0]-bStats.transfer[0])<1e-10&&std::abs(aStats.massKg-bStats.massKg)<1e-10,"role does not invent mass/load");
 for(int i=0;i<120;i++){req(w.tick(loadScore,st),"baseline tick");collect(t,st);stateInvariant(w,st);req(st.broken==0&&st.rooted==4,"initial connected");req(std::abs(st.transfer[0]-1)<1e-9&&std::abs(st.transfer[1]-1)<1e-9,"equal transfer");}
 std::cout<<"initial_score="<<st.rootedOwnLoad<<" anchor_reaction="<<st.anchorReaction<<" symmetric_bonds="<<st.transfer[0]<<","<<st.transfer[1]<<"\n";
 loadScore[3]=3;uint64_t first=0,second=0;
 for(int i=0;i<120;i++){
   auto before=w.state().damage;req(w.tick(loadScore,st),"alternate support tick");collect(t,st);stateInvariant(w,st);
   for(unsigned j=0;j<before.size();j++)req(w.state().damage[j]>=before[j],"damage monotone");
   if(st.broken&&!first)first=w.state().tick;if(st.broken){req(st.broken==1&&st.rooted==4,"redundant support retained");req(std::abs(st.transfer[1]-5)<1e-8,"full load transferred");}
 }req(first>0,"first authored bond yielded");
 std::cout<<"first_fixture_yield_tick="<<first<<" surviving_score="<<st.transfer[1]<<" rooted="<<st.rooted<<"\n";
 loadScore[3]=9;
 std::vector<uint8_t> mid; uint64_t releaseCount=0;
 for(int i=0;i<480;i++){
   auto before=w.state().damage;req(w.tick(loadScore,st),"release/settle tick");collect(t,st);stateInvariant(w,st);
   for(unsigned j=0;j<before.size();j++)req(w.state().damage[j]>=before[j],"monotonic failure");
   if(st.detached&&!second){second=w.state().tick;mid=w.snapshot();releaseCount++;}
   if(st.detached){req(st.detached==2&&w.state().islands.size()==1,"connected group preserved");req(w.state().damage[2]<1,"internal bond retained");req(std::abs((w.position(30)-w.position(40)).length()-.5f)<2.e-6,"rigid relative position retained");}
 }
 req(second>first&&releaseCount==1,"one release group");req(t.staticHits>0&&t.contacts==t.staticHits,"actual native static response each hit");
 req(w.position(30).y>=.22f-.001,"no floor tunnelling");req(std::abs(w.state().islands[0].velocity.y)<.05,"settled contact");
 auto end=w.snapshot();save("fictional-mid.rsg",mid);save("fictional-end.rsg",end);req(load("fictional-end.rsg")==end,"actual file read exact");
 World resumed(fixture());req(resumed.restore(load("fictional-mid.rsg")),"restore mid");Stats sr;
 while(resumed.state().tick<w.state().tick)req(resumed.tick(loadScore,sr),"resume tick");
 req(resumed.snapshot()==end,"resume exact wire");req(resumed.restore(end)&&resumed.snapshot()==end,"end byte exact");
 std::cout<<"group_release_tick="<<second<<" island_id="<<w.state().islands[0].id<<" members="<<bits(w.state().islands[0].mask)<<" mass="<<st.detachedMassKg<<" y="<<w.position(30).y<<" wire_bytes="<<end.size()<<"\n";
 auto bad=end;bad[7]^=1;req(!resumed.restore(bad)&&resumed.snapshot()==end,"corruption transactional");bad=end;bad.pop_back();req(!resumed.restore(bad)&&resumed.snapshot()==end,"truncated transactional");
 auto other=fixture();other.nodes[2].radius+=.01f;World changed(other);req(!changed.restore(end),"fixture binding");
 auto ext=loadScore;ext[0]=std::numeric_limits<float>::quiet_NaN();req(!w.tick(ext,st)&&w.snapshot()==end,"invalid input transactional");
 // Authoring-order independence and graph admission rejection.
 auto reverse=fixture();std::reverse(reverse.nodes.begin(),reverse.nodes.end());std::reverse(reverse.bonds.begin(),reverse.bonds.end());World reordered(reverse);req(reordered.restore(end)&&reordered.snapshot()==end,"canonical author ordering");
 auto rejected=[&](Definition b){try{World v(std::move(b));return false;}catch(std::invalid_argument&){return true;}};
 auto x=fixture();x.nodes[2].massKg=0;req(rejected(x),"no mass substitution");x=fixture();x.nodes[2].role=31;req(rejected(x),"no optical role as physical role");x=fixture();x.bonds[0].parent=40;req(rejected(x),"cycle/invalid level");x=fixture();x.bonds.resize(1);req(rejected(x),"unsupported initial node");
 // Independent fictional pair test: two released pieces experience explicit
 // bounded test impulses, then native continuous collision and settling.
 World pair(pairFixture());std::vector<float> scores(4,0);scores[2]=scores[3]=6;
 Totals pt;Stats ps;for(int i=0;i<8;i++){req(pair.tick(scores,ps),"pair release");collect(pt,ps);}
 req(pair.state().islands.size()==2,"separate fragments");req(pair.impulse(30,{3.5f,0,0})&&pair.impulse(40,{-1.5f,0,0}),"fictional test movement");
 auto pairedStart=pair.snapshot();
 for(int i=0;i<360;i++){req(pair.tick(scores,ps),"pair native motion");collect(pt,ps);stateInvariant(pair,ps);}
 req(pt.pairHits>0&&pt.pairHits==pt.responses,"actual pair CCD/response");req(pt.staticHits>0&&pt.staticHits==pt.contacts,"actual pair static floor");
 req(pair.position(30).y>=.219f&&pair.position(40).y>=.209f,"fragment floor bounds");
 World pairedReplay(pairFixture());req(pairedReplay.restore(pairedStart),"pair restore");for(int i=0;i<360;i++)req(pairedReplay.tick(scores,sr),"pair replay");
 req(pairedReplay.snapshot()==pair.snapshot(),"paired replay exact");save("fictional-pair-end.rsg",pair.snapshot());
 std::cout<<std::setprecision(10)<<"static_hits="<<t.staticHits+pt.staticHits<<" native_static_contacts="<<t.contacts+pt.contacts<<" pair_hits="<<pt.pairHits<<" native_pair_impulses="<<pt.responses<<" mesh_sweeps="<<t.sweeps+pt.sweeps<<" pair_TOI_calls="<<pt.toi<<" max_load_residual="<<std::max(t.maxLoadResidual,pt.maxLoadResidual)<<" max_overlap_m="<<std::max(t.maxSep,pt.maxSep)<<" max_pair_momentum_residual="<<pt.maxMomentum<<" max_pair_energy_increase="<<pt.maxEnergy<<"\n";
 std::cout<<"PASS assertions="<<checks<<" graph_ticks=720 pair_ticks=368 repeat_ticks="<<(720-second)+360<<"\n";
 return 0;
}
// Aggregate-only independent parse of exact historical optical geometry.
// No support inference, location, mass, load, ranking or per-asset outputs.
template<class T>inline T consume(const std::vector<uint8_t>&b,size_t&off){if(off>b.size()||sizeof(T)>b.size()-off)throw std::runtime_error("truncated BLM");T out;memcpy(&out,b.data()+off,sizeof(T));off+=sizeof(T);return out;}
inline int historicalAudit(const char*root){
 if(!root)return 64;unsigned models=0,tris=0,rejected=0,affected=0,valid=0;std::set<uint32_t> ids;
 const char*names[]={"district-fly.blm","district-south.blm","district-route-stations.blm"};
 for(auto name:names){
   std::string path=std::string(root)+"/"+name;std::ifstream in(path,std::ios::binary);std::vector<uint8_t>b{std::istreambuf_iterator<char>(in),{}};
   if(b.size()<16||memcmp(b.data(),"TEEFBL1\0",8))return 65;
   size_t off=8;uint32_t count=consume<uint32_t>(b,off),size=consume<uint32_t>(b,off);if(!count||count>192||size>12*1024*1024)return 66;
   std::vector<uint8_t>raw(size);uLongf n=size;if(uncompress(raw.data(),&n,b.data()+16,b.size()-16)!=Z_OK||n!=size)return 67;
   off=0;unsigned localTris=0,localRejected=0,localAffected=0;
   // Independent use of the exact engine CourseMesh insertion threshold.
   CourseMesh mesh;
   for(unsigned k=0;k<count;k++){
     uint32_t id=consume<uint32_t>(raw,off);if(!ids.insert(id).second)return 68;
     for(unsigned j=0;j<3;j++)if(!std::isfinite(consume<float>(raw,off)))return 69;
     uint32_t nv=consume<uint32_t>(raw,off),nf=consume<uint32_t>(raw,off);if(!nv||nv>65535||!nf||nf>20000)return 70;
     std::vector<V> vertices(nv);for(auto&v:vertices){float x=consume<float>(raw,off),z=consume<float>(raw,off),y=consume<float>(raw,off);v={x,y,-z};if(!finite(v))return 71;}
     unsigned bad=0;for(unsigned j=0;j<nf;j++){
       uint16_t a=consume<uint16_t>(raw,off),c=consume<uint16_t>(raw,off),d=consume<uint16_t>(raw,off);for(int p=0;p<4;p++)consume<uint8_t>(raw,off);if(a>=nv||c>=nv||d>=nv)return 72;
       // Avoid geographically placing triangles; native routine is used only
       // as a bounded local shape-admission witness on diagnostic geometry.
       V A=vertices[a],B=vertices[c],C=vertices[d];auto norm=cross(B-A,C-A);
       bool geometric=norm.dot(norm)>=1.e-11f;
       if(!geometric){++bad;size_t before=mesh.faces.size();mesh.triangle(A,B,C,WALL);if(mesh.faces.size()!=before)return 73;}
       else ++valid;
     }
     localTris+=nf;localRejected+=bad;localAffected+=bad>0;
   }
   if(off!=raw.size())return 74;models+=count;tris+=localTris;rejected+=localRejected;affected+=localAffected;
   std::cout<<"bank="<<name<<" records="<<count<<" source_triangles="<<localTris<<" native_reject="<<localRejected<<" affected="<<localAffected<<" physical_metadata=ABSENT\n";
 }
 std::cout<<"TOTAL records="<<models<<" triangles="<<tris<<" geometry_reject="<<rejected<<" geometry_accepted="<<valid<<" affected="<<affected<<" structural_metadata_qualified=0\n";
 return models==211&&tris==590913&&rejected==416&&affected==25&&valid+rejected==tris?0:75;
}
inline int dispatch(int argc,char**argv){
 try{std::string c=argc>=2?argv[1]:"";if(c=="--test-structure")return qualification();if(c=="--audit-structure-banks")return historicalAudit(argc==3?argv[2]:nullptr);}catch(const std::exception&e){fprintf(stderr,"STRUCTURE HOLD: %s\n",e.what());return 91;}
 return -1;
}
}
