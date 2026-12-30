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
int runRetina(int ac,char**av){
 int mode=ac>1?atoi(av[1]):0;bool media=ac>2;assert(mode>=0&&mode<=6);assert(teef_human::load());
 const bool blocked=mode==2||mode==3||mode==4||mode==5;const bool realClosed=mode!=0&&mode!=6;const bool wordClosed=mode==1||mode==3||mode==4;
 Board board(wordClosed?"SHUT":"OPEN");auto shade=shadePanel();World live=scenario(Outcome::Pending),observed=live,approachWorld=observed;const World*query=&live;
 ri::Floor floor=[&](double x,double z){return query->floor(x,z);};std::function<float(V)>field=[&](V p){return float(floor(p.x,p.z));};
 ri::GroundControl policy;policy.expected=floor;BalanceWalker w(8,0,floor,policy,field),ahead=w;
 std::array<std::unique_ptr<Branch>,4> jobs;std::array<antix::Ticket,4> tickets{};int aheadTicks=0,predictedTrigger=-1,rr=0,worker=0,tActual=-1,branch=-1,commit=-1,finish=-1,hold=0,exact=0,checked=0,known=0,attempts=0;
 uint64_t rev=1,verts=0;int freshWork=0,guardChecks=0;antix_observed::Gate gate(9);double minGap=1e3,minimumTransitionSpeed=1e3;bool guard=false;
 std::unique_ptr<CRoute> route;std::unique_ptr<Progress> actual;std::vector<uint64_t> chosenStates;
 Optics optics;auto park=std::make_unique<Park>();auto fr=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});
 std::ofstream tr("ticks.csv"),events("observations.csv");tr<<std::setprecision(17)<<"tick,x,z,speed,pose_hash,worker,ready,branch,held,forecast_hash,match,mesh_gap\n";events<<std::setprecision(17)<<"tick,outcome,word,complete,regions,packet_hash,agent_rgb,player_rgb,eyeX,eyeY,eyeZ,eyeFz\n";
 for(int t=0;t<1800;t++){
  auto before=fingerprint(0,w);int used=0;
  if(tActual<0){
   while(used<24&&predictedTrigger<0){QueryScope q(query,&approachWorld);ahead.step({approachIntent},stepDt);++aheadTicks;++used;if(ahead.sample().state.root.z>=triggerZ){predictedTrigger=aheadTicks;for(int i=0;i<4;i++)jobs[i]=std::make_unique<Branch>(i,predictedTrigger,rev,ahead);}}
   while(used<24&&predictedTrigger>=0){int k=-1;for(int i=0;i<4;i++){int j=(rr+i)%4;if(!jobs[j]->ticket.ready){k=j;rr=(j+1)%4;break;}}if(k<0)break;jobs[k]->advance(query,t);++used;if(jobs[k]->ticket.ready)tickets[k]=jobs[k]->ticket;}
  }
  assert(before==fingerprint(0,w)&&query==&live);worker+=used;
  if(tActual<0&&w.sample().state.root.z>=triggerZ){tActual=t;live=scenario(realClosed?Outcome::Failure:Outcome::Success);}
  // Process surfaces only on the real gate request, and at bounded 15-tick intervals while waiting.
  if(tActual>=0&&commit<0&&!guard&&(t-tActual)%15==0){
   auto pose=w.pose();fr->eye=pose.root+V{0,1,2};teef_human::contactAuditOnly=true;teef_human::draw(*fr,pose,8,true);
   auto e=eyeFrom(teef_human::resolvedNativePose);
   bool obscured=blocked&&(mode!=4||t<tActual+30);auto worldMesh=makeWorld(live);
   mr::Snapshot s(uint64_t(t+1),{{board.mesh,{}},{shade,obscured?(mode==5?rv3{.48,0,0}:rv3{}):rv3{2.6,0,0}},{worldMesh,{}}});
   lit::View agent(e,s.generation(),1280,720,930,640,360);
   auto p=optics.observe(s,e,board,t,agent,mode!=6);auto bytes=lit::encode(p);uint64_t ph=14695981039346656037ull;for(auto q:bytes)ph=mix(ph,q);
   // Player camera is fixed and independent; it sees the actual world, never agent culling.
   auto player=optics.render(s,rt::Eye({3.3,2.65,-.2},{-3.3,-.96,3.18}),&pose);
   antix_observed::Envelope env{9,uint32_t(t),s.generation(),bytes};
   auto invalid=[&](antix_observed::Envelope x,uint32_t tick,uint64_t generation){auto prev=gate;try{gate.accept(x,tick,generation);assert(false);}catch(const std::invalid_argument&){assert(gate.lastTick==prev.lastTick&&gate.lastGeneration==prev.lastGeneration&&gate.has==prev.has);++guardChecks;}};
   auto bad=env;bad.agent=10;invalid(bad,t,s.generation());bad=env;bad.sceneGeneration++;invalid(bad,t,s.generation());bad=env;bad.tick--;invalid(bad,t,s.generation());bad=env;bad.payload.pop_back();invalid(bad,t,s.generation());bad=env;bad.payload[4]=0xff;bad.payload[5]=0xff;bad.payload[6]=0xff;bad.payload[7]=0xff;invalid(bad,t,s.generation());
   auto o=gate.accept(env,t,s.generation());invalid(env,t,s.generation());events<<t<<','<<outcomeName(o)<<','<<lit::observedWord(p)<<','<<p.visibleCompleteField<<','<<p.text.size()<<','<<ph<<','<<Optics::hash(agent)<<','<<Optics::hash(player)<<','<<e.p.x<<','<<e.p.y<<','<<e.p.z<<','<<e.f.z<<'\n';
   std::ofstream packet("packet-"+std::to_string(t)+".rlt",std::ios::binary);packet.write((char*)bytes.data(),bytes.size());
   if(media&&(attempts==0||o!=Outcome::Pending)){Optics::ppm(agent,"agent-"+std::to_string(t)+".ppm");Optics::ppm(player,"player-"+std::to_string(t)+".ppm");}
   ++attempts;
   if(o!=Outcome::Pending){
    // The ONLY information from the scene admitted to planning is the decoded qualified outcome.
    observed=scenario(o);known=int(o);auto c=antix::chooseContinuation(tickets,{o,rev,before,sceneKey(observed),t});
    if(c){branch=*c;route=std::make_unique<CRoute>(jobs[branch]->initial);chosenStates=jobs[branch]->states;commit=t;}
    else{
     // A late readable outcome invalidates earlier trigger tickets. Re-estimate using current accepted motion.
     ++rev;std::array<std::unique_ptr<Branch>,2> fresh;int base=o==Outcome::Success?0:2;
     for(int i=0;i<2;i++){fresh[i]=std::make_unique<Branch>(base+i,t,rev,w);while(!fresh[i]->ticket.ready)fresh[i]->advance(query,t);worker+=fresh[i]->progress.ticks;freshWork+=fresh[i]->progress.ticks;}
     assert(freshWork<=2400&&before==fingerprint(0,w)&&query==&live);int pick=-1;for(int i=0;i<2;i++)if(fresh[i]->ticket.feasible&&(pick<0||fresh[i]->ticket.finishTicks<fresh[pick]->ticket.finishTicks))pick=i;
     if(pick<0)guard=true;else{branch=base+pick;route=std::make_unique<CRoute>(fresh[pick]->initial);chosenStates=fresh[pick]->states;commit=t;}
    }
    if(commit>=0)actual=std::make_unique<Progress>(w);
   }
  }
  bool end=false,held=tActual>=0&&commit<0;
  if(tActual<0)w.step({approachIntent},stepDt);else if(route&&!guard)end=actual->advance(live,observed,*route,w);else{w.step({P{}},stepDt);++hold;}
  auto st=w.sample().state;uint64_t forecast=0;bool same=false;
  if(actual&&actual->ticks>0&&actual->ticks<=int(chosenStates.size())){forecast=chosenStates[actual->ticks-1];same=forecast==fingerprint(0,w);++checked;exact+=same;}
  if(commit>=0&&t>=commit&&t<commit+10)minimumTransitionSpeed=std::min(minimumTransitionSpeed,st.velocity.flat());
  auto pose=w.pose();fr->eye=pose.root+V{0,1,2};std::vector<V>pts;teef_human::contactAuditOnly=true;teef_human::taskSurfaceAudit=&pts;teef_human::draw(*fr,pose,8,true);teef_human::taskSurfaceAudit=nullptr;assert(teef_human::groundAudit.valid);verts+=pts.size();
  double gap=1e3;for(auto b:live.objects){double minx=1e6,maxx=-1e6,minz=1e6,maxz=-1e6;for(auto v:pts){minx=std::min(minx,double(v.x));maxx=std::max(maxx,double(v.x));minz=std::min(minz,double(v.z));maxz=std::max(maxz,double(v.z));}gap=std::min(gap,std::hypot(std::max({0.,minx-b.x-b.hx,b.x-b.hx-maxx}),std::max({0.,minz-b.z-b.hz,b.z-b.hz-maxz})));}minGap=std::min(minGap,gap);
  int ready=0;for(auto q:tickets)ready+=q.ready;
  tr<<t<<','<<st.root.x<<','<<st.root.z<<','<<st.velocity.flat()<<','<<fingerprint(0,w)<<','<<used<<','<<ready<<','<<branch<<','<<held<<','<<forecast<<','<<same<<','<<gap<<'\n';
  if(end||hold>=120){if(actual&&actual->feasible)finish=t;break;}
 }
 std::cout<<"mode="<<mode<<" trigger="<<tActual<<" predicted="<<predictedTrigger<<" known="<<known<<" commit="<<commit<<" branch="<<branch<<" finish="<<finish<<" hold="<<hold<<" attempts="<<attempts<<" revision="<<rev<<" worker="<<worker<<" fresh_work="<<freshWork<<" rejected_packets="<<guardChecks<<" checked="<<checked<<" exact="<<exact<<" vertices="<<verts<<" min_gap="<<minGap<<" minimum_transition_speed="<<minimumTransitionSpeed<<" images="<<optics.images<<" texmat_samples="<<optics.pixels<<" ray_triangle_tests="<<optics.rayStats.tri<<"\n";
 return minGap>0?0:3;
}
int main(int ac,char**av){return runRetina(ac,av);}
