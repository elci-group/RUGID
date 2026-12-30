#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-sensory.hpp"
#include <cassert>
#include <queue>
#include <fstream>
#include <iomanip>
#include <cstdio>
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
using ri::P;
struct Box {double x,z,hx,hz,h;};
struct World {
 std::vector<Box>objects;int team;
 World(int t):team(t){double m=t?1.:-1.;objects={{m*.44,2.35,.29,.16,.50},{-m*.44,8.75,.29,.16,.50}};}
 double terrain(double,double) const{return 0;}
 double floor(double x,double z) const{for(auto b:objects)if(fabs(x-b.x)<=b.hx&&fabs(z-b.z)<=b.hz)return b.h;return 0;}
 double distance(P p,Box b)const{return hypot(std::max(0.,fabs(p.x-b.x)-b.hx),std::max(0.,fabs(p.z-b.z)-b.hz));}
 bool free(P p,double r=.66)const{if(fabs(p.x)>1.20||p.z<-.5||p.z>12.8)return false;for(auto b:objects)if(distance(p,b)<r)return false;return true;}
 bool line(P p,P q,double r=.66)const{int n=std::max(1,int(ceil((q-p).flat()/.035)));for(int i=0;i<=n;i++)if(!free(ri::lerp(p,q,double(i)/n),r))return false;return true;}
};
struct Planner{
 std::vector<P> route;int plans=0;double length=0;
 bool replan(World&w,P start,P goal){
  // Forward lattice: each edge advances longitudinally and has limited lateral slope.
  // Costs depend on geometry, route length, and curvature; no authored waypoints.
  constexpr int NX=13;constexpr double dx=.20,dz=.40;
  double span=goal.z-start.z;if(span<.1){route={goal};return true;}
  int layers=int(ceil(span/dz));double step=span/layers;
  constexpr int K=3,NS=NX*K;std::vector<std::array<double,NS>> costs(layers+1);
  std::vector<std::array<int,NS>> par(layers+1);for(auto&v:costs)v.fill(1e9);for(auto&v:par)v.fill(-1);
  auto pt=[&](int n,int j){return P{-1.2+.2*j,0,start.z+step*n};};
  for(int j=0;j<NX;j++){auto q=pt(1,j);double delta=q.x-start.x;if(fabs(delta)>.24||!w.line(start,q,.66))continue;int k=delta<-.07?0:delta>.07?2:1;costs[1][j*K+k]=(q-start).flat()+.06*fabs(q.x);}
  for(int n=1;n<layers;n++)for(int j=0;j<NX;j++)for(int k=0;k<K;k++){int u=j*K+k;if(costs[n][u]>=1e8)continue;
   for(int d=-1;d<=1;d++){int m=j+d,h=d+1;if(m<0||m>=NX)continue;auto q=pt(n+1,m),p=pt(n,j);if(!w.line(p,q,.66))continue;
    double c=costs[n][u]+(q-p).flat()+.18*abs(h-k)+.035*fabs(q.x);
    if(c<costs[n+1][m*K+h]){costs[n+1][m*K+h]=c;par[n+1][m*K+h]=u;}
   }}
  int end=-1;double best=1e9;for(int j=0;j<NX;j++)for(int k=0;k<K;k++){if(fabs(pt(layers,j).x-goal.x)>.11)continue;double c=costs[layers][j*K+k];if(c<best){best=c;end=j*K+k;}}
  if(end<0)return false;route.clear();for(int n=layers;n>0;n--){route.push_back(pt(n,end/K));end=par[n][end];}
  std::reverse(route.begin(),route.end());length=0;P prev=start;for(auto q:route){length+=(q-prev).flat();prev=q;}plans++;return true;
 }
 P command(World&w,P pos,P goal){
  if(route.empty()||(goal-pos).flat()<.17)return {};
  double z=std::min(goal.z,pos.z+.95);P q=route.back();for(size_t i=1;i<route.size();i++)if(route[i].z>=z){auto a=route[i-1],b=route[i];q=ri::lerp(a,b,ri::clamp((z-a.z)/(b.z-a.z),0,1));break;}
  P d=q-pos;d.y=0;double len=d.flat();double speed=std::min(.78,std::max(.20,1.15*(goal.z-pos.z)));return len>1e-6?d*(speed/len):P{};
 }
};
static constexpr double objectiveZ[4]={4.5,6.0,10.8,12.2}, rechargeZ=6.95, lanePitch=2.75,rowPitch=13.5;
static bool settled(const ri::Sample&s){return s.state.swing<0&&s.state.feet[0].planted&&s.state.feet[1].planted&&s.state.velocity.flat()<.026;}
static bool station(const ri::Sample&s,double z){bool end=z==objectiveZ[3];if(!settled(s)||(s.state.root-P{0,0,z}).flat()>(end?.48:.19))return false;for(auto p:s.state.feet)if(fabs(p.p.x)>(end?.60:.48)||fabs(p.p.z-z)>(end?.60:.50))return false;return true;}
struct Agent {
 int team,rig,score=0,credits=2,replenishes=0,spends=0,finish=-1,emptyTicks=0;bool used=false,blocked=false,parking=false;
 double goalZ=objectiveZ[0],xOffset,zOffset;World world;Planner planner;
 ri::Floor floor;std::function<float(V)> field;ri::GroundControl policy;std::unique_ptr<BalanceWalker> walk;
 double minClear=1e9,maxSlip=0,maxTick=0,maxX=0,minX=0,maxArm=0;uint64_t vertices=0,poses=0,collisions=0;
 int event=0;double eventPad=0;
 Agent(int t,int r):team(t),rig(r),xOffset((t?1:-1)*(r%5+.5)*lanePitch),zOffset((r/5)*rowPitch),world(t){
  floor=[this](double x,double z){return world.floor(x,z);};field=[this](V p){return float(floor(p.x,p.z));};policy.expected=floor;
  walk=std::make_unique<BalanceWalker>(r,r%2,floor,policy,field);assert(planner.replan(world,walk->sample().state.root,{0,0,goalZ}));
 }
 void choose(){
  double next=credits<=0?(used?goalZ:rechargeZ):objectiveZ[std::min(score,3)];
  if(fabs(next-goalZ)>.02){goalZ=next;assert(planner.replan(world,walk->sample().state.root,{0,0,goalZ}));}
 }
 void tick(int t,bool inhibit){
  event=0;auto old=walk->sample().state;
  // The broad finish station has a persistent approach-to-stop capture zone;
  // once reached, settle both feet instead of steering a moving root back
  // and forth across a point radius.
  if(score==3&&goalZ==objectiveZ[3]&&fabs(old.root.x)<.36&&old.root.z>goalZ-.33)parking=true;
  P desire=finish>=0||blocked||parking?P{}:planner.command(world,old.root,{0,0,goalZ});
  walk->step({desire},1./60.);auto&s=walk->sample().state;
  maxX=std::max(maxX,s.root.x);minX=std::min(minX,s.root.x);maxTick=std::max(maxTick,(s.root-old.root).len());for(int k=0;k<2;k++)if(s.feet[k].planted&&old.feet[k].planted)maxSlip=std::max(maxSlip,(s.feet[k].p-old.feet[k].p).len());
  if(credits==0)emptyTicks++;
  if(finish>=0||blocked)return;
  if(!station(walk->sample(),goalZ)||!walk->physical().valid||!walk->physical().planted[0]||!walk->physical().planted[1]||std::min(walk->physical().soleLoad[0],walk->physical().soleLoad[1])<=0||std::max(fabs(walk->physical().soleGap[0]),fabs(walk->physical().soleGap[1]))>.004)return;eventPad=goalZ;
  if(credits==0){
   if(inhibit&&team==0&&rig==0){blocked=true;event=3;return;}
   assert(!used&&fabs(goalZ-rechargeZ)<.02);credits=2;replenishes++;used=true;event=2;choose();
  }else{
   assert(score<4&&fabs(goalZ-objectiveZ[score])<.02);credits--;score++;spends++;event=1;
   if(score==4){finish=t;return;}choose();
  }
  assert(credits>=0&&credits<=2&&spends==score&&2+2*replenishes-spends==credits);
 }
};
struct AABB{double loX=1e9,hiX=-1e9,loZ=1e9,hiZ=-1e9;};
struct Auditor{
 std::unique_ptr<Park> pk=std::make_unique<Park>();std::unique_ptr<Frame> f=std::make_unique<Frame>(*pk,Frame::DistrictProbeTag{});std::vector<V> pts;
 AABB inspect(Agent&a,int tick){
  using namespace teef_human;
  auto p=a.walk->pose();f->eye=p.root+V{1,1,2};pts.clear();taskSurfaceAudit=&pts;contactAuditOnly=true;draw(*f,p,a.rig,true);contactAuditOnly=false;taskSurfaceAudit=nullptr;
  assert(groundAudit.valid&&pts.size()==population[a.rig].lod[0].v.size());a.poses++;a.vertices+=pts.size();
  AABB q;for(auto v:pts){q.loX=std::min(q.loX,double(v.x));q.hiX=std::max(q.hiX,double(v.x));q.loZ=std::min(q.loZ,double(v.z));q.hiZ=std::max(q.hiZ,double(v.z));}
  for(auto b:a.world.objects){double dx=std::max({0.,q.loX-b.x-b.hx,b.x-b.hx-q.hiX}),dz=std::max({0.,q.loZ-b.z-b.hz,b.z-b.hz-q.hiZ});double d=hypot(dx,dz);a.minClear=std::min(a.minClear,d);if(d<=0){a.collisions++;fprintf(stderr,"obstacle AABB overlap agent%d %d at %d clearance %.5f\n",a.team,a.rig,tick,d);}}
  q.loX+=a.xOffset;q.hiX+=a.xOffset;q.loZ+=a.zOffset;q.hiZ+=a.zOffset;return q;
 }
};
void translate(teef_char::BodyPose&p,V d){
 for(auto v:{&p.centre,&p.root,&p.pelvis,&p.chest,&p.neck,&p.workCentre,&p.carryCentre})*v=*v+d;
 for(int k=0;k<2;k++){for(int j=0;j<3;j++){p.arms[k][j]=p.arms[k][j]+d;p.legs[k][j]=p.legs[k][j]+d;}p.carryHandle[k]=p.carryHandle[k]+d;}
}
struct Screen{
 std::unique_ptr<Park> pk=std::make_unique<Park>();std::unique_ptr<Frame> f=std::make_unique<Frame>(*pk,Frame::DistrictProbeTag{});uint64_t rays=0,samples=0,draws=0;
 std::function<float(V)> flat=[](V){return 0.f;};
 Screen(){f->resolution(1);f->useLuminar=true;assert(f->enableHumanTexmat(true));}
 void paint(const std::vector<std::unique_ptr<Agent>>&A,int tick,std::vector<unsigned char>&rgb){
  f->tris.clear();for(auto&b:f->bins)b.clear();f->image.assign(f->width*f->height,pack({45,59,63}));f->depth.assign(f->image.size(),0);f->texmatShaded.fill(0);for(auto&b:f->humanSamples)b.fill(0);for(auto&b:f->humanLayerReads)b.fill(0);
  V focus{0,0,12.65f};f->eye=focus+V{0,31.f,-11.5f};f->forward=(focus-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=745;f->cy=355;
  f->brixtonMode=false;f->useCharacterShadows=false;f->fogRamp=0;f->wet=0;f->t=12.f;f->regionalLights={{focus+V{5,10,4},7.f}};
  f->meshCollect=true;f->meshReceive=true;f->meshReceiverTex=Frame::DIESEL_FIRST;f->meshLight.begin();
  // Sports-lane challenge surface. No combat objects or tactical affordance.
  for(auto&a:A){
   V col=a->team?V{102,81,71}:V{65,94,113};float x=float(a->xOffset),z=float(a->zOffset);
   f->face({x-1.29f,0,z-.4f},{x+1.29f,0,z-.4f},{x+1.29f,0,z+12.8f},{x-1.29f,0,z+12.8f},col,Frame::DIESEL_FIRST);
   for(auto b:a->world.objects)f->box({float(x+b.x),float(b.h/2),float(z+b.z)},{float(b.hx),0,0},Y*float(b.h/2),{0,0,float(b.hz)},{179,185,163});
   auto pad=[&](float zz,float hw,float hz,V colour){f->face({x-hw,.0003f,zz-hz},{x+hw,.0003f,zz-hz},{x+hw,.0003f,zz+hz},{x-hw,.0003f,zz+hz},colour);};
   for(int i=0;i<4;i++)pad(z+float(objectiveZ[i]),i==3?.60f:.48f,i==3?.60f:.50f,i<a->score?V{69,145,94}:V{217,187,88});
   pad(z+float(rechargeZ),.48f,.50f,a->used?V{75,140,113}:V{90,209,184});
   auto p=a->walk->pose();translate(p,{x,0,z});p.floorQuery=&flat;
   teef_human::draw(*f,p,a->rig,true);assert(teef_human::groundAudit.valid);draws++;
  }
  f->meshCollect=false;assert(f->meshLight.build());assert(f->meshLight.bake({0,16,11},7.f,-12.f,1.5f,24.f,0.f,[](int tex,float u,float v){return !teef_human::surface(tex)||(teef_human::sample(tex,u,v)>>24)>=102;}));rays+=f->meshLight.stats.rays;f->raster();for(auto&b:f->humanSamples)for(auto v:b)samples+=v;
  for(size_t i=0;i<f->image.size();i++){auto c=f->image[i];rgb[i*3]=c;rgb[i*3+1]=c>>8;rgb[i*3+2]=c>>16;}
  // Small color-coded markers over each actor: credit count and collected points.
  auto dot=[&](int x,int y,int r,int R,int G,int B){for(int i=-r;i<=r;i++)for(int j=-r;j<=r;j++)if(i*i+j*j<=r*r&&x+i>=0&&x+i<1280&&y+j>=52&&y+j<720){size_t p=((y+j)*1280+x+i)*3;rgb[p]=R;rgb[p+1]=G;rgb[p+2]=B;}};
  // HUD strip: team score as filled individual squares (max 40), lane actor marks scene not target marker.
  int scores[2]{0,0};for(auto&a:A)scores[a->team]+=a->score;
  for(int team=0;team<2;team++)for(int n=0;n<40;n++){int x=(team?85:760)+(n%20)*20,y=82+(n/20)*15;bool lit=n<scores[team];for(int dx=-5;dx<5;dx++)for(int dy=-4;dy<4;dy++)dot(x+dx,y+dy,0,lit?(team?247:106):56,lit?(team?177:199):67,lit?(team?104:239):71);}
 }
};
static uint64_t digest=1469598103934665603ULL;
template<class T>void mix(T v){unsigned char*p=reinterpret_cast<unsigned char*>(&v);for(size_t i=0;i<sizeof(T);i++){digest^=p[i];digest*=1099511628211ULL;}}
int main(int argc,char**argv){
 assert(teef_human::load());bool media=argc>1&&std::string(argv[1])=="render";bool inhibit=getenv("TEAM_DISABLE_ONE_RECHARGE")!=nullptr;
 std::vector<std::unique_ptr<Agent>> A;for(int team=0;team<2;team++)for(int r=0;r<10;r++)A.push_back(std::make_unique<Agent>(team,r));
 Auditor audit;std::unique_ptr<Screen>screen;if(media)screen=std::make_unique<Screen>();FILE*pipe=nullptr;std::vector<unsigned char> rgb;if(media){rgb.resize(1280*720*3);pipe=popen("ffmpeg -v error -y -f rawvideo -pix_fmt rgb24 -s 1280x720 -r 24 -i - -vf \"drawbox=x=0:y=0:w=iw:h=51:c=0x18292c:t=fill,drawtext=text='RUGID / 20-PLAYER OBJECTIVE CHALLENGE':fontsize=21:x=22:y=13:fontcolor=white,drawtext=text='ABSTRACT TEAM GAME | 3.2X PLAYBACK':fontsize=15:x=925:y=18:fontcolor=0xb9dbcd,drawtext=text='TEAM AMBER':fontsize=15:x=88:y=58:fontcolor=0xf7b168,drawtext=text='TEAM BLUE':fontsize=15:x=760:y=58:fontcolor=0x6ac7ef,drawtext=text='OBJECTIVE PADS  /  RECHARGE STATIONS  /  NO COMBAT':fontsize=15:x=25:y=680:fontcolor=white:box=1:boxcolor=0x18292c@0.8:boxborderw=7\" -an -c:v libx264 -pix_fmt yuv420p -preset fast -crf 28 -threads 2 -movflags +faststart Team-Objective-Challenge.mp4","w");assert(pipe);}
 std::ofstream evt("events.csv");evt<<"tick,team,rig,event,score,credit,root_x,root_z,pad_z,feet_planted,foot0_x,foot0_z,foot1_x,foot1_z,shoe0_contact,shoe1_contact,shoe0_gap,shoe1_gap,shoe0_witness_x,shoe0_witness_z,shoe1_witness_x,shoe1_witness_z\n";
 std::ofstream tr("trace.csv");tr<<"tick,team,rig,x,z,score,credit,pad,steps,blocked\n";
 int finish=-1,frames=0,pairOverlap=0,tick=0,shoeEvents=0,shoeEventFailures=0;double pairMin=1e9,maxEventGap=0;
 for(;tick<2000;tick++){
  std::vector<AABB> B;int scores[2]{},settledDone=0;
  for(auto&a:A){a->tick(tick,inhibit);auto&s=a->walk->sample().state;scores[a->team]+=a->score;settledDone+=a->finish>=0||a->blocked;
   mix(s.root.x);mix(s.root.z);mix(s.feet[0].p.x);mix(s.feet[0].p.z);mix(s.feet[1].p.x);mix(s.feet[1].p.z);mix(a->score);mix(a->credits);mix(a->event);
   // Native full-mesh audits every five accepted 60-Hz ticks and on each station event.
   if(tick%5==0){B.push_back(audit.inspect(*a,tick));}
   if(a->event){if(tick%5!=0){audit.inspect(*a,tick);}bool end=a->eventPad==objectiveZ[3];float hw=end?.60f:.48f,hz=end?.60f:.50f;int valid[2]{};double gap[2]{1e9,1e9};V witness[2]{};
    // Actual near-LOD emitted shoe mesh, not merely intended ankle anchor.
    for(int k=0;k<2;k++){for(auto v:teef_human::emittedShoe[k])if(fabsf(v.x)<=hw&&fabsf(v.z-a->eventPad)<=hz&&fabsf(v.y)<gap[k]){gap[k]=fabsf(v.y);witness[k]=v;}valid[k]=gap[k]<=.004;shoeEvents++;shoeEventFailures+=!valid[k];if(valid[k])maxEventGap=std::max(maxEventGap,gap[k]);}
    evt<<tick<<','<<a->team<<','<<a->rig<<','<<a->event<<','<<a->score<<','<<a->credits<<','<<s.root.x<<','<<s.root.z<<','<<a->eventPad<<','<<settled(a->walk->sample())<<','<<s.feet[0].p.x<<','<<s.feet[0].p.z<<','<<s.feet[1].p.x<<','<<s.feet[1].p.z<<','<<valid[0]<<','<<valid[1]<<','<<gap[0]<<','<<gap[1]<<','<<witness[0].x<<','<<witness[0].z<<','<<witness[1].x<<','<<witness[1].z<<'\n';}
   if(tick%15==0||a->event)tr<<tick<<','<<a->team<<','<<a->rig<<','<<s.root.x<<','<<s.root.z<<','<<a->score<<','<<a->credits<<','<<a->goalZ<<','<<s.steps<<','<<a->blocked<<'\n';
  }
  if(B.size()==20)for(size_t i=0;i<B.size();i++)for(size_t j=i+1;j<B.size();j++){auto a=B[i],b=B[j];double dx=std::max({0.,a.loX-b.hiX,b.loX-a.hiX}),dz=std::max({0.,a.loZ-b.hiZ,b.loZ-a.hiZ}),d=hypot(dx,dz);pairMin=std::min(pairMin,d);pairOverlap+=d<=0;}
  if(media&&(tick%8==0)){screen->paint(A,tick,rgb);assert(fwrite(rgb.data(),1,rgb.size(),pipe)==rgb.size());frames++;}
  if(tick%300==0)fprintf(stderr,"tick%d score %d:%d done%d\n",tick,scores[0],scores[1],settledDone);
  if(settledDone==20){if(finish<0)finish=tick;if(tick-finish>30)break;}
 }
 if(pipe)assert(pclose(pipe)==0);
 int score[2]{},spent=0,replenish=0,maxCredit=0,minCredit=2,completed=0,block=0;uint64_t rejected=0,vertices=0,poses=0,overlap=0,steps=0;double minObs=1e9,maxSlip=0,maxTick=0,maxLat=0;
 for(auto&a:A){score[a->team]+=a->score;spent+=a->spends;replenish+=a->replenishes;completed+=a->finish>=0;block+=a->blocked;rejected+=a->walk->rejected;steps+=a->walk->sample().state.steps;poses+=a->poses;vertices+=a->vertices;overlap+=a->collisions;minObs=std::min(minObs,a->minClear);maxSlip=std::max(maxSlip,a->maxSlip);maxTick=std::max(maxTick,a->maxTick);maxLat=std::max(maxLat,a->maxX-a->minX);printf("team%d rig%d score%d credits%d refill%d spends%d finish%d blocked%d emptyTicks%d plans%d latentRange%.5f rejected%llu\n",a->team,a->rig,a->score,a->credits,a->replenishes,a->spends,a->finish,a->blocked,a->emptyTicks,a->planner.plans,a->maxX-a->minX,(unsigned long long)a->walk->rejected);}
 printf("ticks=%d score_blue=%d score_amber=%d completed=%d blocked=%d spent=%d refill_events=%d rejected=%llu steps=%llu actual_mesh_poses=%llu vertices=%llu obstacle_overlaps=%llu pair_overlaps=%d minimum_obstacle_clearance=%.8f minimum_interagent_AABB_clearance=%.8f planted_anchor_drift=%.9f max_tick_displacement=%.8f max_lateral_range=%.5f digest=%016llx frames=%d native_submissions=%llu texmat_samples=%llu luminar_rays=%llu\n",tick,score[0],score[1],completed,block,spent,replenish,(unsigned long long)rejected,(unsigned long long)steps,(unsigned long long)poses,(unsigned long long)vertices,(unsigned long long)overlap,pairOverlap,minObs,pairMin,maxSlip,maxTick,maxLat,(unsigned long long)digest,frames,(unsigned long long)(screen?screen->draws:0),(unsigned long long)(screen?screen->samples:0),(unsigned long long)(screen?screen->rays:0));
 bool good=inhibit?completed==19&&block==1&&score[0]==38&&score[1]==40&&spent==78&&replenish==19:completed==20&&block==0&&score[0]==40&&score[1]==40&&spent==80&&replenish==20;
 printf("actual_station_shoe_contact_samples=%d failures=%d max_abs_contact_gap=%.9f\n",shoeEvents,shoeEventFailures,maxEventGap);
 return !(good&&!rejected&&!overlap&&!pairOverlap&&!shoeEventFailures);
}
