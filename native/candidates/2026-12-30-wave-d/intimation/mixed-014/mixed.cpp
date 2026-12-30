#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-sensory.hpp"
#include "work-task.hpp"
#include "collision.hpp"
#include <cstring>
#include <cassert>
#include <queue>
#include <fstream>
#include <iomanip>
#include <cstdio>
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
using ri::P;
struct Box {double x,z,hx,hz,h;};
struct World {
 std::vector<Box> objects;bool open=false;float retract=0;
 World(int variant){objects={{-.62,2.7,.47,.20,.70},{variant==1?-.66:.66,13.9,.48,.20,.85}};}
 static double smooth(double t){t=ri::clamp(t,0,1);return t*t*(3-2*t);}
 double deckHalf(double z) const {double up=smooth((z-4.0)/.85)-smooth((z-6.45)/.75),down=smooth((z-9.55)/.75)-smooth((z-11.75)/.80);return 2.6-1.75*std::max(up,down);}
 double terrain(double x,double z) const {return .46*(smooth((z-3.4)/3.8)-smooth((z-9.3)/4.0))*(1-smooth((fabs(x)-deckHalf(z))/.20));}
 double floor(double x,double z) const {double y=terrain(x,z);for(auto b:objects)if(fabs(x-b.x)<=b.hx&&fabs(z-b.z)<=b.hz)y=std::max(y,b.h+terrain(b.x,b.z));return y;}
 double distance(P p,Box b)const{return hypot(std::max(0.,fabs(p.x-b.x)-b.hx),std::max(0.,fabs(p.z-b.z)-b.hz));}
 bool free(P p,double r=.72)const{if(fabs(p.x)>std::min(2.6,deckHalf(p.z)-.30)||p.z<-.6||p.z>16.8)return false;for(auto b:objects)if(distance(p,b)<r)return false;return true;}
 bool line(P p,P q,double r=.72)const{int n=std::max(1,int(ceil((q-p).flat()/.035)));for(int i=0;i<=n;i++)if(!free(ri::lerp(p,q,double(i)/n),r))return false;return true;}
};
struct Planner{
 std::vector<P> route;int plans=0;double length=0;
 bool replan(World&w,P start,P goal){
  // Forward lattice: each edge advances longitudinally and has limited lateral slope.
  // Costs depend on geometry, route length, and curvature; no authored waypoints.
  constexpr int NX=27;constexpr double dx=.20,dz=.40;
  double span=goal.z-start.z;if(span<.1){route={goal};return true;}
  int layers=int(ceil(span/dz));double step=span/layers;
  constexpr int K=3,NS=NX*K;std::vector<std::array<double,NS>> costs(layers+1);
  std::vector<std::array<int,NS>> par(layers+1);for(auto&v:costs)v.fill(1e9);for(auto&v:par)v.fill(-1);
  auto pt=[&](int n,int j){return P{-2.6+.2*j,0,start.z+step*n};};
  for(int j=0;j<NX;j++){auto q=pt(1,j);double delta=q.x-start.x;if(fabs(delta)>.24||!w.line(start,q,.72))continue;int k=delta<-.07?0:delta>.07?2:1;costs[1][j*K+k]=(q-start).flat()+.06*fabs(q.x);}
  for(int n=1;n<layers;n++)for(int j=0;j<NX;j++)for(int k=0;k<K;k++){int u=j*K+k;if(costs[n][u]>=1e8)continue;
   for(int d=-1;d<=1;d++){int m=j+d,h=d+1;if(m<0||m>=NX)continue;auto q=pt(n+1,m),p=pt(n,j);if(!w.line(p,q,.72))continue;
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
struct Solid{V c,half,right,forward;V colour;};
std::vector<Solid> solids(World&w,const work011::Station&st,V key,bool includeKey){
 std::vector<Solid> out;
 auto add=[&](V c,V half,V r,V f,V col){out.push_back({c,half,r,f,col});};
 for(auto b:w.objects)add({float(b.x),float(w.terrain(b.x,b.z)+b.h/2),float(b.z)},{float(b.hx),float(b.h/2),float(b.hz)}, {1,0,0},{0,0,1},{41,105,142});
 // Two driven side-sliding panels are an illustrative gate mechanism.
 for(int sg:{-1,1})add({sg*(1.40f+w.retract),float(w.terrain(0,8.95)+.65),8.95f},{1.39f,.65f,.07f},{1,0,0},{0,0,1},{135,86,45});
 // The platform console retracts alongside the right panel after the block
 // is placed; until then it has a stationary tabletop and four real supports.
 V motion={w.retract*.66f,0,0},c=(st.start+st.dest)*.5f-Y*(st.half.y+.022f)+motion;
 auto baseY=float(w.terrain(c.x,c.z));float hh=(c.y-.022f-baseY)*.5f;
 add(c,{.47f,.022f,.155f},st.right,st.forward,{105,131,124});
 add(c-Y*.053f,{.425f,.025f,.10f},st.right,st.forward,{73,91,94});
 for(float x:{-.405f,.405f})for(float z:{-.10f,.10f})add(c+st.right*x+st.forward*z-Y*(hh+.022f),{.019f,hh,.019f},st.right,st.forward,{65,88,90});
 if(includeKey)add(key+motion,st.half,st.right,st.forward,{152,113,76});
 return out;
}
struct Audit {
 uint64_t poses=0,verts=0,overlap=0,taskContact=0,held=0;TaskBoxScan scan;double supportEdge=100;
 double maxPen=0,maxGap=0,minGround=1e9,slip=0,maxLen=0;
 int lastBad=-1; double pen=0,handGap[2]{0,0}; bool contact[2]{false,false};
 std::unique_ptr<Park> pk=std::make_unique<Park>();std::unique_ptr<Frame> f=std::make_unique<Frame>(*pk,Frame::DistrictProbeTag{});
 std::vector<V> pts;
 bool sample(World&w,const work011::Station&st,const teef_char::BodyPose&p,V key,unsigned who,int tick,int lod,bool checkTask){
  using namespace teef_human;
  f->eye=p.root+V{1,1,lod==0?2.f:lod==1?18.f:40.f};contactAuditOnly=true;pts.clear();taskSurfaceAudit=&pts;draw(*f,p,who,true);taskSurfaceAudit=nullptr;contactAuditOnly=false;
  if(!groundAudit.valid){fprintf(stderr,"bad ground at %d lod%d\n",tick,lod);return false;}
  auto&mesh=population[who].lod[lod];if(pts.size()!=mesh.v.size())return false;
  poses++;verts+=pts.size();minGround=std::min(minGround,double(std::min(groundAudit.minGap[0],groundAudit.minGap[1])));
  maxLen=std::max(maxLen,walkAudit.maxLengthError);
  pen=0;int i=0; scan.margin=.0001f;
  for(auto b:solids(w,st,key,true)){
   // Every emitted skinned vertex is tested against actual oriented geometry.
   // Triangle crossing is additionally audited on the key when the body is
   // manipulating it; no claim of a continuous-time general collision solver.
   V lo{1e8f,1e8f,1e8f},hi{-1e8f,-1e8f,-1e8f};
   for(auto v:pts){V q=v-b.c,local{q.dot(b.right),q.y,q.dot(b.forward)};lo={std::min(lo.x,local.x),std::min(lo.y,local.y),std::min(lo.z,local.z)};hi={std::max(hi.x,local.x),std::max(hi.y,local.y),std::max(hi.z,local.z)};float hit=std::min({b.half.x-fabsf(local.x),b.half.y-fabsf(local.y),b.half.z-fabsf(local.z)});if(hit>.0001f){overlap++;lastBad=i;}pen=std::max(pen,double(hit));}
   if(lo.x<b.half.x&&hi.x>-b.half.x&&lo.y<b.half.y&&hi.y>-b.half.y&&lo.z<b.half.z&&hi.z>-b.half.z){auto prior=scan.hit;scan.test(pts,mesh,b.c,b.right,b.forward,b.half);if(scan.hit>prior)lastBad=i;}
   i++;
  }
  if(p.workTask&&checkTask){
   auto&cache=taskPoseCache().goal[who][lod];for(int k=0;k<2;k++){double gap=1e9;for(auto id:cache[k].use){V q=pts[id]-p.workCentre;double x=q.dot(st.right),y=q.y,z=q.dot(st.forward);if(fabs(y)<=st.half.y&&fabs(z)<=st.half.z)gap=std::min(gap,(k?1.:-1.)*x-st.half.x);}handGap[k]=gap;contact[k]=fabs(gap)<.004;
    if(p.workAim[k]>.9999f){taskContact++;maxGap=std::max(maxGap,fabs(gap));held+=contact[k];}
   }
  }
  for(int k=0;k<2;k++)for(auto v:emittedShoe[k])if(w.terrain(0,v.z)>.10&&w.deckHalf(v.z)<1.0)supportEdge=std::min(supportEdge,w.deckHalf(v.z)-fabs(v.x));
  maxPen=std::max(maxPen,pen);return true;
 }
};
static bool still(const ri::Sample&s){return s.state.swing<0&&s.state.feet[0].planted&&s.state.feet[1].planted&&s.state.velocity.flat()<.02;}
static P dock{0,0,7.95},finish{0,0,16.05};
work011::Station fitStation(World&w,unsigned who,int variant){
 ri::Floor floor=[&](double x,double z){return w.floor(x,z);};std::function<float(V)>field=[&](V p){return float(floor(p.x,p.z));};ri::GroundControl pol;pol.expected=floor;BalanceWalker a(who,who%2,floor,pol,field);Planner plan;assert(plan.replan(w,a.sample().state.root,dock));
 int stable=0;for(int t=0;t<2000;t++){
  auto p=a.sample().state.root;P u=plan.command(w,p,dock);a.step({u},1./60.);
  if((a.sample().state.root-dock).flat()<.25&&still(a.sample()))stable++;else stable=0;
  if(stable>=20){
   auto b=a.pose();auto st=work011::fixture(b,who,variant==1);fprintf(stderr,"fit dock tick %d root %.4f %.4f %.4f shoulder %.4f baseYaw %.4f console %.3f %.3f %.3f reject %llu\n",t,b.root.x,b.root.y,b.root.z,b.arms[0][0].y,a.sample().state.yaw,st.start.x,st.start.y,st.start.z,(unsigned long long)a.rejected);
   return st;
  }
 }
 throw std::runtime_error("dock fit did not settle");
}
struct Screen{
 std::unique_ptr<Park> pk=std::make_unique<Park>();std::unique_ptr<Frame> f=std::make_unique<Frame>(*pk,Frame::DistrictProbeTag{});uint64_t rays=0,samples=0,hits=0;
 Screen(){f->resolution(1);f->useLuminar=true;assert(f->enableHumanTexmat(true));}
 void render(World&w,const work011::Station&st,const teef_char::BodyPose&p,V key,unsigned who,int phase,std::vector<unsigned char>&rgb){
  f->tris.clear();for(auto&b:f->bins)b.clear();f->image.assign(f->width*f->height,pack({53,66,74}));f->depth.assign(f->image.size(),0);f->texmatShaded.fill(0);for(auto&b:f->humanSamples)b.fill(0);for(auto&b:f->humanLayerReads)b.fill(0);
  // Tracking perspective offers a closer three-quarter view as the character manipulates the key.
  V focus=p.root+V{0,.72f,.65f};V eyeOffset={3.35f,2.50f,3.2f};
  if(phase==1){focus=p.root+V{0,.97f,.18f};eyeOffset={2.35f,.63f,-.18f};}
  f->eye=focus+eyeOffset;f->forward=(focus-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=930;f->cy=360;
  f->brixtonMode=false;f->useCharacterShadows=false;f->fogRamp=0;f->wet=0;f->t=12.f;f->regionalLights={{focus+V{2,3,1},7.f}};
  f->meshCollect=true;f->meshReceive=true;f->meshReceiverTex=Frame::DIESEL_FIRST;f->meshLight.begin();
  // Elevated deck height evaluated by the same runtime floor field used for footholds.
  for(int zi=-4;zi<84;zi++)for(int xi=-13;xi<13;xi++){float X=xi*.20f,Z=zi*.20f;auto v=[&](double a,double b){return V{float(a),float(w.terrain(a,b)),float(b)};};V col=((zi+xi)&1)?V{84,95,95}:V{91,101,101};if(Z>3.45&&Z<13.35)col= (zi+xi)&1?V{94,104,91}:V{104,113,99};f->face(v(X,Z),v(X+.2,Z),v(X+.2,Z+.2),v(X,Z+.2),col,Frame::DIESEL_FIRST);}
  for(float x:{-2.6f,2.6f})for(int zi=-4;zi<84;zi++){float z=zi*.2f,z1=z+.2f;float h=w.terrain(x,z),h1=w.terrain(x,z1);f->face({x,-.13f,z},{x,-.13f,z1},{x,h1,z1},{x,h,z},{55,69,73});}
  // Painted lane markers, destination pad and transfer socket are flush with their support surfaces.
  for(float z=.4;z<15.7;z+=.8)for(float x:{-2.3f,2.3f}){float yy=w.terrain(x,z)+.003f,y1=w.terrain(x,z+.35f)+.003f;f->face({x-.03f,yy,z},{x+.03f,yy,z},{x+.03f,y1,z+.35f},{x-.03f,y1,z+.35f},{172,190,183});}
  for(auto b:solids(w,st,key,!p.workTask))f->box(b.c,b.right*b.half.x,Y*b.half.y,b.forward*b.half.z,b.colour);
  V socket=st.dest+V{w.retract*.66f,0,0}-Y*(st.half.y-.001f);V r=st.right*(st.half.x+.025f),fw=st.forward*(st.half.z+.012f);
  f->face(socket-r-fw,socket+r-fw,socket+r+fw,socket-r+fw,{67,190,130});
  f->box({0,float(w.terrain(0,finish.z)+.015),float(finish.z)},{.34f,0,0},Y*.015f,{0,0,.20f},{64,184,119});
  teef_human::draw(*f,p,who,true);assert(teef_human::groundAudit.valid);f->meshCollect=false;assert(f->meshLight.build());assert(f->meshLight.bake(p.root+V{1.7f,4.1f,1},7.f,p.root.x-4,p.root.z-4,8.f,0.f,[](int tex,float u,float v){return !teef_human::surface(tex)||(teef_human::sample(tex,u,v)>>24)>=102;}));rays+=f->meshLight.stats.rays;hits+=f->meshLight.stats.blocked;f->raster();for(auto&b:f->humanSamples)for(auto n:b)samples+=n;
  for(size_t i=0;i<f->image.size();i++){auto a=f->image[i];rgb[3*i]=a;rgb[3*i+1]=a>>8;rgb[3*i+2]=a>>16;}
 }
};
int main(int argc,char**argv){
 assert(teef_human::load());int variant=argc>1?atoi(argv[1]):0,who=argc>2?atoi(argv[2]):8;bool media=argc>3;int auditLod=getenv("MIXED_LOD")?atoi(getenv("MIXED_LOD")):0;bool inhibit=getenv("MIXED_SUPPRESS_CONTACT")!=nullptr;if(auditLod<0||auditLod>2)return 2;
 World world(variant);work011::Station st=fitStation(world,who,variant);ri::Floor floor=[&](double x,double z){return world.floor(x,z);};std::function<float(V)> field=[&](V p){return float(floor(p.x,p.z));};ri::GroundControl policy;policy.expected=floor;BalanceWalker walker(who,who%2,floor,policy,field);
 Planner plan;assert(plan.replan(world,walker.sample().state.root,dock));
 std::unique_ptr<work011::Task> task;V key=st.start;Audit audit;
 std::ofstream csv("trace-"+std::to_string(variant)+"-"+std::to_string(who)+".csv");csv<<std::setprecision(9)<<"tick,phase,task_stage,x,y,z,root_speed,steps,foot0x,foot0y,foot0z,foot1x,foot1y,foot1z,planted0,planted1,keyx,keyy,keyz,aim0,aim1,contact0,contact1,gap0,gap1,gate_retract,penetration,rejected\n";
 std::unique_ptr<Screen> screen;if(media)screen=std::make_unique<Screen>();FILE*pipe=nullptr;std::vector<unsigned char>rgb;if(media){rgb.resize(1280*720*3);std::string cmd="ffmpeg -v error -y -f rawvideo -pix_fmt rgb24 -s 1280x720 -r 24 -i - -vf \"drawbox=x=0:y=0:w=iw:h=49:c=0x18292c:t=fill,drawtext=text='RUGID / MIXED TRAVERSAL LAB':fontsize=22:x=26:y=12:fontcolor=white,drawtext=text='NATIVE INTIMATION  |  60 HZ SOLVER':fontsize=15:x=910:y=18:fontcolor=0xabddcf\" -an -c:v libx264 -pix_fmt yuv420p -preset fast -crf 24 -threads 2 -movflags +faststart mixed-"+std::to_string(variant)+"-"+std::to_string(who)+".mp4";pipe=popen(cmd.c_str(),"w");assert(pipe);}
 int phase=0,stable=0,doneTick=-1,contactTick=-1,placeTick=-1,unlockTick=-1,openTick=-1,taskStart=-1,frames=0;double maxHeight=0,minX=1e9,maxX=-1e9,maxDelta=0,slip=0;bool priorBoth=false,success=false;auto prev=walker.sample().state;
 for(int t=0;t<3200;t++){
  auto state=walker.sample().state;P desire=phase==0?plan.command(world,state.root,dock):phase==3?plan.command(world,state.root,finish):P{};
  walker.step({desire},1./60.);state=walker.sample().state;auto pose=walker.pose();int stage=-1;
  if(phase==0){
   if((state.root-dock).flat()<.25&&still(walker.sample()))stable++;else stable=0;
   if(stable>=20){task=std::make_unique<work011::Task>(who,st,pose);phase=1;taskStart=t;fprintf(stderr,"task_start %d\n",t);}
  }
  if(phase==1){
   auto ss=task->state().stage;auto event=ss==work011::Stage::Rest?work011::Event::Take:((ss==work011::Stage::Hold&&priorBoth)?work011::Event::Place:work011::Event::Tick);
   if(event==work011::Event::Place){placeTick=t;fprintf(stderr,"place_intent %d, verified prior contacts %d\n",t,priorBoth);}
   if(!task->step(event,1./60.,pose)){fprintf(stderr,"task rejected at %d stage %d\n",t,int(ss));break;}
   pose=task->pose();key=pose.workCentre;stage=int(task->state().stage);
  }
  if(phase==2){world.retract=std::min(2.85f,world.retract+1.25f/60);if(world.retract>=2.85f){world.open=true;phase=3;openTick=t;assert(plan.replan(world,state.root,finish));fprintf(stderr,"gate_open %d\n",t);}}
  bool ok=audit.sample(world,st,pose,key,who,t,auditLod,phase==1);if(!ok)break;
  if(audit.pen>.0001||audit.scan.hit){fprintf(stderr,"geometry pen tick%d phase%d solid%d %.7f\n",t,phase,audit.lastBad,audit.pen);break;}
  if(phase==1){for(int k=0;k<2;k++)if(pose.workAim[k]>.9999f&&!audit.contact[k]){fprintf(stderr,"interlock rejected actual hand surface gap at %d hand %d\n",t,k);return 3;}
   priorBoth=!inhibit&&audit.contact[0]&&audit.contact[1]&&pose.workAim[0]>=.9999f&&pose.workAim[1]>=.9999f;
   if(priorBoth&&contactTick<0){contactTick=t;fprintf(stderr,"source_hand_contacts %d gaps %.9f %.9f\n",t,audit.handGap[0],audit.handGap[1]);}
   if(task->state().stage==work011::Stage::Done){
    if(contactTick<0||placeTick<0||(key-st.dest).length()>.00001f||task->state().latched[0]||task->state().latched[1]){fprintf(stderr,"interlock failed\n");break;}
    phase=2;unlockTick=t;fprintf(stderr,"unlock %d destination reached\n",t);
   }
  }
  maxHeight=std::max(maxHeight,state.root.y);minX=std::min(minX,state.root.x);maxX=std::max(maxX,state.root.x);maxDelta=std::max(maxDelta,(state.root-prev.root).len());
  for(int k=0;k<2;k++)if(state.feet[k].planted&&prev.feet[k].planted)slip=std::max(slip,(state.feet[k].p-prev.feet[k].p).len());
  prev=state;
  csv<<t<<','<<phase<<','<<stage<<','<<state.root.x<<','<<state.root.y<<','<<state.root.z<<','<<state.velocity.flat()<<','<<state.steps<<','<<state.feet[0].p.x<<','<<state.feet[0].p.y<<','<<state.feet[0].p.z<<','<<state.feet[1].p.x<<','<<state.feet[1].p.y<<','<<state.feet[1].p.z<<','<<state.feet[0].planted<<','<<state.feet[1].planted<<','<<key.x<<','<<key.y<<','<<key.z<<','<<pose.workAim[0]<<','<<pose.workAim[1]<<','<<audit.contact[0]<<','<<audit.contact[1]<<','<<audit.handGap[0]<<','<<audit.handGap[1]<<','<<world.retract<<','<<audit.pen<<','<<walker.rejected<<'\n';
  if(media&&(!getenv("MIXED_SECTION_ONLY")||phase==1)&&(t==0||t*24/60!=(t-1)*24/60)){screen->render(world,st,pose,key,who,phase,rgb);assert(fwrite(rgb.data(),1,rgb.size(),pipe)==rgb.size());frames++;}
  if(phase==3&&(state.root-finish).flat()<.17&&still(walker.sample())){if(doneTick<0)doneTick=t;if(t-doneTick>45){success=true;break;}}
  if(inhibit&&phase==1&&task->state().stage==work011::Stage::Hold&&t-taskStart>400)break;
  if(t%300==0)fprintf(stderr,"tick %d phase %d root %.3f %.3f %.3f steps%llu rejected%llu\n",t,phase,state.root.x,state.root.y,state.root.z,(unsigned long long)state.steps,(unsigned long long)walker.rejected);
 }
 if(pipe)assert(pclose(pipe)==0);auto s=walker.sample().state;
 printf("success=%d variant=%d actor=%d dock_tick=%d contact_tick=%d transfer_tick=%d unlock_tick=%d open_tick=%d finish_tick=%d root=(%.5f,%.5f,%.5f) goal_error=%.6f height=%.5f lateral_range=%.5f steps=%llu rejected=%llu blocked=%llu poses=%llu vertices=%llu penetration=%.8f overlap=%llu contact_samples=%llu within4mm=%llu gap=%.9f groundgap=%.9f planted_drift=%.9f segment_error=%.9f max_tick_root_delta=%.7f frames=%d texmat=%llu luminar=%llu occluded=%llu\n",success,variant,who,taskStart,contactTick,placeTick,unlockTick,openTick,doneTick,s.root.x,s.root.y,s.root.z,(s.root-finish).flat(),maxHeight,maxX-minX,(unsigned long long)s.steps,(unsigned long long)walker.rejected,(unsigned long long)s.blockedTicks,(unsigned long long)audit.poses,(unsigned long long)audit.verts,audit.maxPen,(unsigned long long)audit.overlap,(unsigned long long)audit.taskContact,(unsigned long long)audit.held,audit.maxGap,audit.minGround,slip,audit.maxLen,maxDelta,frames,(unsigned long long)(screen?screen->samples:0),(unsigned long long)(screen?screen->rays:0),(unsigned long long)(screen?screen->hits:0));
 printf("triangle_tests=%llu narrow=%llu intersecting=%llu worst_depth=%.8f deck_shoe_edge_min=%.6f\n",(unsigned long long)audit.scan.total,(unsigned long long)audit.scan.narrow,(unsigned long long)audit.scan.hit,audit.scan.worstDepth,audit.supportEdge);
 if(inhibit){bool hold=!success&&phase==1&&unlockTick==-1&&openTick==-1&&world.retract==0&&placeTick==-1&&task->state().stage==work011::Stage::Hold;
  printf("negative_suppressed_contact_hold=%d observed_geometry_samples=%llu valid_geometry_samples=%llu lod=%d\n",hold,(unsigned long long)audit.taskContact,(unsigned long long)audit.held,auditLod);return !hold;}
 return !success||audit.overlap||audit.scan.hit||walker.rejected;
}
