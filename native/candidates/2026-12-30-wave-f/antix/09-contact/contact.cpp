// Antix 0.9 active-route lease and grounded pressure plate.
// Original 0.8 entry point and all of its native controllers remain callable.
#include "broker-retina-entry.hpp"
struct Witness {
 int n[2]{},near[2]{},cells[2]{};double shares[2]{},total=0;bool loaded[2]{};
};
struct Plate{
 const double cx,cz,halfX=.42,halfZ=.21;
 int run=0,latched=-1;bool armed;double threshold;
 explicit Plate(double x,bool a,double f):cx(x),cz(2.25),armed(a),threshold(f){}
 Witness sample(const BalanceWalker&w) const {
  Witness c;auto &p=w.physical();assert(p.valid);
  for(int k=0;k<2;k++){
   const auto &shoe=teef_human::emittedShoe[k];assert(!shoe.empty());
   c.loaded[k]=p.planted[k]&&p.soleLoad[k]>0;
   for(auto v:shoe){const double h=v.y; // this fixture's floor is y=0
    if(h<-.005 || h>.004)continue;
    ++c.near[k];if(std::abs(v.x-cx)<=halfX&&std::abs(v.z-cz)<=halfZ)++c.n[k];
   }
   // Integrate the unchanged controller's material-aware sampled sole forces
   // over the switch footprint, independent of actual nearby source shoe vertices.
   for(const auto&cell:teef_human::groundAudit.cells[k])
    if(c.loaded[k] && cell.vertical>1e-8 && cell.gap>=-.005 && cell.gap<=.012 &&
       std::abs(cell.world.x-cx)<=halfX && std::abs(cell.world.z-cz)<=halfZ){c.shares[k]+=cell.vertical;++c.cells[k];}
   assert(c.shares[k]>=0&&c.shares[k]<=p.soleLoad[k]+1e-8);c.total+=c.shares[k];
  }
  return c;
 }
 bool advance(const Witness&c,int t){
  run=((c.shares[0]>=threshold && c.n[0]>=3)||(c.shares[1]>=threshold && c.n[1]>=3))?run+1:0;
  if(armed&&latched<0&&run>=3){latched=t;return true;}return false;
 }
 std::shared_ptr<const mr::Mesh> surface()const{
  MeshBuild m(71000);double x=cx,X=halfX,z=cz,Z=halfZ,y=.0001;
  m.quad({x-X,y,z-Z},{x-X,y,z+Z},{x+X,y,z+Z},{x+X,y,z-Z},850001,{198,151,56});return m.freeze();
 }
};
struct Bay09 {
 AgentBay a;Plate plate;
 const int cfg;bool watched=false,superseded=false,expired=false;
 int firstCommit=-1,revision=-1;bool seenDetour=false;
 void still(int t,Optics&opt,const std::string&name){
  const Board&b=plate.latched>=0&&cfg!=4?a.shut:a.open;
  mr::Snapshot snap(t+1,{{b.mesh,{}},{makeWorld(a.live),{}},{plate.surface(),{}}});
  auto pose=a.w.pose();auto pic=opt.render(snap,rt::Eye({4.7,5.5,-1.4},{-4.75,-4.7,5.88}),&pose);
  jpg(pic,"still-"+name+"-"+std::to_string(t)+".jpg");
 }
 explicit Bay09(unsigned id,int c):a(id,0),plate(c==1?1.65:0,c!=0,c==6?800.:90.),cfg(c){}
 void watch(int t,Frame&fr,Optics&opt,std::ostream&orig,std::ostream&ev,std::ostream&watch,bool media){
  if(a.done)return;
  if(firstCommit<0){
   a.sense(t,fr,opt,orig,ev,false);
   if(a.commit>=0)firstCommit=t;
   return;
  }
  // Periodic attention in the approach zone. No access to plate state, hidden
  // labels or world events is needed to decide WHEN to sample or cancel.
  if(superseded||a.w.sample().state.root.z>2.57||(t-firstCommit)%10)return;
  auto pose=a.w.pose();fr.eye=pose.root+V{0,1,2};teef_human::contactAuditOnly=true;teef_human::draw(fr,pose,a.who,true);
  auto e=eyeFrom(teef_human::resolvedNativePose);
  // World-side transducer. The latch is read ONLY while building optics/scene,
  // never to grant/revoke a route directly.
  bool actuated=plate.latched>=0;
  bool occluded=actuated&&(cfg==3||cfg==4),metadata=!(actuated&&cfg==5);
  const Board&b=actuated&&cfg!=4?a.shut:a.open;
  mr::Snapshot snap(uint64_t(t+1),{{b.mesh,{}},{a.shade,occluded?rv3{}:rv3{2.6,0,0}},{makeWorld(a.live),{}},{plate.surface(),{}}});
  lit::View agent(e,snap.generation(),1280,720,930,640,360);
  auto p=opt.observe(snap,e,b,t,agent,metadata);
  auto player=opt.render(snap,rt::Eye({2.55,2.35,-.25},{-2.45,-1.0,3.55}),&pose);
  auto bytes=lit::encode(p);std::string stem="watch-"+std::to_string(a.id)+"-"+std::to_string(t);
  std::ofstream bin(stem+".rlt",std::ios::binary);bin.write((char*)bytes.data(),bytes.size());
  antix_observed::Envelope env{a.id,uint32_t(t),snap.generation(),bytes};
  const auto o=a.gate.accept(env,t,snap.generation());
  bool stale=false;try{a.gate.accept(env,t,snap.generation());}catch(const std::invalid_argument&){stale=true;}assert(stale);
  watch<<t<<','<<a.id<<','<<outcomeName(o)<<','<<lit::observedWord(p)<<','<<int(metadata)<<','<<actuated<<','<<occluded<<','<<Optics::hash(agent)<<','<<Optics::hash(player)<<'\n';
  if(media&&a.id==1&&((t==firstCommit+10)||(!watched&&o!=Outcome::Success))){
   jpg(player,stem+"-player.jpg");jpg(agent,stem+"-agent.jpg");}
  // Decision boundary: observation-only inputs. The geometry contract for each
  // signed passage is pre-authored, as in 0.8; the live scene is not copied.
  if(o==Outcome::Success)return;
  watched=superseded=true;revision=t;
  ev<<t<<','<<a.id<<",revoke_active,"<<a.generation<<','<<a.branch<<','<<admissionKey(a.w)<<','<<sceneKey(a.observed)<<",-1\n";
  a.route.reset();a.actual.reset();a.chosenStates.clear();a.branch=-1;a.commit=-1;a.known=o;
  if(o==Outcome::Pending){++a.generation;a.guard=expired=true;return;}
  a.observed=scenario(o);a.beginRecovery(t,ev);
 }
 void advance(int t,Frame&f,std::ostream&ev,TickFile&tr,int g,std::ostream&ct,TickFile&raw){
  if(a.done)return;a.step(t,f,ev,tr,g); // leaves accepted emittedShoe for this body
  auto c=plate.sample(a.w);bool change=plate.advance(c,t);
  // Independent geometric verifier can integrate the original raw contact
  // cells and re-count the emitted shoe vertices without planner access.
  if(a.id==1&&t>=167&&t<181){
   std::ostringstream out;out<<std::setprecision(17);
   for(int k=0;k<2;k++){
    for(auto v:teef_human::emittedShoe[k])out<<t<<','<<k<<",v,"<<v.x<<','<<v.y<<','<<v.z<<",0,0\n";
    for(const auto&z:teef_human::groundAudit.cells[k])out<<t<<','<<k<<",c,"<<z.world.x<<','<<z.world.y<<','<<z.world.z<<','<<z.gap<<','<<z.vertical<<'\n';
   }raw.line(out.str());
  }
  if(change){a.live=scenario(Outcome::Failure);a.event(ev,t,"pressure_latch");}
  if(t<330){auto&p=a.w.physical();
   ct<<t<<','<<a.id<<','<<c.n[0]<<','<<c.near[0]<<','<<p.planted[0]<<','<<p.soleLoad[0]<<','<<c.n[1]<<','<<c.near[1]<<','<<p.planted[1]<<','<<p.soleLoad[1]<<','<<c.total<<','<<c.shares[0]<<','<<c.shares[1]<<','<<c.cells[0]<<','<<c.cells[1]<<','<<plate.run<<','<<plate.latched<<'\n';}
 }
};
int main(int ac,char**av){
 if(ac>1&&std::string(av[1])=="--legacy-08")return legacy08(ac-1,av+1);
 int cfg=ac>1?std::stoi(av[1]):2;bool rev=ac>2&&std::stoi(av[2]),media=ac>3&&std::stoi(av[3]);assert(cfg>=0&&cfg<=6&&teef_human::load());
 Bay09 primary(1,cfg),reference(3,0);std::array<Bay09*,2> bays{&primary,&reference};
 auto workers=std::vector<antix::Worker>{{1,2},{3,1}};if(rev)std::reverse(workers.begin(),workers.end());antix::Broker broker(workers,48,36);
 auto park=std::make_unique<Park>();auto fr=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});Optics opt;
 TickFile tr("ticks.csv.gz");tr.line("tick,id,x,z,speed,pose_hash,before_key,after_key,granted,generation,branch,held,forecast_hash,match,hold_forecast_key,hold_match,due,recovery_slots,mesh_gap\n");
 TickFile raw("support.csv.gz");raw.line("tick,side,kind,x,y,z,gap,force\n");
 std::ofstream ct("contact.csv"),ev("events.csv"),ob("initial.csv"),wa("watch.csv");ct<<std::setprecision(17)<<"tick,id,in0,near0,plant0,load0,in1,near1,plant1,load1,load,plate0,plate1,cells0,cells1,streak,latched\n";ev<<"tick,id,event,generation,value,state_key,scene_key,due\n";wa<<"tick,id,outcome,word,metadata,actuated,occluded,agent_rgb,player_rgb\n";
 for(int t=0;t<1700;t++){
  for(auto b:bays)b->watch(t,*fr,opt,ob,ev,wa,media);
  std::array<uint64_t,2> pre{admissionKey(primary.a.w),admissionKey(reference.a.w)};
  auto grants=broker.run([&](uint32_t id){return (id==1?primary:reference).a.work(t);});
  assert(grants.total<=48);for(int i=0;i<2;i++){assert(pre[i]==admissionKey(bays[i]->a.w)&&grants.assigned[i]<=36);bays[i]->advance(t,*fr,ev,tr,grants.assigned[i],ct,raw);}
  if(media&&primary.plate.latched>=0&&cfg==2){
   if(t==primary.plate.latched)primary.still(t,opt,"plate");
   if(primary.superseded&&t==primary.a.commit)primary.still(t,opt,"recommit");
   if(!primary.seenDetour&&primary.a.w.sample().state.root.x<-.95){primary.seenDetour=true;primary.still(t,opt,"detour");}
   if(t==primary.a.finish)primary.still(t,opt,"exit");
  }
  if(primary.a.done&&reference.a.done)break;
 }
 for(auto b:bays){auto&a=b->a;assert(a.done);std::cout<<"id="<<a.id<<" first="<<b->firstCommit<<" latch="<<b->plate.latched<<" revoke="<<b->revision<<" commit="<<a.commit<<" lane="<<a.branch<<" finish="<<a.finish<<" holds="<<a.hold<<" prefix="<<a.prefixExact<<" checked="<<a.checked<<" vertices="<<a.verts<<" recovery_slots="<<a.recoverySlots<<" gap="<<a.gapMin<<'\n';}
 std::cout<<"renders="<<opt.images<<" texmat_samples="<<opt.pixels<<" ray_triangles="<<opt.rayStats.tri<<'\n';
}
