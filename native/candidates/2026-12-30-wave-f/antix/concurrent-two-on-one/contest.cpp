// Antix 0.9 active-route lease and grounded pressure plate.
// Original 0.8 entry point and all of its native controllers remain callable.
#include "broker-retina-entry.hpp"
struct Witness {
 int n[2]{},near[2]{},cells[2]{};double shares[2]{},total=0;bool loaded[2]{};
};
struct Plate{
 const double cx,cz,halfX,halfZ;
 int run=0,latched=-1;bool armed;double threshold;
 explicit Plate(double x,bool a,double f,double z=2.25,double hx=.42,double hz=.21):cx(x),cz(z),halfX(hx),halfZ(hz),armed(a),threshold(f){}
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
// Fictional non-injurious three-player challenge: two players compete to latch independently
// owned route gates. The runner delivers the goal token despite their simultaneous opposition.
// Gates are authored latched states; agent perception is first-hit colour, no direct latch input.
constexpr double goalZ=13.4, gateZ=7.25, signsZ=4.8;
constexpr double sidePitch=3.65;
static Box barrier(unsigned i){return {i?0.75:-0.55,gateZ,i?.65:.65,.14,.65};}
static P dest{0,0,goalZ};
struct ContestBody {
 unsigned id;double offset;ri::Floor floor;std::function<float(V)> field;ri::GroundControl policy;
 BalanceWalker w;Plate pad;bool enabled;bool settled=false;uint64_t verts=0;int latch=-1;double maxN=0;double loX=1e6,hiX=-1e6,loZ=1e6,hiZ=-1e6;
 ContestBody(unsigned i,double off,bool active,double padX):id(i),offset(off),floor([](double,double){return 0.;}),field([](V){return 0.f;}),policy(makePolicy()),w(8,0,floor,policy,field),pad(padX,i==0||active,90,i==0?goalZ:2.25,i==0?.58:.42,i==0?.45:.21),enabled(active){}
 ri::GroundControl makePolicy(){ri::GroundControl p;p.expected=floor;return p;}
 Witness audit(Frame&fr,int t,bool testPad){
  auto p=w.pose();std::vector<V> vv;fr.eye=p.root+V{0,1,2};teef_human::contactAuditOnly=true;teef_human::taskSurfaceAudit=&vv;teef_human::draw(fr,p,8,true);teef_human::taskSurfaceAudit=nullptr;verts+=vv.size();assert(teef_human::groundAudit.valid&&!vv.empty());
  loX=loZ=1e6;hiX=hiZ=-1e6;for(auto v:vv){loX=std::min(loX,double(v.x)+offset);hiX=std::max(hiX,double(v.x)+offset);loZ=std::min(loZ,double(v.z));hiZ=std::max(hiZ,double(v.z));}
  Witness c{};if(testPad){c=pad.sample(w);maxN=std::max(maxN,c.total);if(pad.advance(c,t))latch=t;}return c;
 }
 void moveOpponent(){auto s=w.sample().state;if(s.root.z>2.14)settled=true;
  // Both independent controllers pursue their own publicly authored switch goal.
  // Disabled opponent remains still; displaced fixture keeps the target/plate separate.
  P d{};if(enabled&&!settled)d={0,0,std::min(.78,std::max(.18,1.4*(2.25-s.root.z)))};
  w.step({d},stepDt);
 }
};
struct Seen{int known=-1,last=-10000,due=0,attempts=0,misses=0,changes=0;int first=-1;};
static void translatePose(teef_char::BodyPose&p,V d){
 for(auto v:{&p.centre,&p.root,&p.pelvis,&p.chest,&p.neck,&p.workCentre,&p.carryCentre})*v=*v+d;
 for(int k=0;k<2;k++){for(int j=0;j<3;j++){p.arms[k][j]=p.arms[k][j]+d;p.legs[k][j]=p.legs[k][j]+d;}p.carryHandle[k]=p.carryHandle[k]+d;}
}
static std::shared_ptr<const mr::Mesh> scene(bool a,bool b,bool hidden,bool hideColor){
 MeshBuild m(90000);m.quad({-5,0,-.7},{5,0,-.7},{5,0,14.3},{-5,0,14.3},810000,{80,93,98});
 for(unsigned i=0;i<2;i++){
  bool closed=i?b:a;double sx=i?.85:-.85;
  if(closed)m.box(barrier(i),880100+i);
  // These are ordinary visible, authored red/green status regions.
  auto c=closed?rt::Color{230,70,48}:rt::Color{55,218,118};
  if(i==1&&hideColor)c={55,218,118};
  m.plane(sx,1.62,signsZ,.34,.34,880200+i,c);
  if(i==1&&hidden)m.plane(sx,1.62,signsZ-.14,.54,.60,880210,{100,110,125});
 }
 return m.freeze();
}
static int perceive(const mr::Snapshot&s,const rt::Eye&e,unsigned i,mr::Count&ct,int&hits){
 // Region-sampled first-hit appearance. No state or color lookup from inaccessible world data.
 double x=i?.85:-.85;hits=0;int red=0,green=0;for(int u=-1;u<=1;u++)for(int v=-1;v<=1;v++){
  rv3 target{x+.095*u,1.62+.095*v,signsZ};auto d=(target-e.p).unit();
  if(d.dot(e.f)<.68)continue;
  auto h=s.nearest(e.p,d,ct,s.generation());if(h.surface!=880200+i)continue;
  hits++;red+=h.rgb.r>180&&h.rgb.g<100;green+=h.rgb.g>160&&h.rgb.r<100;
 }
 return hits<5?-1:red>=5?1:green>=5?0:-1;
}
struct Renderer {
 std::unique_ptr<Park> pk=std::make_unique<Park>();std::unique_ptr<Frame> f=std::make_unique<Frame>(*pk,Frame::DistrictProbeTag{});
 uint64_t tex=0,frames=0;Renderer(){f->resolution(1);f->useLuminar=true;assert(f->enableHumanTexmat(true));}
 void render(ContestBody &runner,ContestBody &a,ContestBody &b,bool c0,bool c1,bool hidden,FILE*pipe){
  auto&g=*f;g.tris.clear();for(auto&bin:g.bins)bin.clear();g.image.assign(g.width*g.height,pack({42,55,65}));g.depth.assign(g.image.size(),0);g.texmatShaded.fill(0);for(auto&v:g.humanSamples)v.fill(0);for(auto&v:g.humanLayerReads)v.fill(0);
  V focus{0,0,6.5f};g.eye=focus+V{0,13.4f,-9.8f};g.forward=(focus-g.eye).normal();g.right=g.forward.side().normal();g.up=cross(g.right,g.forward).normal();g.focus=755;g.cy=375;g.brixtonMode=false;g.useCharacterShadows=false;g.fogRamp=0;g.wet=0;g.t=12;g.regionalLights={{V{1,5,1},7.f}};
  auto floor=[&](float x,float w,V col){g.face({x-w,0,-.7f},{x+w,0,-.7f},{x+w,0,14.3},{x-w,0,14.3},col,Frame::DIESEL_FIRST);};
  floor(0,2.7,{88,107,113});floor(-sidePitch,.82,{112,87,69});floor(sidePitch,.82,{112,87,69});
  for(unsigned i=0;i<2;i++){
   bool c=i?c1:c0;auto b=barrier(i);
   if(c)g.box({float(b.x),float(b.h*.5),float(b.z)},{float(b.hx),0,0},Y*float(b.h*.5),{0,0,float(b.hz)},{210,81,61});
   float sx=i?.85:-.85;g.box({sx,1.62f,float(signsZ)},{.17f,0,0},Y*.17f,{0,0,.024f},c?V{238,65,50}:V{55,220,118});
   float ox=i?sidePitch:-sidePitch;
   g.box({ox,.003f,2.25f},{.42f,0,0},Y*.003f,{0,0,.21f},c?V{225,71,51}:V{204,156,65});
  }
  if(hidden)g.box({.85f,1.62f,float(signsZ-.14)},{.27f,0,0},Y*.30f,{0,0,.015f},{100,110,125});
  g.box({0,.003f,float(goalZ)},{.58f,0,0},Y*.003f,{0,0,.45f},{73,199,135});
  for(auto q:{&runner,&a,&b}){auto p=q->w.pose();translatePose(p,{float(q->offset),0,0});teef_human::contactAuditOnly=false;teef_human::draw(g,p,8,true);}
  g.raster();for(auto x:g.texmatShaded)tex+=x;++frames;
  std::vector<unsigned char> rgb(g.image.size()*3);for(size_t i=0;i<g.image.size();i++){auto x=g.image[i];rgb[3*i]=x;rgb[3*i+1]=x>>8;rgb[3*i+2]=x>>16;}
  assert(fwrite(rgb.data(),1,rgb.size(),pipe)==rgb.size());
 }
};
int main(int argc,char**argv){
 int mode=argc>1?atoi(argv[1]):3;bool media=argc>2;bool reverse=mode==5;if(mode<0||mode>6)return 2;
 assert(teef_human::load());ContestBody runner(0,0,false,0),a(1,-sidePitch,mode&1,0),b(2,sidePitch,mode&2,mode==6?1.65:0);
 // 4 = both active but second signal occluded after its actual latch; 5 = both reverse registration;
 // 6 = both pursue switches but second plate physically displaced.
 if(mode>=4){a.enabled=a.pad.armed=true;b.enabled=b.pad.armed=true;}
 Park p;Frame audit(p,Frame::DistrictProbeTag{});mr::Count rays{};Seen seen[2];World known(2);known.objects.clear();
 Planner route;bool planned=false,uncertain=false;int revisions=0,finish=-1,hold=0,bothDue=0,maxDelay=0,dualSeen=-1,overlap=0;double minGap=1e3,pairMin=1e3;int pairOverlap=0,forecastChecks=0,forecastExact=0;std::vector<uint64_t> forecast;int forecastStart=-1;int lastPlan=-1;uint64_t combined=0;
 std::ofstream trace("trace.csv"),event("events.csv"),sense("senses.csv");trace<<std::setprecision(17)<<"tick,rx,rz,rvx,rvz,az,bz,gate0,gate1,seen0,seen1,held,loadA,loadB,vertices,root_hash,opponentA_hash,opponentB_hash,min_gap,pair_gap,a0_N,a1_N,a0_shoe,a1_shoe,b0_N,b1_N,b0_shoe,b1_shoe,goal0_N,goal1_N,goal0_shoe,goal1_shoe,forecast_checked,forecast_exact\n";event<<"tick,event,source,route_length\n";sense<<"tick,source,previous,observed,hits,due,lag\n";
 std::unique_ptr<Renderer> renderer;if(media)renderer=std::make_unique<Renderer>();FILE*pipe=media?popen("ffmpeg -hide_banner -loglevel error -y -f rawvideo -pix_fmt rgb24 -s 1280x720 -r 12 -i - -an -c:v libx264 -pix_fmt yuv420p -crf 25 -threads 2 -movflags +faststart contest.mp4","w"):nullptr;
 runner.audit(audit,0,false);auto currentEye=eyeFrom(teef_human::resolvedNativePose);
 int t;for(t=0;t<1700;t++){
  Witness wa{},wb{};
  // Opponents sample their own accepted gait and own plate only; order is independent.
  auto step=[&](ContestBody&z,Witness&c){z.moveOpponent();c=z.audit(audit,t,true);if(z.latch==t)event<<t<<",plate_latched,"<<z.id<<",0\n";};
  if(reverse){step(b,wb);step(a,wa);}else{step(a,wa);step(b,wb);}
  bool g0=a.latch>=0,g1=b.latch>=0;auto pos=runner.w.sample().state.root;
  if(pos.z<3.35){
   bool hide=mode==4&&g1;mr::Snapshot snap(uint64_t(t+1),{{scene(g0,g1,hide,false),{}}});
   // One-region perception service per tick; independent due times prevent one source monopolising attention.
   int k=-1;if(seen[0].due<=t&&seen[1].due<=t)bothDue++;
   for(int i=0;i<2;i++)if(seen[i].due<=t&&(k<0||seen[i].due<seen[k].due))k=i;
   if(k>=0){
    int d=seen[k].due,hits=0,v=perceive(snap,currentEye,k,rays,hits);int prev=seen[k].known;seen[k].attempts++;maxDelay=std::max(maxDelay,t-d);seen[k].last=t;
    sense<<t<<','<<k<<','<<prev<<','<<v<<','<<hits<<','<<d<<','<<t-d<<'\n';
    if(v>=0){seen[k].known=v;if(v!=prev){seen[k].changes++;if(v==1&&seen[k].first<0)seen[k].first=t;event<<t<<",observed_change,"<<k<<",0\n";}}
    else{seen[k].misses++;if(prev==0)seen[k].known=-1;}
    // Bounded higher urgency check downstream as runner approaches. Source slots are never inferred from latches.
    seen[k].due=t+(pos.z>1.2?12:24);
   }
   if(seen[0].known==1&&seen[1].known==1&&dualSeen<0)dualSeen=t;
  }
  bool can=seen[0].known>=0&&seen[1].known>=0;
  World target(2);target.objects.clear();for(unsigned i=0;i<2;i++)if(seen[i].known==1)target.objects.push_back(barrier(i));
  if(can&&((!planned&&(t-lastPlan>=60||lastPlan<0))||sceneKey(target)!=sceneKey(known)||uncertain)){
   known=target;planned=route.replan(known,pos,dest);revisions++;lastPlan=t;
   forecast.clear();forecastStart=t;
   // Short-horizon native projection from an accepted state under the currently observed route.
   // Bounded 24-step synchronous estimate; no world state read and no live clock advanced.
   if(planned){uint64_t was=fingerprint(0,runner.w);BalanceWalker fork=runner.w;Planner copy=route;
    for(int j=0;j<24;j++){fork.step({copy.command(known,fork.sample().state.root,dest)},stepDt);forecast.push_back(fingerprint(0,fork));}
    assert(was==fingerprint(0,runner.w));}
   event<<t<<",replan,-1,"<<route.length<<'\n';
  }
  uncertain=!can;
  auto desire=planned&&!uncertain?route.command(known,pos,dest):P{};if(uncertain)hold++;
  runner.w.step({desire},stepDt);bool fc=false,fe=false;if(!uncertain&&forecastStart>=0&&t-forecastStart<int(forecast.size())){fc=true;fe=forecast[t-forecastStart]==fingerprint(0,runner.w);++forecastChecks;forecastExact+=fe;}if(uncertain)forecast.clear();
  // Actual source mesh emitted for all accepted bodies, and source head witness feeds next visual sample.
  auto pose=runner.w.pose();std::vector<V> pts;audit.eye=pose.root+V{0,1,2};teef_human::contactAuditOnly=true;teef_human::taskSurfaceAudit=&pts;teef_human::draw(audit,pose,8,true);teef_human::taskSurfaceAudit=nullptr;runner.verts+=pts.size();assert(teef_human::groundAudit.valid);currentEye=eyeFrom(teef_human::resolvedNativePose);
  double minx=1e6,maxx=-1e6,minz=1e6,maxz=-1e6;for(auto v:pts){minx=std::min(minx,double(v.x));maxx=std::max(maxx,double(v.x));minz=std::min(minz,double(v.z));maxz=std::max(maxz,double(v.z));}
  runner.loX=minx;runner.hiX=maxx;runner.loZ=minz;runner.hiZ=maxz;
  auto cg=runner.pad.sample(runner.w);bool goalLatch=runner.pad.advance(cg,t);
  auto pairGap=[](const ContestBody&x,const ContestBody&y){return hypot(std::max({0.,x.loX-y.hiX,y.loX-x.hiX}),std::max({0.,x.loZ-y.hiZ,y.loZ-x.hiZ}));};
  double pg=std::min({pairGap(runner,a),pairGap(runner,b),pairGap(a,b)});pairMin=std::min(pairMin,pg);pairOverlap+=pg<=0;
  double gap=10;for(unsigned i=0;i<2;i++)if(i?g1:g0){auto b=barrier(i);gap=std::min(gap,hypot(std::max({0.,minx-b.x-b.hx,b.x-b.hx-maxx}),std::max({0.,minz-b.z-b.hz,b.z-b.hz-maxz})));}
  minGap=std::min(minGap,gap);overlap+=gap<=0;
  auto s=runner.w.sample().state;combined=fingerprint(combined,runner.w);combined=fingerprint(combined,a.w);combined=fingerprint(combined,b.w);
  trace<<t<<','<<s.root.x<<','<<s.root.z<<','<<s.velocity.x<<','<<s.velocity.z<<','<<a.w.sample().state.root.z<<','<<b.w.sample().state.root.z<<','<<g0<<','<<g1<<','<<seen[0].known<<','<<seen[1].known<<','<<uncertain<<','<<wa.total<<','<<wb.total<<','<<(runner.verts+a.verts+b.verts)<<','<<fingerprint(0,runner.w)<<','<<fingerprint(0,a.w)<<','<<fingerprint(0,b.w)<<','<<gap<<','<<pg<<','<<wa.shares[0]<<','<<wa.shares[1]<<','<<wa.n[0]<<','<<wa.n[1]<<','<<wb.shares[0]<<','<<wb.shares[1]<<','<<wb.n[0]<<','<<wb.n[1]<<','<<cg.shares[0]<<','<<cg.shares[1]<<','<<cg.n[0]<<','<<cg.n[1]<<','<<fc<<','<<fe<<'\n';
  if(media&&(t%10==0))renderer->render(runner,a,b,g0,g1,mode==4&&g1,pipe);
  if(goalLatch){finish=t;event<<t<<",completed,-1,0\n";break;}
  if(mode==4&&hold>200&&s.root.z<3.35)break;
 }
 if(pipe)assert(pclose(pipe)==0);
 std::cout<<std::setprecision(12)<<"mode="<<mode<<" ticks="<<t+1<<" finish="<<finish<<" latchA="<<a.latch<<" latchB="<<b.latch<<" observedA="<<seen[0].first<<" observedB="<<seen[1].first<<" dualSeen="<<dualSeen<<" revisions="<<revisions<<" holds="<<hold<<" bothDue="<<bothDue<<" maxLag="<<maxDelay<<" attemptsA="<<seen[0].attempts<<" attemptsB="<<seen[1].attempts<<" missesA="<<seen[0].misses<<" missesB="<<seen[1].misses<<" verts="<<runner.verts+a.verts+b.verts<<" rejected="<<runner.w.rejected+a.w.rejected+b.w.rejected<<" gap="<<minGap<<" overlaps="<<overlap<<" pairGap="<<pairMin<<" pairOverlap="<<pairOverlap<<" forecastChecked="<<forecastChecks<<" forecastExact="<<forecastExact<<" rays="<<rays.tri<<" digest="<<combined<<" frames="<<(renderer?renderer->frames:0)<<" texmat="<<(renderer?renderer->tex:0)<<"\n";
 return (overlap||pairOverlap||forecastChecks!=forecastExact)?3:0;
}
