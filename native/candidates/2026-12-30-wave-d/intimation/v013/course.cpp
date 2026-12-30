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
 std::vector<Box> objects;int variant;bool changed=false;
 World(int v):variant(v){objects={{-.62,2.8,.47,.20,.70},{.66,11.7,.48,.20,.85}};}
 double terrain(double x,double z) const {return .065*exp(-pow((z-9.2)/.70,2))+.013*sin(2.3*x+.7*z)*exp(-pow((z-9.2)/1.2,2));}
 double floor(double x,double z) const {double y=terrain(x,z);for(auto b:objects)if(fabs(x-b.x)<=b.hx&&fabs(z-b.z)<=b.hz)y=std::max(y,b.h+terrain(b.x,b.z));return y;}
 double distance(P p,Box b)const{return hypot(std::max(0.,fabs(p.x-b.x)-b.hx),std::max(0.,fabs(p.z-b.z)-b.hz));}
 bool free(P p,double r=.72)const{if(fabs(p.x)>2.6||p.z<-.6||p.z>16.2)return false;for(auto b:objects)if(distance(p,b)<r)return false;return true;}
 bool line(P p,P q,double r=.72)const{int n=std::max(1,int(ceil((q-p).flat()/.035)));for(int i=0;i<=n;i++)if(!free(ri::lerp(p,q,double(i)/n),r))return false;return true;}
 void event(){changed=true;if(variant==1)objects.push_back({.65,7.1,.62,.20,.90});else if(variant==2)objects.push_back({-.65,7.1,.62,.20,.90});}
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
struct Screen{
 std::unique_ptr<Park> pk=std::make_unique<Park>();std::unique_ptr<Frame> f=std::make_unique<Frame>(*pk,Frame::DistrictProbeTag{});uint64_t rays=0,samples=0,hits=0;
 Screen(){f->resolution(1);f->useLuminar=true;assert(f->enableHumanTexmat(true));}
 void render(World&w,Planner&plan,const teef_char::BodyPose&p,unsigned who,P goal, std::vector<unsigned char>&rgb){
  f->tris.clear();for(auto&b:f->bins)b.clear();f->image.assign(f->width*f->height,pack({53,66,74}));f->depth.assign(f->image.size(),0);f->texmatShaded.fill(0);for(auto&b:f->humanSamples)b.fill(0);for(auto&b:f->humanLayerReads)b.fill(0);
  V focus=p.root+V{0,.72f,.60f};f->eye=focus+V{3.5f,2.4f,3.1f};f->forward=(focus-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=930;f->cy=360;
  f->brixtonMode=false;f->useCharacterShadows=false;f->fogRamp=0;f->wet=0;f->t=12.f;f->regionalLights={{focus+V{2,3,1},7.f}};
  f->meshCollect=true;f->meshReceive=true;f->meshReceiverTex=Frame::DIESEL_FIRST;f->meshLight.begin();
  for(int z=-4;z<82;z++)for(int x=-15;x<15;x++){float X=x*.20f,Z=z*.20f;auto v=[&](double a,double b){return V{float(a),float(w.terrain(a,b)),float(b)};};V col=((z+x)&1)?V{84,95,95}:V{91,101,101};f->face(v(X,Z),v(X+.2,Z),v(X+.2,Z+.2),v(X,Z+.2),col,Frame::DIESEL_FIRST);}
  for(size_t i=0;i<w.objects.size();i++){auto b=w.objects[i];f->box({float(b.x),float(w.terrain(b.x,b.z)+b.h/2),float(b.z)},{float(b.hx),0,0},Y*float(b.h/2),{0,0,float(b.hz)},i==2?V{191,115,44}:V{51,104,132});}
  f->box({float(goal.x),float(w.terrain(goal.x,goal.z)+.015),float(goal.z)},{.27f,0,0},Y*.015f,{0,0,.18f},{64,184,119});
  teef_human::draw(*f,p,who,true);assert(teef_human::groundAudit.valid);f->meshCollect=false;assert(f->meshLight.build());assert(f->meshLight.bake(p.root+V{1.7f,4.1f,1},7.f,p.root.x-4,p.root.z-4,8.f,0.f,[](int tex,float u,float v){return !teef_human::surface(tex)||(teef_human::sample(tex,u,v)>>24)>=102;}));rays+=f->meshLight.stats.rays;hits+=f->meshLight.stats.blocked;f->raster();for(auto&b:f->humanSamples)for(auto n:b)samples+=n;
  for(size_t i=0;i<f->image.size();i++){auto a=f->image[i];rgb[3*i]=a;rgb[3*i+1]=a>>8;rgb[3*i+2]=a>>16;}
  // Real-time planning overlay: world-space route and root projected on an inset map.
  auto dot=[&](int x,int y,int r,int R,int G,int B){for(int j=-r;j<=r;j++)for(int i=-r;i<=r;i++)if(i*i+j*j<=r*r&&x+i>=0&&x+i<1280&&y+j>=0&&y+j<720){size_t n=3*((y+j)*1280+x+i);rgb[n]=R;rgb[n+1]=G;rgb[n+2]=B;}};
  auto map=[](P q){return std::pair<int,int>{1122+int(q.x*47),650-int(q.z*37)};};
  for(int y=90;y<700;y++)for(int x=995;x<1250;x++){size_t n=3*(y*1280+x);rgb[n]=22;rgb[n+1]=33;rgb[n+2]=42;}
  for(auto b:w.objects){auto a=map({b.x-b.hx,0,b.z+b.hz}),c=map({b.x+b.hx,0,b.z-b.hz});for(int y=a.second;y<=c.second;y++)for(int x=a.first;x<=c.first;x++)dot(x,y,0,190,130,65);}
  P from{p.root.x,0,p.root.z};auto root=map(from);for(auto q:plan.route){if(q.z<=from.z)continue;auto a=map(from),b=map(q);int n=std::max(abs(b.first-a.first),abs(b.second-a.second));for(int i=0;i<=n;i++){double t=n?double(i)/n:0;dot(int(a.first+(b.first-a.first)*t),int(a.second+(b.second-a.second)*t),1,102,219,176);}from=q;}
  dot(root.first,root.second,5,255,255,255);auto g=map(goal);dot(g.first,g.second,5,102,219,176);
 }
};
double angle(V a,V b){return atan2(double(cross(a,b).length()),double(a.dot(b)))*180./3.141592653589793;}
double qangle(teef_human::Quat a,teef_human::Quat b){auto q=b.then({a.w,a.v*-1.f});return 2*atan2(double(q.v.length()),fabs(double(q.w)))*180./3.141592653589793;}
int main(int argc,char**argv){
 assert(teef_human::load());int variant=argc>1?atoi(argv[1]):0,who=argc>2?atoi(argv[2]):8;bool media=argc>3;World world(variant);P goal{0,0,14.65};ri::Floor floor=[&](double x,double z){return world.floor(x,z);};std::function<float(V)> field=[&](V p){return float(floor(p.x,p.z));};ri::GroundControl policy;policy.expected=floor;BalanceWalker walker(who,who%2,floor,policy,field);
 auto park=std::make_unique<Park>();auto frame=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});frame->eye={0,1.2f,2};teef_human::contactAuditOnly=true;Planner plan;assert(plan.replan(world,walker.sample().state.root,goal));std::ofstream csv("trace-"+std::to_string(variant)+"-"+std::to_string(who)+".csv");csv<<std::setprecision(9)<<"t,x,y,z,desired_x,desired_z,root_speed,step,swing,phase,foot0x,foot0y,foot0z,foot1x,foot1y,foot1z,gate,plans,route_length,blocked_ticks,limited_ticks,min_sole_gap,rejected,body_clearance,head_side_m,head_world_x,head_world_y,head_world_z,arm0_forearm_bend_deg,arm1_forearm_bend_deg,wrist0_bend_deg,wrist1_bend_deg,arm0_swing_forward,arm1_swing_forward,upper_hinge0_deg,upper_hinge1_deg,knee0_flex_deg,knee1_flex_deg\n";
 std::unique_ptr<Screen> screen;if(media)screen=std::make_unique<Screen>();FILE*pipe=nullptr;std::vector<unsigned char> rgb;if(media){rgb.resize(1280*720*3);std::string cmd="ffmpeg -v error -y -f rawvideo -pix_fmt rgb24 -s 1280x720 -r 24 -i - -vf \"drawbox=x=0:y=0:w=iw:h=49:c=0x18292c:t=fill,drawtext=text='RUGID / INTIMATION OBSTACLE COURSE':fontsize=22:x=26:y=12:fontcolor=white,drawtext=text='RUNTIME ROUTE / WORLD GOAL ONLY':fontsize=15:x=910:y=18:fontcolor=0xabddcf\" -an -c:v libx264 -pix_fmt yuv420p -preset fast -crf 22 -threads 2 -movflags +faststart course-"+std::to_string(variant)+"-"+std::to_string(who)+".mp4";pipe=popen(cmd.c_str(),"w");assert(pipe);}
 int finish=-1,gate=-1;double near=1e9,dist=0,maxDelta=0,maxHeight=0,minGap=1e9,maxSlip=0;int collisions=0,frames=0;uint64_t vertices=0,valid=0;double maxArmStep=0,maxHeadStep=0,maxHinge=0,maxKnee=0,armMin[2]{1e9,1e9},armMax[2]{-1e9,-1e9};teef_human::Quat priorArm[2][3]{};V previousHead{};P previous=walker.sample().state.root;auto old=walker.sample().state;
 for(int t=0;t<2600;t++){
  P p=walker.sample().state.root;if(!world.changed&&p.z>1.10){world.event();gate=t;assert(plan.replan(world,p,goal));fprintf(stderr,"event tick %d root %.3f %.3f new route %.3f\n",t,p.x,p.z,plan.length);}
  
  P desire=finish>=0?P{}:plan.command(world,p,goal);walker.step({desire},1./60.);auto s=walker.sample().state;auto pose=walker.pose();
  frame->eye=pose.root+V{0,1,2};std::vector<V> pts;teef_human::taskSurfaceAudit=&pts;teef_human::draw(*frame,pose,who,true);teef_human::taskSurfaceAudit=nullptr;
  if(!teef_human::groundAudit.valid){fprintf(stderr,"ground invalid\n");break;}valid++;vertices+=pts.size();double clearance=1e9;
  for(auto b:world.objects){double bottom=world.terrain(b.x,b.z),top=bottom+b.h;double minx=1e9,maxx=-1e9,minz=1e9,maxz=-1e9;for(auto v:pts){minx=std::min(minx,double(v.x));maxx=std::max(maxx,double(v.x));minz=std::min(minz,double(v.z));maxz=std::max(maxz,double(v.z));}
   // Whole near mesh horizontal bounding rectangle for all vertically overlapping vertices.
   double dx=std::max({0.,minx-(b.x+b.hx),(b.x-b.hx)-maxx}),dz=std::max({0.,minz-(b.z+b.hz),(b.z-b.hz)-maxz});clearance=std::min(clearance,hypot(dx,dz));if(dx==0&&dz==0)collisions++;
  }near=std::min(near,clearance);
  double gap=std::min(teef_human::groundAudit.minGap[0],teef_human::groundAudit.minGap[1]);minGap=std::min(minGap,gap);for(int k=0;k<2;k++)if(s.feet[k].planted&&old.feet[k].planted)maxSlip=std::max(maxSlip,(s.feet[k].p-old.feet[k].p).len());old=s;dist+=(s.root-previous).flat();maxDelta=std::max(maxDelta,(s.root-previous).len());previous=s.root;maxHeight=std::max(maxHeight,s.root.y);
  double armFlex[2],wristFlex[2],armForward[2],hinge[2],kneeFlex[2];auto&S=teef_human::population[who].seg;auto&L=teef_human::turnActualLinks;
  for(int k=0;k<2;k++){int j=S[1].a.x<0?1+21*k:22-21*k;V u0=(S[j+1].a-S[j].a).normal(),f0=(S[j+2].a-S[j+1].a).normal(),h0=(S[j+2].b-S[j+2].a).normal();V u=L[j].q.apply(u0),f=L[j+1].q.apply(f0),h=L[j+2].q.apply(h0);armFlex[k]=angle(u,f);wristFlex[k]=angle(f,h);hinge[k]=angle(L[j].q.apply(cross(u0,f0)),cross(u,f));maxHinge=std::max(maxHinge,hinge[k]);armForward[k]=(pose.arms[k][2]-pose.arms[k][0]).dot(pose.forward);armMin[k]=std::min(armMin[k],armForward[k]);armMax[k]=std::max(armMax[k],armForward[k]);auto kn=teef_human::kneeActual[k];kneeFlex[k]=angle(kn.m-kn.a,kn.e-kn.m);maxKnee=std::max(maxKnee,kneeFlex[k]);for(int b=0;b<3;b++){if(t)maxArmStep=std::max(maxArmStep,qangle(priorArm[k][b],L[j+b].q));priorArm[k][b]=L[j+b].q;}}
  auto hp=teef_human::walkAudit.headPoint;if(t)maxHeadStep=std::max(maxHeadStep,double((hp-previousHead).length()));previousHead=hp;
  csv<<t<<','<<s.root.x<<','<<s.root.y<<','<<s.root.z<<','<<desire.x<<','<<desire.z<<','<<s.velocity.flat()<<','<<s.steps<<','<<s.swing<<','<<s.phase<<','<<s.feet[0].p.x<<','<<s.feet[0].p.y<<','<<s.feet[0].p.z<<','<<s.feet[1].p.x<<','<<s.feet[1].p.y<<','<<s.feet[1].p.z<<','<<world.changed<<','<<plan.plans<<','<<plan.length<<','<<s.blockedTicks<<','<<s.limitedTicks<<','<<gap<<','<<walker.rejected<<','<<clearance<<','<<pose.headSide<<','<<hp.x<<','<<hp.y<<','<<hp.z<<','<<armFlex[0]<<','<<armFlex[1]<<','<<wristFlex[0]<<','<<wristFlex[1]<<','<<armForward[0]<<','<<armForward[1]<<','<<hinge[0]<<','<<hinge[1]<<','<<kneeFlex[0]<<','<<kneeFlex[1]<<'\n';
  if(media&&(t==0||t*24/60!=(t-1)*24/60)){teef_human::contactAuditOnly=false;screen->render(world,plan,pose,who,goal,rgb);assert(fwrite(rgb.data(),1,rgb.size(),pipe)==rgb.size());frames++;teef_human::contactAuditOnly=true;}
  if(finish<0&&(s.root-goal).flat()<.15){finish=t;fprintf(stderr,"finish %d root %.3f %.3f\n",t,s.root.x,s.root.z);}
  if(finish>=0&&t>finish+90)break;
  if(t%300==0)fprintf(stderr,"tick %d root %.3f %.3f steps %llu rejected %llu clear %.3f blocked %llu\n",t,s.root.x,s.root.z,(unsigned long long)s.steps,(unsigned long long)walker.rejected,clearance,(unsigned long long)s.blockedTicks);
 }
 if(pipe)assert(pclose(pipe)==0);auto s=walker.sample().state;printf("variant=%d actor=%d finish=%d gate=%d root=(%.5f,%.5f) goal_error=%.6f paths=%d steps=%llu rejected=%llu blocked=%llu valid=%llu actual_vertices=%llu obstacle_clearance=%.9f AABB_overlap=%d distance=%.5f max_tick_root_delta=%.5f terrain_height=%.5f min_sole_gap=%.9f planted_slip=%.9f frames=%d samples=%llu shadow_rays=%llu shadow_hits=%llu\n",variant,who,finish,gate,s.root.x,s.root.z,(s.root-goal).flat(),plan.plans,(unsigned long long)s.steps,(unsigned long long)walker.rejected,(unsigned long long)s.blockedTicks,(unsigned long long)valid,(unsigned long long)vertices,near,collisions,dist,maxDelta,maxHeight,minGap,maxSlip,frames,(unsigned long long)(screen?screen->samples:0),(unsigned long long)(screen?screen->rays:0),(unsigned long long)(screen?screen->hits:0));
 printf("arm_rotation_max_tick_deg=%.7f max_hinge_residual_deg=%.7f maximum_knee_flex_deg=%.7f head_displacement_max_tick_m=%.8f left_arm_reach_range_m=[%.5f,%.5f] right_arm_reach_range_m=[%.5f,%.5f] segment_length_error_m=%.9g skin_nonfinite=%llu\n",maxArmStep,maxHinge,maxKnee,maxHeadStep,armMin[0],armMax[0],armMin[1],armMax[1],teef_human::walkAudit.maxLengthError,(unsigned long long)teef_human::walkAudit.nonfinite);
 return finish<0||collisions||walker.rejected?2:0;
}
