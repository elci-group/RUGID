#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-sensory.hpp"
#include "work-task.hpp"
#include "collision.hpp"
#include <random>
#include <map>
#include <set>
#include <sstream>
#include <cassert>
#include <queue>
#include <fstream>
#include <iomanip>
#include <cstdio>
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
using ri::P;
struct Box {double x,z,hx,hz,h;};
struct World {
 std::vector<Box>objects;
 double terrain(double,double)const{return 0;}
 double floor(double x,double z)const{for(auto b:objects)if(fabs(x-b.x)<=b.hx&&fabs(z-b.z)<=b.hz)return b.h;return 0;}
 double distance(P p,Box b)const{return hypot(std::max(0.,fabs(p.x-b.x)-b.hx),std::max(0.,fabs(p.z-b.z)-b.hz));}
 bool free(P p,double r=.65)const{if(fabs(p.x)>2.20||p.z<-.5||p.z>15.9)return false;for(auto b:objects)if(distance(p,b)<r)return false;return true;}
 bool line(P p,P q,double r=.65)const{int n=std::max(1,int(ceil((q-p).flat()/.035)));for(int i=0;i<=n;i++)if(!free(ri::lerp(p,q,double(i)/n),r))return false;return true;}
};
struct Planner{
 std::vector<P> route;int plans=0;double length=0;
 bool replan(World&w,P start,P goal){
  // Forward lattice: each edge advances longitudinally and has limited lateral slope.
  // Costs depend on geometry, route length, and curvature; no authored waypoints.
  constexpr int NX=23;constexpr double dx=.20,dz=.40;
  double span=goal.z-start.z;if(span<.1){route={goal};return true;}
  int layers=int(ceil(span/dz));double step=span/layers;
  constexpr int K=3,NS=NX*K;std::vector<std::array<double,NS>> costs(layers+1);
  std::vector<std::array<int,NS>> par(layers+1);for(auto&v:costs)v.fill(1e9);for(auto&v:par)v.fill(-1);
  auto pt=[&](int n,int j){return P{-2.2+.2*j,0,start.z+step*n};};
  for(int j=0;j<NX;j++){auto q=pt(1,j);double delta=q.x-start.x;if(fabs(delta)>.24||!w.line(start,q,.65))continue;int k=delta<-.07?0:delta>.07?2:1;costs[1][j*K+k]=(q-start).flat()+.06*fabs(q.x);}
  for(int n=1;n<layers;n++)for(int j=0;j<NX;j++)for(int k=0;k<K;k++){int u=j*K+k;if(costs[n][u]>=1e8)continue;
   for(int d=-1;d<=1;d++){int m=j+d,h=d+1;if(m<0||m>=NX)continue;auto q=pt(n+1,m),p=pt(n,j);if(!w.line(p,q,.65))continue;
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
enum Kind{Chip,Stone,OpticalCue,WeightCue,PortalCue,Mixer,Balancer,Relay,Inert};
struct Fact{Kind kind;int a,b;};
static const char*kindName(Kind k){static const char*n[]={"chip","stone","optical_cue","weight_cue","portal_cue","mixer_operator","balancer_operator","relay_operator","inert_decoy"};return n[int(k)];}
struct Station{P pad;std::vector<Fact>facts;};
struct PuzzleWorld {
 World geo;std::vector<Station>stations;P dock{0,0,12.7},exit{0,0,15.6};
 int variant;bool open=false;float withdraw=0;
 PuzzleWorld(int v):variant(v){
  int salt=v==1?1:0,allowed=v==1?2:0,target=v==1?0:2;
  std::vector<Fact> facts={{Chip,1,0},{Chip,2,0},{Chip,4,0},{Chip,6,0},{Stone,1,0},{Stone,2,0},{Stone,4,0},{Stone,5,0},{OpticalCue,salt,allowed},{WeightCue,6,0},{PortalCue,target,0},{Mixer,3,5},{Balancer,2,0},{Relay,2,7},{Inert,9,9}};
  if(v==2)facts[3]={Inert,6,0}; // essential chip replaced by visibly inert ornamental object
  std::mt19937 rand(v==1?421:213);std::shuffle(facts.begin(),facts.end(),rand);
  for(int i=0;i<5;i++){float x=(i%2?.2f:-.2f)*(v==1?-1:1);stations.push_back({{x,0,2.0+2.15*i},{facts[3*i],facts[3*i+1],facts[3*i+2]}});}
  // Physical display pedestals are placed beside the central walkable aisle.
  for(auto s:stations){geo.objects.push_back({-1.65,s.pad.z,.30,.45,.65});geo.objects.push_back({1.65,s.pad.z,.30,.45,.65});}
 }
};
struct Belief {
 std::set<int>chips,stones;int salt=-1,allowed=-1,targetWeight=-1,portal=-1;int mixA=-1,mixB=-1,balanceCount=-1,relayMultiplier=-1,mod=-1;int inert=0;unsigned seen=0;
 void observe(Fact f){
  switch(f.kind){case Chip:chips.insert(f.a);break;case Stone:stones.insert(f.a);break;case OpticalCue:salt=f.a;allowed=f.b;break;case WeightCue:targetWeight=f.a;break;case PortalCue:portal=f.a;break;case Mixer:mixA=f.a;mixB=f.b;break;case Balancer:balanceCount=f.a;break;case Relay:relayMultiplier=f.a;mod=f.b;break;case Inert:inert++;break;}
 }
 bool canSearch()const{return salt>=0&&allowed>=0&&targetWeight>=0&&portal>=0&&mixA>=0&&mixB>=0&&balanceCount==2&&relayMultiplier>=0&&mod>0;}
};
struct NodeState {int mix=-1,weight=-1,product=-1,seal=-1;bool operator<(const NodeState&b)const{return std::tie(mix,weight,product,seal)<std::tie(b.mix,b.weight,b.product,b.seal);}};
struct Action{int type,a,b,out;NodeState result;};
struct SearchStats{int attempts=0,rejected=0,expanded=0,visited=0;};
static std::vector<Action> solve(const Belief&b,std::ostream&log,SearchStats&stats){
 if(!b.canSearch()){log<<"SEARCH deferred: rule or clue unknown\n";return{};}
 struct Record{NodeState s;int parent;Action action;};
 std::vector<Record>Q{{{},-1,{}}};std::set<NodeState>seen{{}};int end=-1;
 auto announce=[&](const char*n,int a,int c,int out,const char*reason){stats.attempts++;if(reason)stats.rejected++;log<<"CANDIDATE "<<n<<" "<<a<<","<<c<<" -> "<<out<<(reason?" REJECT ":" ACCEPT ")<<(reason?reason:"observed constraints")<<'\n';};
 for(size_t h=0;h<Q.size();h++){
  auto s=Q[h].s;stats.expanded++;if(s.seal==b.portal){end=int(h);break;}
  auto push=[&](Action a){if(seen.insert(a.result).second)Q.push_back({a.result,int(h),a});};
  if(s.mix<0)for(int x:b.chips)for(int y:b.chips)if(x<y){int tone=(b.mixA*x+b.mixB*y+b.salt)%b.mod;
   bool ok=tone==b.allowed||tone==(b.allowed+1)%b.mod;announce("MIX",x,y,tone,ok?nullptr:"optical cue excludes output");if(ok){auto n=s;n.mix=tone;push({0,x,y,tone,n});}}
  if(s.weight<0)for(int x:b.stones)for(int y:b.stones)if(x<y){int sum=x+y;bool ok=sum==b.targetWeight;announce("BALANCE",x,y,sum,ok?nullptr:"weight cue excludes sum");if(ok){auto n=s;n.weight=sum;n.product=x*y;push({1,x,y,sum,n});}}
  if(s.mix>=0&&s.weight>=0&&s.seal<0){int seal=(s.mix+b.relayMultiplier*s.product+b.salt)%b.mod;bool ok=seal==b.portal;announce("RELAY",s.mix,s.product,seal,ok?nullptr:"portal glyph mismatch");if(ok){auto n=s;n.seal=seal;push({2,s.mix,s.product,seal,n});}}
 }
 stats.visited=Q.size();if(end<0){log<<"SEARCH no reachable observed-state solution\n";return{};}
 std::vector<Action>path;for(int p=end;Q[p].parent>=0;p=Q[p].parent)path.push_back(Q[p].action);std::reverse(path.begin(),path.end());
 for(auto a:path)log<<"PLAN "<<(a.type==0?"MIX":a.type==1?"BALANCE":"RELAY")<<" "<<a.a<<","<<a.b<<" => "<<a.out<<'\n';return path;
}
// Execute the planned action against current observed facts; no assignment
// of a hidden solved state (the queue's proposed next state is checked).
static bool commitObserved(const Belief&b,NodeState&n,const Action&a){
 if(!b.canSearch())return false;auto q=n;
 if(a.type==0){if(q.mix>=0||a.a>=a.b||!b.chips.count(a.a)||!b.chips.count(a.b))return false;q.mix=(b.mixA*a.a+b.mixB*a.b+b.salt)%b.mod;if(q.mix!=a.out||(q.mix!=b.allowed&&q.mix!=(b.allowed+1)%b.mod))return false;}
 else if(a.type==1){if(q.weight>=0||a.a>=a.b||!b.stones.count(a.a)||!b.stones.count(a.b))return false;q.weight=a.a+a.b;q.product=a.a*a.b;if(q.weight!=a.out||q.weight!=b.targetWeight)return false;}
 else if(a.type==2){if(q.mix<0||q.weight!=b.targetWeight||q.seal>=0||a.a!=q.mix||a.b!=q.product)return false;q.seal=(q.mix+b.relayMultiplier*q.product+b.salt)%b.mod;if(q.seal!=a.out||q.seal!=b.portal)return false;}
 else return false;
 if(q<a.result||a.result<q)return false;n=q;return true;
}
static bool settled(const ri::Sample&s){return s.state.swing<0&&s.state.feet[0].planted&&s.state.feet[1].planted&&s.state.velocity.flat()<.023;}
static bool padContact(const ri::Sample&s,P p){if(!settled(s)||(s.state.root-p).flat()>.49)return false;for(auto f:s.state.feet)if(fabs(f.p.x-p.x)>.65||fabs(f.p.z-p.z)>.65)return false;return true;}
struct RoomNav {
 PuzzleWorld&w;unsigned who;ri::Floor floor;std::function<float(V)>field;ri::GroundControl policy;std::unique_ptr<BalanceWalker> walker;Planner planner;P target{};bool parking=false;int chosen=-1,stable=0;unsigned seen=0;bool docked=false;
 RoomNav(PuzzleWorld&x,unsigned r):w(x),who(r){floor=[&](double x,double z){return w.geo.floor(x,z);};field=[&](V p){return float(floor(p.x,p.z));};policy.expected=floor;walker=std::make_unique<BalanceWalker>(r,r%2,floor,policy,field);}
 void select(std::ostream*log=nullptr){
  P p=walker->sample().state.root;double best=1e9;int next=-1;
  // Camera-independent symbolic visibility: only station silhouettes inside
  // distance range are available; semantics never leak before actual contact.
  for(int i=0;i<(int)w.stations.size();i++)if(!(seen&(1u<<i))){P q=w.stations[i].pad;double d=(q-p).flat();if(q.z>p.z-.25&&d<2.65&&d<best){best=d;next=i;}}
  if(next>=0){target=w.stations[next].pad;chosen=next;if(log)*log<<"SELECT visible uninspected silhouette "<<next<<" range "<<best<<'\n';}
  else {
   // Unknown-area exploration toward the externally supplied exit direction.
   if(p.z<w.dock.z-2.7){target={0,0,std::min(w.dock.z-1.6,p.z+1.25)};chosen=-2;if(log)*log<<"EXPLORE forward unseen region\n";}
   else{target=w.dock;chosen=5;if(log)*log<<"SELECT work console from known exit approach\n";}
  }
  parking=false;stable=0;assert(planner.replan(w.geo,p,target));
 }
 int step(std::ostream*log=nullptr){
  if(chosen<0&&chosen!=-2)select(log);
  auto s=walker->sample().state;P p=s.root;
  if(chosen>=0&&chosen!=5&&fabs(p.x-target.x)<.45&&p.z>target.z-.32)parking=true;
  P desire=parking?P{}:planner.command(w.geo,p,target);walker->step({desire},1./60.);auto now=walker->sample().state;
  if(chosen==-2){if((now.root-target).flat()<.20){select(log);}return -1;}
  bool on=chosen==5?(now.root-target).flat()<.25&&settled(walker->sample()):padContact(walker->sample(),target);
  if(on)stable++;else stable=0;
  if(stable>=20){int result=chosen;if(chosen==5){docked=true;return 5;}seen|=1u<<chosen;select(log);return result;}
  return -1;
 }
};
static work011::Station fitStation(PuzzleWorld&w,unsigned who){
 RoomNav n(w,who);for(int t=0;t<2400;t++){int event=n.step();if(event==5){auto p=n.walker->pose();fprintf(stderr,"console prefit tick%d root %.5f %.5f seen%x rejected%llu\n",t,p.root.x,p.root.z,n.seen,(unsigned long long)n.walker->rejected);return work011::fixture(p,who,w.variant==1);}}
 throw std::runtime_error("console prefit failed");
}
struct Solid{V c,half,r,f,col;};
static std::vector<Solid> solidScene(PuzzleWorld&w,const work011::Station&st,V token,bool key){
 std::vector<Solid>out;
 auto add=[&](V c,V h,V r,V f,V col){out.push_back({c,h,r,f,col});};
 for(auto b:w.geo.objects)add({float(b.x),float(b.h*.5),float(b.z)},{float(b.hx),float(b.h*.5),float(b.hz)},{1,0,0},{0,0,1},{72,99,111});
 for(int sg:{-1,1})add({sg*(1.36f+w.withdraw),.68f,14.05f},{1.35f,.68f,.06f},{1,0,0},{0,0,1},{104,77,146});
 V shift={w.withdraw*.62f,0,0},c=(st.start+st.dest)*.5f-Y*(st.half.y+.022f)+shift;float hh=(c.y-.022f)*.5f;
 add(c,{.47f,.022f,.155f},st.right,st.forward,{118,129,138});add(c-Y*.053f,{.425f,.025f,.10f},st.right,st.forward,{61,79,92});
 for(float x:{-.405f,.405f})for(float z:{-.10f,.10f})add(c+st.right*x+st.forward*z-Y*(hh+.022f),{.019f,hh,.019f},st.right,st.forward,{66,80,94});
 if(key)add(token+shift,st.half,st.right,st.forward,{152,113,76});return out;
}
struct Auditor {
 std::unique_ptr<Park>pk=std::make_unique<Park>();std::unique_ptr<Frame>f=std::make_unique<Frame>(*pk,Frame::DistrictProbeTag{});std::vector<V>pts;
 uint64_t poses=0,verts=0,overlap=0,handSamples=0,handOK=0,padShoe=0,padOK=0;double maxPen=0,maxHandGap=0,maxPadGap=0;bool contact[2]{false,false};TaskBoxScan scan;
 bool inspect(PuzzleWorld&w,const work011::Station&st,V token,const teef_char::BodyPose&p,unsigned who,int tick,bool task){
  using namespace teef_human;f->eye=p.root+V{1,1,2};pts.clear();taskSurfaceAudit=&pts;contactAuditOnly=true;draw(*f,p,who,true);taskSurfaceAudit=nullptr;contactAuditOnly=false;
  if(!groundAudit.valid||pts.size()!=population[who].lod[0].v.size())return false;poses++;verts+=pts.size();
  int idx=0;for(auto b:solidScene(w,st,token,true)){
   V lo{1e8f,1e8f,1e8f},hi{-1e8f,-1e8f,-1e8f};
   for(auto v:pts){V q=v-b.c,l{q.dot(b.r),q.y,q.dot(b.f)};lo={std::min(lo.x,l.x),std::min(lo.y,l.y),std::min(lo.z,l.z)};hi={std::max(hi.x,l.x),std::max(hi.y,l.y),std::max(hi.z,l.z)};double hit=std::min({b.half.x-fabsf(l.x),b.half.y-fabsf(l.y),b.half.z-fabsf(l.z)});maxPen=std::max(maxPen,hit);if(hit>.0001){overlap++;fprintf(stderr,"mesh collision tick%d solid%d pen%.6f\n",tick,idx,hit);return false;}}
   if(lo.x<b.half.x&&hi.x>-b.half.x&&lo.y<b.half.y&&hi.y>-b.half.y&&lo.z<b.half.z&&hi.z>-b.half.z){scan.margin=.0001f;auto before=scan.hit;scan.test(pts,population[who].lod[0],b.c,b.r,b.f,b.half);if(scan.hit!=before){fprintf(stderr,"triangle collision tick%d solid%d\n",tick,idx);return false;}}
   idx++;
  }
  contact[0]=contact[1]=false;
  if(task){auto&cache=taskPoseCache().goal[who][0];for(int k=0;k<2;k++){double gap=1e9;for(auto id:cache[k].use){V q=pts[id]-p.workCentre;float x=q.dot(p.workRight),y=q.y,z=q.dot(p.workForward);if(fabsf(y)<=p.workHalf.y&&fabsf(z)<=p.workHalf.z)gap=std::min(gap,(k?1.:-1.)*x-p.workHalf.x);}contact[k]=fabs(gap)<.004;if(p.workAim[k]>.9999f){handSamples++;handOK+=contact[k];maxHandGap=std::max(maxHandGap,fabs(gap));if(!contact[k])return false;}}}
  return true;
 }
 bool pad(P p){for(int k=0;k<2;k++){double gap=1e9;for(auto v:teef_human::emittedShoe[k])if(fabs(v.x-p.x)<.65&&fabs(v.z-p.z)<.65)gap=std::min(gap,double(fabsf(v.y)));padShoe++;padOK+=gap<.004;maxPadGap=std::max(maxPadGap,gap);if(gap>=.004)return false;}return true;}
};
struct Screen{
 std::unique_ptr<Park>pk=std::make_unique<Park>();std::unique_ptr<Frame>f=std::make_unique<Frame>(*pk,Frame::DistrictProbeTag{});uint64_t rays=0,samples=0;
 Screen(){f->resolution(1);f->useLuminar=true;assert(f->enableHumanTexmat(true));}
 void paint(PuzzleWorld&w,const work011::Station&st,V token,const teef_char::BodyPose&p,unsigned who,unsigned seen,int phase,std::vector<unsigned char>&rgb){
  f->tris.clear();for(auto&b:f->bins)b.clear();f->image.assign(f->width*f->height,pack({46,56,72}));f->depth.assign(f->image.size(),0);f->texmatShaded.fill(0);for(auto&b:f->humanSamples)b.fill(0);for(auto&b:f->humanLayerReads)b.fill(0);
  V focus=p.root+V{0,.73f,.6f};V eye={2.8f,2.3f,2.5f};if(phase==1){focus=p.root+V{0,.94f,.15f};eye={2.4f,.70f,-.25f};}
  f->eye=focus+eye;f->forward=(focus-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=900;f->cy=360;
  f->brixtonMode=false;f->useCharacterShadows=false;f->fogRamp=0;f->wet=0;f->t=12.f;f->regionalLights={{focus+V{2,3,1},7.f}};
  f->meshCollect=true;f->meshReceive=true;f->meshReceiverTex=Frame::DIESEL_FIRST;f->meshLight.begin();
  for(int z=-2;z<64;z++)for(int x=-10;x<10;x++){float X=x*.25f,Z=z*.25f;V col=((z+x)&1)?V{100,106,121}:V{89,95,110};f->face({X,0,Z},{X+.25f,0,Z},{X+.25f,0,Z+.25f},{X,0,Z+.25f},col,Frame::DIESEL_FIRST);}
  for(int z=-2;z<64;z++){float Z=z*.25f;f->box({-2.43f,.42f,Z},{.07f,0,0},Y*.42f,{0,0,.125f},{56,62,84});f->box({2.43f,.06f,Z},{.07f,0,0},Y*.06f,{0,0,.125f},{56,62,84});}
  for(auto b:solidScene(w,st,token,!p.workTask))f->box(b.c,b.r*b.half.x,Y*b.half.y,b.f*b.half.z,b.col);
  for(int i=0;i<5;i++){
   auto s=w.stations[i];V c{float(s.pad.x),.0003f,float(s.pad.z)},r{.65f,0,0},z{0,0,.65f};f->face(c-r-z,c+r-z,c+r+z,c-r+z,(seen&(1u<<i))?V{61,139,106}:V{66,117,143});
   for(int k=0;k<3;k++){Fact a=s.facts[k];float x=k<2?-1.65f:1.65f,z0=float(s.pad.z)+(k==0?-.20f:k==1?.18f:0.f);V col;
    if(a.kind==Chip){static V cs[7]={{180,180,180},{211,121,71},{94,171,213},{180,180,180},{196,94,174},{180,180,180},{87,178,126}};col=cs[a.a];}
    else if(a.kind==Stone)col={130+float(a.a*9),123,94};
    else if(a.kind==Inert)col={111,114,119};else if(a.kind>=Mixer&&a.kind<=Relay)col={124,103,182};else col={207,178,89};
    float h=a.kind==Stone?.07f+.012f*a.a:.08f;f->box({x,.65f+h,z0},{.085f,0,0},Y*h,{0,0,.075f},col);
    // Painted symbolic bars identify separate objects; they do not encode any
    // real-world locking or security mechanism.
    for(int n=0;n<std::max(1,std::min(6,a.a));n++){float dx=float(n)*.023f-.065f;f->box({x+dx,.65f+2*h+.002f,z0},{.008f,0,0},Y*.002f,{0,0,.045f},{40,54,62});}
   }
  }
  V exit{0,.0004f,float(w.exit.z)};f->face(exit+V{-.55f,0,-.40f},exit+V{.55f,0,-.40f},exit+V{.55f,0,.40f},exit+V{-.55f,0,.40f},w.open?V{69,192,119}:V{104,77,146});
  teef_human::draw(*f,p,who,true);assert(teef_human::groundAudit.valid);f->meshCollect=false;assert(f->meshLight.build());assert(f->meshLight.bake(p.root+V{1.8f,4.1f,1},7.f,p.root.x-4,p.root.z-4,8.f,0.f,[](int tex,float u,float v){return !teef_human::surface(tex)||(teef_human::sample(tex,u,v)>>24)>=102;}));rays+=f->meshLight.stats.rays;f->raster();for(auto&b:f->humanSamples)for(auto x:b)samples+=x;
  for(size_t i=0;i<f->image.size();i++){auto a=f->image[i];rgb[3*i]=a;rgb[3*i+1]=a>>8;rgb[3*i+2]=a>>16;}
 }
};
int main(int argc,char**argv){
 assert(teef_human::load());int variant=argc>1?atoi(argv[1]):0,who=argc>2?atoi(argv[2]):8;bool media=argc>3;
 PuzzleWorld world(variant);auto st=fitStation(world,who);RoomNav nav(world,who);Belief belief;SearchStats stats;std::vector<Action>plan;std::ofstream log("planner.log"),trace("trace.csv"),framesLog("frames.csv");
 trace<<std::setprecision(9)<<"tick,phase,x,z,steps,seen,chip_count,stone_count,action,stage,aim0,aim1,contact0,contact1,keyx,keyy,keyz,mix,weight,product,seal,gate,rejected\n";
 framesLog<<"frame,tick,phase,seen,action,stage,mix,weight,seal\n";
 log<<"EXIT GOAL supplied; semantic belief initially unknown; variant "<<variant<<"\n";
 std::unique_ptr<work011::Task>task;work011::Station active=st;NodeState puzzle{};V token=st.start;Auditor audit;
 int phase=0,action=0,stage=-1,inspectCount=0,frames=0,gateTick=-1,finishTick=-1,blockedTick=-1;bool priorContact=false,success=false;double maxDelta=0,maxSlip=0;auto old=nav.walker->sample().state;
 std::unique_ptr<Screen>screen;if(media)screen=std::make_unique<Screen>();FILE*pipe=nullptr;std::vector<unsigned char>rgb;if(media){rgb.resize(1280*720*3);pipe=popen("ffmpeg -v error -y -f rawvideo -pix_fmt rgb24 -s 1280x720 -r 24 -i - -vf \"drawbox=x=0:y=0:w=iw:h=49:c=0x18292c:t=fill,drawtext=text='RUGID / SYMBOLIC ESCAPE ROOM':fontsize=22:x=26:y=12:fontcolor=white,drawtext=text='NATIVE MOVEMENT / OBSERVED-STATE SEARCH':fontsize=15:x=855:y=18:fontcolor=0xabddcf\" -an -c:v libx264 -pix_fmt yuv420p -preset fast -crf 26 -threads 2 -movflags +faststart Puzzle-Room.mp4","w");assert(pipe);}
 for(int t=0;t<4300;t++){
  int event=-1;auto state=nav.walker->sample().state;
  if(phase==0)event=nav.step(&log);
  else if(phase==3)nav.walker->step({nav.planner.command(world.geo,state.root,world.exit)},1./60.);
  else nav.walker->step({},1./60.);
  state=nav.walker->sample().state;auto pose=nav.walker->pose();stage=-1;
  if(phase==1){
   auto ss=task->state().stage;auto ev=ss==work011::Stage::Rest?work011::Event::Take:((ss==work011::Stage::Hold&&priorContact)?work011::Event::Place:work011::Event::Tick);
   if(ev==work011::Event::Place)log<<"PHYSICAL confirm transfer admitted at "<<t<<" both sources acquired\n";
   if(!task->step(ev,1./60.,pose)){fprintf(stderr,"physical task rejected tick%d action%d\n",t,action);break;}
   pose=task->pose();token=pose.workCentre;stage=int(task->state().stage);
  }
  if(phase==2){world.withdraw=std::min(2.75f,world.withdraw+1.30f/60);if(world.withdraw>=2.75f){world.open=true;phase=3;gateTick=t;assert(nav.planner.replan(world.geo,state.root,world.exit));log<<"PORTAL open after three confirmed observed-state actions tick "<<t<<'\n';}}
  if(!audit.inspect(world,st,token,pose,who,t,phase==1))break;
  if(phase==0&&event>=0&&event<5){
   auto&obj=world.stations[event];if(!audit.pad(obj.pad))break;inspectCount++;belief.seen|=(1u<<event);
   log<<"OBSERVE station "<<event<<" tick "<<t<<" native supported pad\n";
   for(auto f:obj.facts){belief.observe(f);log<<"  FACT "<<kindName(f.kind)<<" "<<f.a<<" "<<f.b<<'\n';}
   SearchStats p;auto candidate=solve(belief,log,p);stats.attempts+=p.attempts;stats.rejected+=p.rejected;stats.expanded+=p.expanded;stats.visited+=p.visited;
   if(!candidate.empty())plan=candidate;
  }
  if(phase==0&&event==5){if(!audit.pad(world.dock))break;log<<"DOCK tick "<<t<<" discovered "<<inspectCount<<" stations\n";SearchStats p;plan=solve(belief,log,p);stats.attempts+=p.attempts;stats.rejected+=p.rejected;stats.expanded+=p.expanded;stats.visited+=p.visited;
   if(plan.empty()){phase=4;blockedTick=t;log<<"HOLD: no observed-state plan, portal remains closed\n";}
   else {task=std::make_unique<work011::Task>(who,active,pose);phase=1;log<<"EXECUTE first planned action by actual confirmation-block transfer\n";}
  }
  if(phase==1&&task&&stage>=0){priorContact=audit.contact[0]&&audit.contact[1]&&pose.workAim[0]>=.9999f&&pose.workAim[1]>=.9999f;
   if(task->state().stage==work011::Stage::Done){auto a=plan[action];assert((token-active.dest).length()<.00001f&&!task->state().latched[0]&&!task->state().latched[1]);if(!commitObserved(belief,puzzle,a)){fprintf(stderr,"observed-state transition invalid\n");return 3;}log<<"COMMIT symbolic action "<<action<<" type "<<a.type<<" args "<<a.a<<","<<a.b<<" out "<<a.out<<" tick "<<t<<" physical transfer and release verified\n";action++;priorContact=false;
    if(action==(int)plan.size()){assert(puzzle.seal==belief.portal);phase=2;log<<"INTERLOCK enabled observed target glyph "<<puzzle.seal<<"\n";}
    else {std::swap(active.start,active.dest);auto base=nav.walker->pose();task=std::make_unique<work011::Task>(who,active,base);log<<"EXECUTE next planned action, reverse same physical confirmation block without reset or teleport\n";}
   }
  }
  maxDelta=std::max(maxDelta,(state.root-old.root).len());for(int k=0;k<2;k++)if(old.feet[k].planted&&state.feet[k].planted)maxSlip=std::max(maxSlip,(old.feet[k].p-state.feet[k].p).len());old=state;
  if(media&&(phase==1?t%5==0:t%8==0)){screen->paint(world,st,token,pose,who,belief.seen,phase,rgb);assert(fwrite(rgb.data(),1,rgb.size(),pipe)==rgb.size());framesLog<<frames<<','<<t<<','<<phase<<','<<belief.seen<<','<<action<<','<<stage<<','<<puzzle.mix<<','<<puzzle.weight<<','<<puzzle.seal<<'\n';frames++;}
  trace<<t<<','<<phase<<','<<state.root.x<<','<<state.root.z<<','<<state.steps<<','<<belief.seen<<','<<belief.chips.size()<<','<<belief.stones.size()<<','<<action<<','<<stage<<','<<pose.workAim[0]<<','<<pose.workAim[1]<<','<<audit.contact[0]<<','<<audit.contact[1]<<','<<token.x<<','<<token.y<<','<<token.z<<','<<puzzle.mix<<','<<puzzle.weight<<','<<puzzle.product<<','<<puzzle.seal<<','<<world.withdraw<<','<<nav.walker->rejected<<'\n';
  if(phase==3&&(state.root-world.exit).flat()<.18&&settled(nav.walker->sample())){if(finishTick<0)finishTick=t;if(t-finishTick>45){success=true;break;}}
  if(phase==4&&t-blockedTick>60)break;
  if(t%300==0)fprintf(stderr,"tick%d phase%d x%.3f z%.3f seen%x action%d reject%llu\n",t,phase,state.root.x,state.root.z,belief.seen,action,(unsigned long long)nav.walker->rejected);
 }
 if(pipe)assert(pclose(pipe)==0);auto s=nav.walker->sample().state;printf("success=%d variant=%d who=%d stations=%d known_chips=%zu known_stones=%zu plan_size=%zu actions=%d target=%d seal=%d blocked_tick=%d gate_tick=%d finish_tick=%d root=(%.5f,%.5f) attempted=%d rejected_candidates=%d expanded=%d visited=%d rejected_native=%llu steps=%llu poses=%llu vertices=%llu penetration=%.9f overlap=%llu triangles=%llu inward_hits=%llu hand_samples=%llu hand_valid=%llu hand_gap=%.9f pad_samples=%llu pad_valid=%llu pad_gap=%.9f planted_drift=%.9f max_tick_root_delta=%.9f frames=%d texmat=%llu luminar=%llu\n",success,variant,who,inspectCount,belief.chips.size(),belief.stones.size(),plan.size(),action,belief.portal,puzzle.seal,blockedTick,gateTick,finishTick,s.root.x,s.root.z,stats.attempts,stats.rejected,stats.expanded,stats.visited,(unsigned long long)nav.walker->rejected,(unsigned long long)s.steps,(unsigned long long)audit.poses,(unsigned long long)audit.verts,audit.maxPen,(unsigned long long)audit.overlap,(unsigned long long)audit.scan.total,(unsigned long long)audit.scan.hit,(unsigned long long)audit.handSamples,(unsigned long long)audit.handOK,audit.maxHandGap,(unsigned long long)audit.padShoe,(unsigned long long)audit.padOK,audit.maxPadGap,maxSlip,maxDelta,frames,(unsigned long long)(screen?screen->samples:0),(unsigned long long)(screen?screen->rays:0));
 bool good=variant==2?phase==4&&blockedTick>=0&&!world.open&&action==0:success&&world.open&&action==3&&puzzle.seal==belief.portal;
 return !(good&&inspectCount==5&&!nav.walker->rejected&&!audit.overlap&&!audit.scan.hit&&audit.handOK==audit.handSamples&&audit.padOK==audit.padShoe);
}
