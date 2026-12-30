#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include <profiles.hpp>
#include <native-sensory.hpp>
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <queue>
#include "risk.hpp"
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
using ri::P;
using namespace risk;
struct Box{double x,z,hx,hz,h;};
struct World{
 std::vector<Box> boxes;
 int sign(int stage)const{return stage%2?-1:1;}
 double middle(int stage)const{return (stage+.5)*span;}
 World(){for(int i=0;i<stages;i++){double m=middle(i);int s=sign(i);boxes.push_back({0,m,.105,.64,.48});boxes.push_back({-s*1.03,m,.30,.22,.55});}}
 double terrain(double x,double z)const{return .012*sin(.7*x+.4*z)*sin(.55*z);}
 double floor(double x,double z)const{double h=terrain(x,z);for(auto b:boxes)if(fabs(x-b.x)<=b.hx&&fabs(z-b.z)<=b.hz)h=std::max(h,terrain(b.x,b.z)+b.h);return h;}
 bool free(P p,double rad=.78)const{if(fabs(p.x)>3.05||p.z<-.8||p.z>span*stages+.8)return false;for(auto b:boxes)if(hypot(std::max(0.,fabs(p.x-b.x)-b.hx),std::max(0.,fabs(p.z-b.z)-b.hz))<rad)return false;return true;}
 bool line(P p,P q,int stage,bool unsafe)const{int n=std::max(1,int(ceil((q-p).flat()/.045)));for(int i=0;i<=n;i++){P a=ri::lerp(p,q,double(i)/n);if(!free(a))return false;double s=a.x*sign(stage)*(unsafe?1:-1);if(fabs(a.z-middle(stage))<.64&&s<.83)return false;}return true;}
};
struct Plan{
 std::vector<P> points;double length=0;bool valid=false;
 bool solve(World&w,P start,P goal,int stage,bool exposed){
  constexpr int NX=31,K=5,NS=NX*K;constexpr double dx=.20;
  double distance=goal.z-start.z;if(distance<.1)return false;int layers=int(ceil(distance/.38));double dz=distance/layers;
  std::vector<std::array<double,NS>> cost(layers+1);std::vector<std::array<int,NS>> prev(layers+1);
  for(auto&a:cost)a.fill(1e9);for(auto&a:prev)a.fill(-1);
  auto pt=[&](int n,int j){return P{-3.+dx*j,0,start.z+dz*n};};
  for(int j=0;j<NX;j++){P v=pt(1,j);double d=v.x-start.x;if(fabs(d)>.43||!w.line(start,v,stage,exposed))continue;int k=std::clamp(int(round(d/dx))+2,0,4);cost[1][j*K+k]=(v-start).flat()+.018*fabs(v.x);}
  for(int n=1;n<layers;n++)for(int j=0;j<NX;j++)for(int k=0;k<K;k++){int u=j*K+k;if(cost[n][u]>=1e8)continue;for(int d=-2;d<=2;d++){int m=j+d,h=d+2;if(m<0||m>=NX)continue;P a=pt(n,j),b=pt(n+1,m);if(!w.line(a,b,stage,exposed))continue;double c=cost[n][u]+(b-a).flat()+.09*abs(k-h)+.013*fabs(b.x);if(c<cost[n+1][m*K+h]){cost[n+1][m*K+h]=c;prev[n+1][m*K+h]=u;}}}
  int end=-1;double best=1e9;for(int k=0;k<K;k++){int u=15*K+k;if(cost[layers][u]<best){best=cost[layers][u];end=u;}}
  if(end<0||best>=1e8)return false;
  points.clear();for(int n=layers;n>0;n--){points.push_back(pt(n,end/K));end=prev[n][end];}std::reverse(points.begin(),points.end());length=0;P old=start;for(auto p:points){length+=(p-old).flat();old=p;}valid=true;return true;
 }
 P command(P pos,P goal,double speed)const{
  if(!valid||speed<=0||(goal-pos).flat()<.15)return {};
  double z=std::min(goal.z,pos.z+.74);P q=points.back();for(size_t i=1;i<points.size();i++)if(points[i].z>=z){auto a=points[i-1],b=points[i];q=ri::lerp(a,b,ri::clamp((z-a.z)/(b.z-a.z),0,1));break;}
  P d=q-pos;d.y=0;double n=d.flat(),cap=std::min(speed,std::max(.18,1.10*(goal.z-pos.z)));return n>1e-6?d*(cap/n):P{};
 }
};
struct Session{
 World world;int profile=0;uint64_t seed=0;int stage=0;Plan choice,safe,unsafe;bool risky=false,done=false,blocked=false;Consequence consequence;P target{};
 int choices=0,gates=0,delays=0,mobility=0,lost=0;double safeCost=0,riskyCost=0;std::ofstream trace,event;
 Session(int pol,uint64_t s,std::string stem):profile(pol),seed(s),trace(stem+".csv"),event(stem+"-events.csv"){
  trace<<std::setprecision(8)<<"tick,x,z,v,stage,branch,outcome,remaining,planned_stages,gate_crossings,clearance,sole_gap\n";
  event<<std::setprecision(9)<<"tick,type,stage,branch,safe_length,risk_length,safe_cost,risk_cost,roll,outcome,x,z\n";
 }
 bool select(P pos,int tick){
  if(stage>=stages){done=true;return false;}target={0,0,(stage+1)*span};safe=Plan{};unsafe=Plan{};
  bool a=safe.solve(world,pos,target,stage,false),b=unsafe.solve(world,pos,target,stage,true);
  if(!a&&!b){blocked=true;return false;}
  safeCost=a?risk::cost(safe.length,stage,false,profiles[profile]):1e9;riskyCost=b?risk::cost(unsafe.length,stage,true,profiles[profile]):1e9;
  risky=riskyCost<safeCost;choice=risky?unsafe:safe;choices++;
  event<<tick<<",DECISION,"<<stage+1<<','<<risky<<','<<safe.length<<','<<unsafe.length<<','<<safeCost<<','<<riskyCost<<",-1,-1,"<<pos.x<<','<<pos.z<<'\n';event.flush();
  fprintf(stderr,"%s stage %d: safe %.3fm %.3fs; risk %.3fm %.3fs -> %s\n",profiles[profile].name,stage+1,safe.length,safeCost,unsafe.length,riskyCost,risky?"RISK":"SAFE");return true;
 }
 void reached(P pos,int tick){
  if(done||blocked||consequence.terminal)return;
  if(consequence.stage<stage&&pos.z>=world.middle(stage)){
   // Verify actual lane crossing, not merely selected plan. Independent
   // seeded roll keyed to stage; same seed is shared among policies.
   double lane=pos.x*world.sign(stage);bool actual=lane>0;
   if(actual!=risky||fabs(lane)<.78){blocked=true;return;}
   assert(consequence.apply(stage,actual,seed));gates++;
   delays+=consequence.event==Outcome::Delay;mobility+=consequence.event==Outcome::Mobility;lost+=consequence.event==Outcome::Lost;
   event<<tick<<",GATE,"<<stage+1<<','<<actual<<','<<safe.length<<','<<unsafe.length<<','<<safeCost<<','<<riskyCost<<','<<consequence.roll<<','<<int(consequence.event)<<','<<pos.x<<','<<pos.z<<'\n';event.flush();
   fprintf(stderr,"gate tick %d stage %d x %.3f roll %.6f %s\n",tick,stage+1,pos.x,consequence.roll,label(consequence.event));
  }
  if(!consequence.terminal&&consequence.stage==stage&&(pos-target).flat()<.17){stage++;select(pos,tick);}
 }
 P command(P pos)const{return done||blocked||consequence.terminal?P{}:choice.command(pos,target,consequence.cap(speed(risky)));}
};
struct Screen{
 std::unique_ptr<Park> pk=std::make_unique<Park>();std::unique_ptr<Frame> f=std::make_unique<Frame>(*pk,Frame::DistrictProbeTag{});
 uint64_t samples=0,rays=0,hits=0;Screen(){f->resolution(1);f->useLuminar=true;assert(f->enableHumanTexmat(true));}
 void paint(const Session&session,const teef_char::BodyPose&p,int who,std::vector<unsigned char>&rgb){
  auto&w=session.world;f->tris.clear();for(auto&b:f->bins)b.clear();f->image.assign(1280*720,pack({46,57,65}));f->depth.assign(f->image.size(),0);f->texmatShaded.fill(0);for(auto&b:f->humanSamples)b.fill(0);
  V focus=p.root+V{0,.65f,1.1f};f->eye=focus+V{3.6f,3.5f,-3.9f};f->forward=(focus-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=810;f->cy=355;f->brixtonMode=false;f->useCharacterShadows=false;f->fogRamp=0;f->wet=0;f->t=12.f;f->regionalLights={{focus+V{1,3,-2},7.f}};
  f->meshCollect=true;f->meshReceive=true;f->meshReceiverTex=Frame::DIESEL_FIRST;f->meshLight.begin();
  // Distinct native render surfaces: protected lane teal; exposed lane
  // (amber to red) increases in configured game stakes each stage.
  float z0=std::max(-1.0f,float(floor((p.root.z-5.5f)*2))/2),z1=std::min(float(span*stages+1),p.root.z+9.f);
  for(float z=z0;z<z1;z+=.25f)for(int ix=-14;ix<14;ix++){float x=ix*.25f;int stage=std::clamp(int(z/span),0,stages-1);double side=x*w.sign(stage);V col{86,96,99};
   bool gate=fabs((z+.125)-w.middle(stage))<.95;
   if(gate&&fabs(x)>.30){if(side>0)col={float(166+stage*20),float(144-stage*26),float(57-stage*6)};else col={62,135,120};}
   if(fabs(z-stage*span)<.13)col={181,188,190};
   auto vt=[&](float x,float z){return V{x,float(w.terrain(x,z)),z};};f->face(vt(x,z),vt(x+.25f,z),vt(x+.25f,z+.25f),vt(x,z+.25f),col,Frame::DIESEL_FIRST);
  }
  for(auto b:w.boxes){if(fabs(b.z-p.root.z)>9)continue;f->box({float(b.x),float(w.terrain(b.x,b.z)+b.h/2),float(b.z)},{float(b.hx),0,0},Y*float(b.h/2),{0,0,float(b.hz)},fabs(b.x)<.1?V{82,103,116}:V{57,99,105});}
  // Real goal marker beyond last fork.
  if(p.root.z>span*stages-9)f->box({0,float(w.terrain(0,span*stages)+.015),float(span*stages)},{.38f,0,0},Y*.015f,{0,0,.18f},{64,184,119});
  teef_human::draw(*f,p,who,true);assert(teef_human::groundAudit.valid);f->meshCollect=false;assert(f->meshLight.build());assert(f->meshLight.bake(p.root+V{1.7f,4.1f,-1},7.f,p.root.x-4,p.root.z-4,8.f,0.f,[](int tex,float u,float v){return !teef_human::surface(tex)||(teef_human::sample(tex,u,v)>>24)>=102;}));f->raster();
  rays+=f->meshLight.stats.rays;hits+=f->meshLight.stats.blocked;for(auto&b:f->humanSamples)for(auto n:b)samples+=n;
  for(size_t i=0;i<f->image.size();i++){auto a=f->image[i];rgb[3*i]=a;rgb[3*i+1]=a>>8;rgb[3*i+2]=a>>16;}
  auto dot=[&](int x,int y,int r,int R,int G,int B){for(int j=-r;j<=r;j++)for(int i=-r;i<=r;i++)if(i*i+j*j<=r*r&&x+i>=0&&x+i<1280&&y+j>=0&&y+j<720){size_t n=3*((y+j)*1280+x+i);rgb[n]=R;rgb[n+1]=G;rgb[n+2]=B;}};
  auto line=[&](int ax,int ay,int bx,int by,int cr,int cg,int cb,int width){int n=std::max({abs(bx-ax),abs(by-ay),1});for(int i=0;i<=n;i++)dot(ax+(bx-ax)*i/n,ay+(by-ay)*i/n,width,cr,cg,cb);};
  auto map=[](P p){return std::pair<int,int>{1119+int(p.x*40),653-int(p.z*20)};};
  for(int y=92;y<701;y++)for(int x=985;x<1260;x++){auto i=3*(y*1280+x);rgb[i]=20;rgb[i+1]=32;rgb[i+2]=41;}
  for(int s=0;s<4;s++){auto a=map({-3,0,w.middle(s)+.55}),b=map({3,0,w.middle(s)-.55});for(int y=a.second;y<=b.second;y++)for(int x=a.first;x<=b.first;x++){bool danger=(x-1119)*w.sign(s)>0;dot(x,y,0,danger?180+18*s:48,danger?137-27*s:130,danger?48:110);}}
  for(auto b:w.boxes){auto a=map({b.x-b.hx,0,b.z+b.hz}),c=map({b.x+b.hx,0,b.z-b.hz});for(int y=a.second;y<=c.second;y++)for(int x=a.first;x<=c.first;x++)dot(x,y,0,116,133,140);}
  P q{p.root.x,0,p.root.z};auto now=map(q);for(auto v:session.choice.points){if(v.z<q.z)continue;auto a=map(q),b=map(v);line(a.first,a.second,b.first,b.second,103,220,188,1);q=v;}
  dot(now.first,now.second,5,245,253,255);auto g=map({0,0,span*stages});dot(g.first,g.second,5,102,219,176);
 }
};
bool probabilityQA(const char*name){
 std::ofstream o(name);o<<"stage,delay_p,mobility_p,lost_p,any_p,clean_count,delay_count,mobility_count,lost_count,raw_loss_sec\n";
 for(int s=0;s<4;s++){auto p=risky[s];if(s){auto a=risky[s-1];assert(p.delay>a.delay&&p.mobility>a.mobility&&p.lost>a.lost);}uint64_t n[4]{};for(uint64_t k=100000;k<200000;k++)n[int(resolve(p,draw(k,s)))]++;
  for(int j=1;j<4;j++){double expect=j==1?p.delay:j==2?p.mobility:p.lost;assert(fabs(n[j]/100000.-expect)<.006);}
  assert(n[0]+n[1]+n[2]+n[3]==100000);
  o<<s+1<<','<<p.delay<<','<<p.mobility<<','<<p.lost<<','<<(p.delay+p.mobility+p.lost)<<','<<n[0]<<','<<n[1]<<','<<n[2]<<','<<n[3]<<','<<loss(p,s,true)<<'\n';
 }
 // All event state transitions and exact fixed simulation-tick durations.
 Consequence c;for(int s=0;s<4;s++){assert(c.apply(s,true,coverageSeed()));assert(!c.apply(s,true,coverageSeed()));
  if(c.event==Outcome::Delay){assert(c.remaining==132&&c.cap(.88)==0);for(int k=0;k<132;k++)c.tick();assert(c.cap(.88)==.88);}
  if(c.event==Outcome::Mobility){assert(c.remaining==180&&c.cap(.88)==.32);for(int k=0;k<180;k++)c.tick();assert(c.cap(.88)==.88);}
  if(c.event==Outcome::Lost){assert(c.terminal&&c.cap(.88)==0);assert(!c.apply(s+1,true,coverageSeed()));}}
 return true;
}
int main(int ac,char**av){
 if(ac>1&&!strcmp(av[1],"probability")){assert(probabilityQA("probability.csv"));printf("coverage seed %llu\n",(unsigned long long)coverageSeed());return 0;}
 assert(teef_human::load());int policy=ac>1?atoi(av[1]):0,who=ac>2?atoi(av[2]):8;uint64_t seed=ac>3?strtoull(av[3],nullptr,10):coverageSeed();bool media=ac>4;assert(policy>=0&&policy<3&&who>=0&&who<10);
 std::string stem="risk-"+std::to_string(policy)+"-"+std::to_string(who)+"-"+std::to_string(seed);
 Session s(policy,seed,stem);ri::Floor floor=[&](double x,double z){return s.world.floor(x,z);};std::function<float(V)> field=[&](V p){return float(floor(p.x,p.z));};ri::GroundControl gp;gp.expected=floor;BalanceWalker walker(who,who%2,floor,gp,field);
 auto pk=std::make_unique<Park>();auto f=std::make_unique<Frame>(*pk,Frame::DistrictProbeTag{});f->eye={0,1.2f,2};teef_human::contactAuditOnly=true;assert(s.select(walker.sample().state.root,0));
 std::vector<std::pair<int,int>>windows;std::ofstream frameIndex;std::ifstream review(stem+"-windows.txt");int lo,hi;while(review>>lo>>hi){assert(lo>=0&&hi>=lo);windows.emplace_back(lo,hi);}
 auto include=[&](int k){if(windows.empty())return true;for(auto [a,b]:windows)if(k>=a&&k<=b)return true;return false;};
 std::vector<unsigned char>rgb;std::unique_ptr<Screen>screen;FILE*pipe=nullptr;if(media){frameIndex.open(stem+"-frames.csv");frameIndex<<"frame,tick,stage,branch,outcome,remaining,done,terminal,safe_cost,risk_cost\n";screen=std::make_unique<Screen>();rgb.resize(1280*720*3);std::string cmd="ffmpeg -v error -y -f rawvideo -pix_fmt rgb24 -s 1280x720 -r 24 -i - -an -c:v libx264 -pix_fmt yuv420p -preset fast -crf 26 -threads 2 -movflags +faststart "+stem+".mp4";pipe=popen(cmd.c_str(),"w");assert(pipe);}
 int t=0,end=-1,frames=0,collisions=0;uint64_t verts=0,accepted=0;double clear=1e9,minGap=1e9,slip=0,dist=0;auto prev=walker.sample().state;std::vector<V>pts;
 for(t=0;t<5000;t++){
  auto pos=walker.sample().state.root;s.reached(pos,t);P desire=s.command(pos);walker.step({desire},1./60.);
  auto st=walker.sample().state;auto p=walker.pose();f->eye=p.root+V{0,1,2};teef_human::taskSurfaceAudit=&pts;pts.clear();teef_human::draw(*f,p,who,true);teef_human::taskSurfaceAudit=nullptr;
  if(!teef_human::groundAudit.valid){fprintf(stderr,"ground invalid at %d\n",t);break;}accepted++;verts+=pts.size();assert(pts.size()==teef_human::population[who].lod[0].v.size());
  double minx=1e9,maxx=-1e9,minz=1e9,maxz=-1e9;for(auto v:pts){minx=std::min(minx,double(v.x));maxx=std::max(maxx,double(v.x));minz=std::min(minz,double(v.z));maxz=std::max(maxz,double(v.z));}double cmin=1e9;
  for(auto b:s.world.boxes){double dx=std::max({0.,minx-(b.x+b.hx),(b.x-b.hx)-maxx}),dz=std::max({0.,minz-(b.z+b.hz),(b.z-b.hz)-maxz});cmin=std::min(cmin,hypot(dx,dz));if(dx==0&&dz==0)collisions++;}
  clear=std::min(clear,cmin);double gap=std::min(teef_human::groundAudit.minGap[0],teef_human::groundAudit.minGap[1]);minGap=std::min(minGap,gap);dist+=(st.root-prev.root).flat();for(int k=0;k<2;k++)if(st.feet[k].planted&&prev.feet[k].planted)slip=std::max(slip,(st.feet[k].p-prev.feet[k].p).len());prev=st;
  s.trace<<t<<','<<st.root.x<<','<<st.root.z<<','<<st.velocity.flat()<<','<<std::min(4,s.stage+1)<<','<<s.risky<<','<<int(s.consequence.event)<<','<<s.consequence.remaining<<','<<s.choices<<','<<s.gates<<','<<cmin<<','<<gap<<'\n';
  if(media&&t%5==0&&include(t)){ // Explicit 2x review: 60-Hz native ticks sampled at 12 Hz, output at 24 Hz.
   teef_human::contactAuditOnly=false;screen->paint(s,p,who,rgb);assert(fwrite(rgb.data(),1,rgb.size(),pipe)==rgb.size());teef_human::contactAuditOnly=true;
   frameIndex<<frames<<','<<t<<','<<std::min(4,s.stage+1)<<','<<s.risky<<','<<int(s.consequence.event)<<','<<s.consequence.remaining<<','<<s.done<<','<<s.consequence.terminal<<','<<s.safeCost<<','<<s.riskyCost<<'\n';frames++;
  }
  s.consequence.tick();if((s.done||s.blocked||s.consequence.terminal)&&end<0)end=t;
  if(end>=0&&t>end+120)break;
  if(t%600==0)fprintf(stderr,"tick%d pos %.3f %.3f choices%d gates%d rejected%llu blocked%llu\n",t,st.root.x,st.root.z,s.choices,s.gates,(unsigned long long)walker.rejected,(unsigned long long)st.blockedTicks);
 }
 if(pipe)assert(pclose(pipe)==0);auto st=walker.sample().state;
 printf("policy=%s seed=%llu actor=%d end=%d finished=%d terminal_loss=%d no_route=%d stages_chosen=%d gates_crossed=%d delays=%d mobility=%d lost=%d accepted_ticks=%llu near_vertices=%llu distance_m=%.6f goal=(0,%.5f) final=(%.5f,%.5f) physical_clearance_m=%.9f obstacle_AABB_overlap=%d minimum_sole_gap=%.9g planted_slip=%.9g rejected=%llu blocked_ticks=%llu frames=%d native_texmat_samples=%llu luminar_rays=%llu luminar_hits=%llu max_source_length_residue_m=%.9g\n",profiles[policy].name,(unsigned long long)seed,who,end,s.done,s.consequence.terminal,s.blocked,s.choices,s.gates,s.delays,s.mobility,s.lost,(unsigned long long)accepted,(unsigned long long)verts,dist,span*stages,st.root.x,st.root.z,clear,collisions,minGap,slip,(unsigned long long)walker.rejected,(unsigned long long)st.blockedTicks,frames,(unsigned long long)(screen?screen->samples:0),(unsigned long long)(screen?screen->rays:0),(unsigned long long)(screen?screen->hits:0),teef_human::walkAudit.maxLengthError);
 return collisions||walker.rejected||end<0||s.blocked?2:0;
}
