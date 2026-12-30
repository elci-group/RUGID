#include "contingency-reference.cpp"
#include <literacy.hpp>
#include "observation-gate.hpp"
namespace lit=literacy;namespace mr=meshret;namespace rt=retina;
using rv3=rt::Vec;
constexpr uint32_t panelToken=800001,boardToken=800002;
constexpr double boardZ=4.05,boardY=1.88;
rv3 cv(V v){return {v.x,v.y,v.z};} V fv(rv3 p){return {float(p.x),float(p.y),float(p.z)};}
struct MeshBuild{
 std::vector<mr::Triangle> tris;uint32_t id;
 explicit MeshBuild(uint32_t first):id(first){}
 void quad(rv3 a,rv3 b,rv3 c,rv3 d,uint32_t surf,rt::Color color){
  auto append=[&](rv3 x,rv3 y,rv3 z){mr::Triangle t;t.a=x;t.b=y;t.c=z;t.primitive=++id;t.surface=surf;t.rgb=color;t.flag=0;t.uv={0,0,1,0,1,1};tris.push_back(t);};
  append(a,b,c);append(a,c,d);
 }
 void plane(double x,double y,double z,double w,double h,uint32_t surf,rt::Color col){
  quad({x-w/2,y-h/2,z},{x+w/2,y-h/2,z},{x+w/2,y+h/2,z},{x-w/2,y+h/2,z},surf,col);
 }
 void box(Box b,uint32_t surf){
  double x=b.x-b.hx,X=b.x+b.hx,z=b.z-b.hz,Z=b.z+b.hz,y=0,Y=b.h;
  rt::Color c{65,115,125};
  quad({x,y,z},{X,y,z},{X,Y,z},{x,Y,z},surf,c);quad({x,y,Z},{x,Y,Z},{X,Y,Z},{X,y,Z},surf,c);
  quad({x,y,z},{x,Y,z},{x,Y,Z},{x,y,Z},surf,c);quad({X,y,z},{X,y,Z},{X,Y,Z},{X,Y,z},surf,c);
  quad({x,Y,z},{X,Y,z},{X,Y,Z},{x,Y,Z},surf,c);quad({x,y,z},{x,y,Z},{X,y,Z},{X,y,z},surf,c);
 }
 auto freeze(){return std::make_shared<const mr::Mesh>(std::move(tris));}
};
const char*pattern(char c){
 switch(c){
 case 'O':return "01110""10001""10001""10001""10001""10001""01110";
 case 'P':return "11110""10001""10001""11110""10000""10000""10000";
 case 'E':return "11111""10000""10000""11110""10000""10000""11111";
 case 'N':return "10001""11001""10101""10001""10011""10001""10001";
 case 'S':return "01111""10000""10000""01110""00001""00001""11110";
 case 'H':return "10001""10001""10001""11111""10001""10001""10001";
 case 'U':return "10001""10001""10001""10001""10001""10001""01110";
 case 'T':return "11111""00100""00100""00100""00100""00100""00100";
 default:throw std::invalid_argument("unknown test sign");
 }
}
struct Board{
 std::shared_ptr<const mr::Mesh> mesh;
 lit::Sign m;
 explicit Board(std::string w){
  MeshBuild b(10000);lit::Rect field{boardToken,{0,boardY,boardZ},{1,0,0},{0,1,0},{0,0,-1},1.02,.57};
  b.plane(0,boardY,boardZ,field.width,field.height,boardToken,{238,241,235});m.field=field;
  for(int i=0;i<4;i++){
   lit::Rect r{boardToken,{(i-1.5)*.22,boardY,boardZ},{1,0,0},{0,1,0},{0,0,-1},.184,.315};
   uint32_t first=b.id+1;auto patt=pattern(w[i]);
   for(int y=0;y<7;y++)for(int x=0;x<5;x++)if(patt[y*5+x]=='1'){
    auto p=r.point((x+.5)/5.-.5,.5-(y+.5)/7.);b.plane(p.x,p.y,p.z-.0015,.9*r.width/5,.9*r.height/7,boardToken,{12,19,23});
   }
   m.regions.push_back({r,w[i],first,b.id});
  }
  mesh=b.freeze();m.owner=mesh;m.generation=1;m.validate();
 }
};
auto makeWorld(const World&w){
 MeshBuild m(30000);m.quad({-3,0,-1},{3,0,-1},{3,0,9},{-3,0,9},810000,{85,98,102});
 uint32_t id=810001;for(auto b:w.objects)m.box(b,id++);
 return m.freeze();
}
auto shadePanel(){MeshBuild b(20000);b.plane(0,1.82,2.84,1.28,1.02,panelToken,{80,104,124});return b.freeze();}
struct Optics{
 std::unique_ptr<Park> pk=std::make_unique<Park>();std::unique_ptr<Frame> fr=std::make_unique<Frame>(*pk,Frame::DistrictProbeTag{});
 uint64_t images=0,pixels=0;mr::Count rayStats{};
 Optics(){fr->resolution(1);fr->useLuminar=true;assert(fr->enableHumanTexmat(true));fr->focus=930;fr->cx=640;fr->cy=360;}
 lit::View render(const mr::Snapshot&s,rt::Eye e,const teef_char::BodyPose*body=nullptr){
  auto &f=*fr;f.eye=fv(e.p);f.forward=fv(e.f).normal();f.right=fv(e.r).normal();f.up=fv(e.u).normal();
  f.tris.clear();for(auto&b:f.bins)b.clear();f.image.assign(f.width*f.height,pack({53,66,74}));f.depth.assign(f.image.size(),0);f.texmatShaded.fill(0);for(auto&b:f.humanSamples)b.fill(0);for(auto&b:f.humanLayerReads)b.fill(0);f.brixtonMode=false;f.useCharacterShadows=false;f.fogRamp=0;f.wet=0;f.t=12;f.regionalLights={{V{2,4,1},7.f}};
  for(auto i:s.instances())for(auto t:i.mesh->triangles()){
   V c{float(t.rgb.r),float(t.rgb.g),float(t.rgb.b)};
   auto at=[&](rv3 p,int j){return Point{f.camera(fv(p+i.offset)),t.uv[j*2],t.uv[j*2+1],c};};
   f.tri(at(t.a,0),at(t.b,1),at(t.c,2),t.surface==810000?Frame::DIESEL_FIRST:Frame::SOLID);
  }
  if(body){teef_human::contactAuditOnly=false;teef_human::draw(f,*body,8,true);assert(teef_human::groundAudit.valid);teef_human::contactAuditOnly=true;}
  f.raster();++images;for(auto n:f.texmatShaded)pixels+=n;
  lit::View out(rt::Eye(cv(f.eye),cv(f.forward),cv(f.up)),s.generation(),f.width,f.height,f.focus,f.cx,f.cy);out.rgb=f.image;out.depth=f.depth;return out;
 }
 static void ppm(const lit::View&v,const std::string&path){std::ofstream o(path,std::ios::binary);o<<"P6\n"<<v.w<<' '<<v.h<<"\n255\n";for(auto a:v.rgb){const unsigned char rgb[3]={uint8_t(a),uint8_t(a>>8),uint8_t(a>>16)};o.write((const char*)rgb,3);}}
 static uint64_t hash(const lit::View&v){uint64_t h=14695981039346656037ull;for(auto x:v.rgb)h=mix(h,x);return h;}
 lit::Packet observe(const mr::Snapshot&s,rt::Eye e,const Board&b,int tick,lit::View&img,bool metadata=true){
  img=render(s,e);auto geo=mr::observe(s,img.eye,tick,s.generation(),1,&rayStats);auto parallel=mr::observe(s,img.eye,tick,s.generation(),4);assert(rt::canonical(geo)==rt::canonical(parallel));
  lit::Packet p;p.geometry=rt::canonical(geo);auto m=b.m;m.generation=s.generation();p.text=lit::readText(s,geo,img,metadata?&m:nullptr,rayStats);
  if(metadata&&lit::discovered(geo,boardToken)){auto f=lit::probe(s,img,m.field,5,5,rayStats);if(f.visible==25&&f.facing>=.5&&f.angleW>3&&f.angleH>3)p.visibleCompleteField=boardToken;}
  auto bytes=lit::encode(p);auto parsed=lit::decode(bytes);assert(lit::encode(parsed)==bytes);return parsed;
 }
};
rt::Eye eyeFrom(const teef_char::BodyPose&p){
 // Source rig's existing native skin-transformed head-point witness.
 V eye=teef_human::walkAudit.headPoint;
 auto hq=teef_human::Quat::spin(Y,p.headYaw).then(teef_human::Quat::spin(V{1,0,0},p.headPitch)).then(teef_human::Quat::spin(V{0,0,1},p.headRoll));
 V d=hq.apply({0,0,1}),u=hq.apply({0,1,0});
 auto world=[&](V v){return p.right*v.x+p.up*v.y+p.forward*v.z;};
 return rt::Eye(cv(eye),cv(world(d)),cv(world(u)));
}
#include "scheduler.hpp"
#include <sstream>
#include <zlib.h>
// An unmodified legacy pose fingerprint plus a stricter public accepted-state witness.
// No hashing of pointers, padding, or inaccessible controller internals.
uint64_t admissionKey(const BalanceWalker&w){
 uint64_t h=fingerprint(0,w);auto d=[&](double x){h=mix(h,bits(x));};auto n=[&](uint64_t x){h=mix(h,x);};auto v=[&](V p){d(p.x);d(p.y);d(p.z);};
 auto&p=w.physical();for(auto x:p.points)v(x);for(auto a:{p.flex,p.soleLoad,p.soleCop,p.soleGap,p.soleArea})for(auto x:a)d(x);
 v(p.root);v(p.velocity);for(auto x:{p.headRoll,p.headPitch,p.torsoRoll,p.torsoPitch,p.headYaw,p.bodyYaw})d(x);
 n(p.planted[0]);n(p.planted[1]);n(p.valid);auto &b=w.balancePhysical();n(b.valid);v(b.com);v(b.cop);v(b.root);for(auto x:{b.mass,b.height,b.ix,b.iz,b.payload,b.gripError})d(x);n(b.hull.size());for(auto p:b.hull){d(p.x);d(p.y);d(p.z);}
 auto &a=w.advice();n(a.known);n(a.detected);n(a.ready);for(auto x:{a.residual,a.reliability,a.observationTime,a.gain,a.headRoll,a.headPitch})d(x);
 auto &f=w.observations();n(f.target);n(f.swing);n(f.settling);n(f.safeSupport);for(auto x:{f.remaining,f.phase,f.headRoll,f.headPitch,f.torsoRoll,f.torsoPitch})d(x);
 auto sig=[&](auto s){n(s.known);d(s.confidence);d(s.age);d(s.value);d(s.velocity);};for(auto s:f.channels)sig(s);for(auto s:f.regions)sig(s);
 return h;
}
constexpr int recoveryLead=60,holdLimit=120;
struct TickFile{
 gzFile f;
 explicit TickFile(const char*name):f(gzopen(name,"wb9")){assert(f);}
 ~TickFile(){assert(gzclose(f)==Z_OK);}
 void line(std::string s){assert(s.size()<INT_MAX&&gzwrite(f,s.data(),s.size())==int(s.size()));}
};
void jpg(const lit::View&v,const std::string&path){
 // PPM bytes streamed to encoder; no large intermediate raw file.
 std::string cmd="ffmpeg -hide_banner -loglevel error -y -f image2pipe -vcodec ppm -i - -frames:v 1 -q:v 3 "+path;
 FILE*f=popen(cmd.c_str(),"w");assert(f);fprintf(f,"P6\n%d %d\n255\n",v.w,v.h);
 std::vector<unsigned char> row(v.w*3);for(int y=0;y<v.h;y++){for(int x=0;x<v.w;x++){auto a=v.rgb[y*v.w+x];row[3*x]=a;row[3*x+1]=a>>8;row[3*x+2]=a>>16;}assert(fwrite(row.data(),1,row.size(),f)==row.size());}assert(pclose(f)==0);
}
struct Recovery{
 int start,due,rr=0; uint64_t generation,startKey,targetKey=0,slots=0;
 World frozen;BalanceWalker future;
 std::vector<uint64_t> prefix;int prefixChecks=0,exactPrefix=0;
 std::array<std::unique_ptr<Branch>,4> jobs;
 std::array<antix::Ticket,4> tickets{};
 Outcome outcome;
 bool invalid=false;
 Recovery(int t,uint64_t g,Outcome o,const BalanceWalker&w,const World&seen)
 :start(t),due(t+recoveryLead),generation(g),startKey(admissionKey(w)),frozen(seen),future(w),outcome(o){}
 bool ready()const{int b=outcome==Outcome::Success?0:2;return jobs[b]&&jobs[b+1]&&tickets[b].ready&&tickets[b+1].ready;}
 bool advance(const World*&query,int t){
  if(t>=due||invalid||ready())return false;
  if(int(prefix.size())<recoveryLead){
   auto r=future.rejected;QueryScope scope(query,&frozen);future.step({P{}},stepDt);
   prefix.push_back(admissionKey(future));++slots;
   if(future.rejected!=r){invalid=true;return true;}
   if(int(prefix.size())==recoveryLead){
    targetKey=prefix.back();int b=outcome==Outcome::Success?0:2;
    for(int i=b;i<b+2;i++)jobs[i]=std::make_unique<Branch>(i,due,generation,future);
   }
   return true;
  }
  int base=outcome==Outcome::Success?0:2;
  int pick=-1;for(int i=0;i<2;i++){int k=base+(rr+i)%2;if(!tickets[k].ready){pick=k;rr=(k-base+1)%2;break;}}
  if(pick<0)return false;
  jobs[pick]->advance(query,t);++slots;
  if(jobs[pick]->ticket.ready)tickets[pick]=jobs[pick]->ticket;
  return true;
 }
};
struct AgentBay {
 const uint32_t id;const int mode;const unsigned who=8;
 World live,observed,approachWorld;const World*query;
 ri::Floor floor;std::function<float(V)>field;ri::GroundControl policy;
 BalanceWalker w,ahead;
 Board open,shut;
 antix_observed::Gate gate;
 std::shared_ptr<const mr::Mesh>shade;
 bool done=false,guard=false,revEvent=false;
 int predictedTrigger=-1,aheadTicks=0,rr=0,trigger=-1,commit=-1,finish=-1,hold=0,branch=-1,attempts=0,guardChecks=0,checked=0,exact=0,oldDenied=0;
 int recoveryCount=0,cancelled=0,timedOut=0,prefixChecked=0,prefixExact=0,grantGap=0,lastRecoveryGrant=-1,matchReject=0;
 uint64_t generation=1,worker=0,preSlots=0,recoverySlots=0,prefixSlots=0,branchSlots=0,canceledSlots=0,verts=0;
 double gapMin=1e3;
 Outcome known=Outcome::Pending;
 std::array<std::unique_ptr<Branch>,4> jobs;std::array<antix::Ticket,4> tickets{};
 std::unique_ptr<Recovery> recovery;
 std::vector<uint64_t> chosenStates;
 std::unique_ptr<CRoute>route;std::unique_ptr<Progress>actual;
 AgentBay(uint32_t i,int m):id(i),mode(m),live(scenario(Outcome::Pending)),observed(live),approachWorld(live),query(&live),
 floor([this](double x,double z){return query->floor(x,z);}),field([this](V p){return float(floor(p.x,p.z));}),policy(policyFor()),
 w(8,0,floor,policy,field),ahead(w),open("OPEN"),shut("SHUT"),gate(i),shade(shadePanel()){}
 ri::GroundControl policyFor(){ri::GroundControl p;p.expected=floor;return p;}
 bool realClosed(int t)const{
  if(mode==0)return id%2==0;
  return id==2||id==3||(mode==3&&id==1&&trigger>=0&&t>=trigger+45);
 }
 bool wordClosed(int t)const{return (id==3&&mode==1)?false:(id==3&&(mode==2||mode==4))?false:realClosed(t);}
 bool obscured(int t)const{return mode!=0&&(id==3||(id<=2&&t<trigger+30));}
 bool metadata()const{return mode==0||id!=4;}
 void event(std::ostream&o,int t,const char*e,uint64_t value=0,uint64_t state=0,uint64_t scene=0,int due=-1){
  o<<t<<','<<id<<','<<e<<','<<generation<<','<<value<<','<<state<<','<<scene<<','<<due<<'\n';
 }
 void cancelRecovery(int t,std::ostream&ev){
  if(!recovery)return;
  canceledSlots+=recovery->slots;++cancelled;
  event(ev,t,"cancel_recovery",recovery->slots,recovery->startKey,sceneKey(recovery->frozen),recovery->due);
  recovery.reset();lastRecoveryGrant=-1;
 }
 void beginRecovery(int t,std::ostream&ev){
  cancelRecovery(t,ev);++generation;++recoveryCount;
  // The prior ticket gate must fail for a late actual state/epoch, not just be ignored.
  assert(!antix::chooseContinuation(tickets,{known,generation, fingerprint(0,w),sceneKey(observed),t}));
  ++oldDenied;for(auto&j:jobs)j.reset();tickets={};
  recovery=std::make_unique<Recovery>(t,generation,known,w,observed);lastRecoveryGrant=t-1;
  event(ev,t,"recovery_start",uint64_t(known),recovery->startKey,sceneKey(observed),recovery->due);
 }
 void acceptChoice(int ix,const Branch&j,int t,std::ostream&ev){
  assert(ix==j.ticket.id&&j.ticket.ready&&j.ticket.feasible&&j.ticket.outcome==known);
  assert(j.ticket.triggerState==fingerprint(0,w)&&j.ticket.generation==generation&&j.ticket.triggerTick==t&&j.ticket.sceneKey==sceneKey(observed));
  branch=ix;commit=t;route=std::make_unique<CRoute>(j.initial);
  chosenStates=j.states;actual=std::make_unique<Progress>(w);
  event(ev,t,"commit",ix,admissionKey(w),sceneKey(observed),t);
 }
 void sense(int t,Frame&fr,Optics&optics,std::ostream&observations,std::ostream&ev,bool media){
  if(done)return;
  if(trigger<0&&w.sample().state.root.z>=triggerZ){
   trigger=t;live=scenario(realClosed(t)?Outcome::Failure:Outcome::Success);event(ev,t,"trigger");
  }
  // Changing actual geometry and authored sign are fixture events. No direct route knowledge transfer.
  if(mode==3&&id==1&&trigger>=0&&t==trigger+45){live=scenario(Outcome::Failure);revEvent=true;event(ev,t,"world_revision");}
  if(trigger<0||commit>=0||guard||(t-trigger)%15!=0)return;
  auto pose=w.pose();fr.eye=pose.root+V{0,1,2};teef_human::contactAuditOnly=true;teef_human::draw(fr,pose,who,true);
  auto e=eyeFrom(teef_human::resolvedNativePose);
  const Board&board=wordClosed(t)?shut:open;
  auto worldMesh=makeWorld(live);
  mr::Snapshot s(uint64_t(t+1),{{board.mesh,{}},{shade,obscured(t)?rv3{}:rv3{2.6,0,0}},{worldMesh,{}}});
  lit::View agent(e,s.generation(),1280,720,930,640,360);
  auto p=optics.observe(s,e,board,t,agent,metadata());auto bytes=lit::encode(p);uint64_t ph=14695981039346656037ull;for(auto q:bytes)ph=mix(ph,q);
  auto player=optics.render(s,rt::Eye({3.3,2.65,-.2},{-3.3,-.96,3.18}),&pose);
  antix_observed::Envelope env{id,uint32_t(t),s.generation(),bytes};
  auto invalid=[&](antix_observed::Envelope x){auto prev=gate;try{gate.accept(x,t,s.generation());assert(false);}catch(const std::invalid_argument&){assert(gate.lastTick==prev.lastTick&&gate.lastGeneration==prev.lastGeneration&&gate.has==prev.has);++guardChecks;}};
  auto bad=env;bad.agent=id%4+1;invalid(bad);bad=env;bad.sceneGeneration++;invalid(bad);bad=env;bad.tick--;invalid(bad);bad=env;bad.payload.pop_back();invalid(bad);bad=env;bad.payload[4]=0xff;bad.payload[5]=0xff;bad.payload[6]=0xff;bad.payload[7]=0xff;invalid(bad);
  auto o=gate.accept(env,t,s.generation());invalid(env);
  observations<<t<<','<<id<<','<<outcomeName(o)<<','<<lit::observedWord(p)<<','<<p.visibleCompleteField<<','<<p.text.size()<<','<<ph<<','<<Optics::hash(agent)<<','<<Optics::hash(player)<<','<<e.p.x<<','<<e.p.y<<','<<e.p.z<<','<<e.f.z<<'\n';
  std::string stem="a"+std::to_string(id)+"-t"+std::to_string(t);
  {std::ofstream packet(stem+".rlt",std::ios::binary);packet.write((char*)bytes.data(),bytes.size());}
  if(media&&((id==1&&(t==trigger||t==trigger+30||t==trigger+45))||(id==3&&t==trigger))){
   jpg(agent,stem+"-agent.jpg");jpg(player,stem+"-player.jpg");
  }
  ++attempts;
  if(o==Outcome::Pending){if(known!=Outcome::Pending){cancelRecovery(t,ev);++generation;known=Outcome::Pending;event(ev,t,"observation_lost");}return;}
  if(o==known)return;  // repeated unchanged observation does not invalidate scoped prediction
  bool first=known==Outcome::Pending;known=o;observed=scenario(o);
  event(ev,t,"accepted",uint64_t(o),admissionKey(w),sceneKey(observed),t);
  auto c=antix::chooseContinuation(tickets,{known,generation,fingerprint(0,w),sceneKey(observed),t});
  if(first&&c){acceptChoice(*c,*jobs[*c],t,ev);return;}
  beginRecovery(t,ev);
 }
 bool work(int t){
  if(done||commit>=0||guard)return false;
  const auto before=admissionKey(w);
  bool used=false;
  if(trigger<0){
   if(predictedTrigger<0){
    if(aheadTicks<500){
     {QueryScope q(query,&approachWorld);ahead.step({approachIntent},stepDt);}++aheadTicks;used=true;
     if(ahead.sample().state.root.z>=triggerZ){predictedTrigger=aheadTicks;for(int i=0;i<4;i++)jobs[i]=std::make_unique<Branch>(i,predictedTrigger,generation,ahead);}
    }
   }else{
    int pick=-1;for(int i=0;i<4;i++){int k=(rr+i)%4;if(!jobs[k]->ticket.ready){pick=k;rr=(k+1)%4;break;}}
    if(pick>=0){jobs[pick]->advance(query,t);used=true;if(jobs[pick]->ticket.ready)tickets[pick]=jobs[pick]->ticket;}
   }
   if(used)++preSlots;
  }else if(recovery){
   bool prefix=int(recovery->prefix.size())<recoveryLead;
   used=recovery->advance(query,t);
   if(used){++recoverySlots;if(prefix)++prefixSlots;else ++branchSlots;
    grantGap=std::max(grantGap,t-lastRecoveryGrant);lastRecoveryGrant=t;
   }
  }
  assert(before==admissionKey(w)&&query==&live);
  if(used)++worker;
  return used;
 }
 void admit(int t,std::ostream&ev){
  if(!recovery||t<recovery->due)return;
  assert(t==recovery->due);
  auto& r=*recovery;auto h=admissionKey(w);
  bool stateOK=r.generation==generation&&r.outcome==known&&r.start+recoveryLead==t&&r.targetKey&&r.targetKey==h&&
   r.prefixChecks==recoveryLead&&r.exactPrefix==recoveryLead&&!r.invalid&&sceneKey(r.frozen)==sceneKey(observed);
  auto choice=antix::chooseContinuation(r.tickets,{known,generation,fingerprint(0,w),sceneKey(observed),t});
  if(stateOK&&r.ready()&&choice){
   // Exercise strict re-admission rejection: a foreign generation, tick, scene or state
   // cannot select the newly completed continuation even though it is feasible.
   auto q=antix::ObservationGate{known,generation+1,fingerprint(0,w),sceneKey(observed),t};assert(!antix::chooseContinuation(r.tickets,q));++matchReject;
   q={known,generation,fingerprint(0,w),sceneKey(observed),t+1};assert(!antix::chooseContinuation(r.tickets,q));++matchReject;
   q={known,generation,fingerprint(0,w)^1,sceneKey(observed),t};assert(!antix::chooseContinuation(r.tickets,q));++matchReject;
   q={known,generation,fingerprint(0,w),sceneKey(observed)^1,t};assert(!antix::chooseContinuation(r.tickets,q));++matchReject;
   event(ev,t,"admission",r.slots,r.targetKey,sceneKey(r.frozen),r.due);acceptChoice(*choice,*r.jobs[*choice],t,ev);recovery.reset();
  }else{
   ++timedOut; if(!stateOK)event(ev,t,"deadline_guard_state",r.ready(),r.targetKey,sceneKey(observed),r.due);
   event(ev,t,"deadline_hold",r.slots,h,sceneKey(observed),r.due);
   recovery.reset();guard=true;
  }
 }
 void step(int t,Frame&fr,std::ostream&ev,TickFile&csv,int granted){
  if(done)return;
  admit(t,ev);
  bool end=false,held=trigger>=0&&commit<0;auto pre=admissionKey(w);
  if(trigger<0)w.step({approachIntent},stepDt);
  else if(route&&!guard)end=actual->advance(live,observed,*route,w);
  else {
   // Benign externally commanded movement interrupts a held prefix in the negative fixture.
   const bool disturbed=mode==4&&id==1&&t==trigger+89;
   if(disturbed)event(ev,t,"external_intent",1,pre,sceneKey(observed),t);
   w.step({disturbed?P{.15,0,0}:P{}},stepDt);++hold;
  }
  auto st=w.sample().state;uint64_t forecast=0,holdHash=0;bool same=false,holdSame=false;
  if(actual&&actual->ticks>0&&actual->ticks<=int(chosenStates.size())){forecast=chosenStates[actual->ticks-1];same=forecast==fingerprint(0,w);++checked;exact+=same;assert(same);}
  auto post=admissionKey(w);
  if(held&&recovery){
   int i=t-recovery->start;
   if(i>=0&&i<int(recovery->prefix.size())){holdHash=recovery->prefix[i];holdSame=holdHash==post;++prefixChecked;prefixExact+=holdSame;++recovery->prefixChecks;recovery->exactPrefix+=holdSame;
    if(!holdSame){recovery->invalid=true;event(ev,t,"prefix_mismatch",recovery->slots,post,sceneKey(observed),recovery->due);}}
  }
  auto pose=w.pose();fr.eye=pose.root+V{0,1,2};std::vector<V>pts;teef_human::contactAuditOnly=true;teef_human::taskSurfaceAudit=&pts;teef_human::draw(fr,pose,who,true);teef_human::taskSurfaceAudit=nullptr;
  assert(teef_human::groundAudit.valid);verts+=pts.size();
  double gap=1e3;for(auto b:live.objects){double minx=1e6,maxx=-1e6,minz=1e6,maxz=-1e6;for(auto v:pts){minx=std::min(minx,double(v.x));maxx=std::max(maxx,double(v.x));minz=std::min(minz,double(v.z));maxz=std::max(maxz,double(v.z));}gap=std::min(gap,std::hypot(std::max({0.,minx-b.x-b.hx,b.x-b.hx-maxx}),std::max({0.,minz-b.z-b.hz,b.z-b.hz-maxz})));}
  gapMin=std::min(gapMin,gap);assert(gap>0);
  std::ostringstream line;line<<std::setprecision(17)<<t<<','<<id<<','<<st.root.x<<','<<st.root.z<<','<<st.velocity.flat()<<','<<fingerprint(0,w)<<','<<pre<<','<<post<<','<<granted<<','<<generation<<','<<branch<<','<<held<<','<<forecast<<','<<same<<','<<holdHash<<','<<holdSame<<','<<(recovery?recovery->due:-1)<<','<<(recovery?recovery->slots:0)<<','<<gap<<'\n';csv.line(line.str());
  if(end||hold>=holdLimit){done=true;if(actual&&actual->feasible)finish=t;assert(checked==exact);}
 }
};
int legacy08(int ac,char**av){
 int mode=ac>1?atoi(av[1]):0;bool reversed=ac>2&&atoi(av[2]);bool media=ac>3&&atoi(av[3]);assert(mode>=0&&mode<=4);assert(teef_human::load());
 std::vector<std::unique_ptr<AgentBay>>agents;for(uint32_t id=1;id<=4;id++)agents.push_back(std::make_unique<AgentBay>(id,mode));
 std::vector<antix::Worker>workers={{1,2},{2,1},{3,1},{4,1}};if(reversed)std::reverse(workers.begin(),workers.end());
 uint32_t global=mode==2?16:108,per=mode==2?8:36;antix::Broker broker(workers,global,per);
 auto park=std::make_unique<Park>();auto fr=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});Optics optics;
 TickFile ticks("ticks.csv.gz");ticks.line("tick,id,x,z,speed,pose_hash,before_key,after_key,granted,generation,branch,held,forecast_hash,match,hold_forecast_key,hold_match,due,recovery_slots,mesh_gap\n");
 std::ofstream obs("observations.csv"),ev("events.csv"),budget("budget.csv");
 obs<<std::setprecision(17)<<"tick,id,outcome,word,complete,regions,packet_hash,agent_rgb,player_rgb,eyeX,eyeY,eyeZ,eyeFz\n";
 ev<<"tick,id,event,generation,value,state_key,scene_key,due\n";budget<<"tick,total,a1,a2,a3,a4\n";
 int maxWork=0,t=0;uint64_t total=0;
 for(;t<1800;t++){
  for(auto&ag:agents)ag->sense(t,*fr,optics,obs,ev,media);
  std::array<uint64_t,4>before;for(int i=0;i<4;i++)before[i]=admissionKey(agents[i]->w);
  auto r=broker.run([&](uint32_t id){return agents.at(id-1)->work(t);});
  assert(r.total<=global);for(int i=0;i<4;i++){assert(r.assigned[i]<=per&&before[i]==admissionKey(agents[i]->w));}
  maxWork=std::max(maxWork,int(r.total));total+=r.total;
  for(int i=0;i<4;i++)agents[i]->step(t,*fr,ev,ticks,r.assigned[i]);
  budget<<t<<','<<r.total;for(auto n:r.assigned)budget<<','<<n;budget<<'\n';
  if(std::all_of(agents.begin(),agents.end(),[](auto&a){return a->done;}))break;
 }
 std::cout<<"mode="<<mode<<" total_work="<<total<<" max_work="<<maxWork<<" ticks="<<t+1<<" images="<<optics.images<<" texmat_samples="<<optics.pixels<<" ray_triangle_tests="<<optics.rayStats.tri<<"\n";
 for(auto&ag:agents){auto&a=*ag;assert(a.done);assert(a.worker==a.preSlots+a.recoverySlots&&a.recoverySlots==a.prefixSlots+a.branchSlots);
  std::cout<<"id="<<a.id<<" trigger="<<a.trigger<<" known="<<int(a.known)<<" commit="<<a.commit<<" branch="<<a.branch<<" finish="<<a.finish<<" held="<<a.hold<<" work="<<a.worker<<" pre_work="<<a.preSlots<<" recovery_work="<<a.recoverySlots<<" prefix_work="<<a.prefixSlots<<" branch_work="<<a.branchSlots<<" cancelled_slots="<<a.canceledSlots<<" canceled="<<a.cancelled<<" recoveries="<<a.recoveryCount<<" timeouts="<<a.timedOut<<" old_denied="<<a.oldDenied<<" state_guard_rejects="<<a.matchReject<<" generation="<<a.generation<<" observations="<<a.attempts<<" packet_rejects="<<a.guardChecks<<" exact="<<a.exact<<" checked="<<a.checked<<" prefix_checked="<<a.prefixChecked<<" prefix_exact="<<a.prefixExact<<" recovery_grant_gap="<<a.grantGap<<" vertices="<<a.verts<<" mesh_gap="<<a.gapMin<<"\n";
 }
return 0;}
