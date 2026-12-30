#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include <profiles.hpp>
#include "native-sensory.hpp"
#define Setup BoingSetup
#include "boing.h"
#undef Setup
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <memory>
#include <zlib.h>
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
using ri::P;
constexpr double stepDt=1./60.,wb=2.30786,track=1.58506,rad=.409387,steeringRatio=4.0,pi0=3.141592653589793;
constexpr int WHO=8;
constexpr V rimSource{.323630865f,1.15765956f,.10687802f}; // source world reformatted (z,y,x)
constexpr V rimRig{0,1.215f,.43f};
struct SourceTri{uint8_t role,r,g,b,wheel,lamp,pad[2];float p[3][5];};static_assert(sizeof(SourceTri)==68);
struct CarMesh {
 std::vector<SourceTri> triangles;V low{100,100,100},high{-100,-100,-100};
 bool load(const char*path){std::ifstream o(path,std::ios::binary);std::vector<uint8_t>b{std::istreambuf_iterator<char>(o),{}};if(b.size()<20||memcmp(b.data(),"VFLEET1",7))return false;
  uint32_t n,len,crc;memcpy(&n,b.data()+8,4);memcpy(&len,b.data()+12,4);memcpy(&crc,b.data()+16,4);
  if(n!=19453||len!=1322804||crc!=715887046u)return false;triangles.resize(n);uLongf z=len;
  if(uncompress(reinterpret_cast<Bytef*>(triangles.data()),&z,b.data()+20,b.size()-20)!=Z_OK||z!=len||crc32(0,reinterpret_cast<const Bytef*>(triangles.data()),len)!=crc)return false;
  for(auto&t:triangles)for(auto&a:t.p){V v{a[2],a[1],a[0]};low={std::min(low.x,v.x),std::min(low.y,v.y),std::min(low.z,v.z)};high={std::max(high.x,v.x),std::max(high.y,v.y),std::max(high.z,v.z)};}
  return true;
 }
 static V yaw(V a,double y){float c=cos(y),s=sin(y);return {a.x*c+a.z*s,a.y,-a.x*s+a.z*c};}
 static V roll(V a,double y){float c=cos(y),s=sin(y);return {a.x,a.y*c-a.z*s,a.y*s+a.z*c};}
 static V rim(V a,double y){float c=cos(y),s=sin(y);return {a.x*c-a.y*s,a.x*s+a.y*c,a.z};}
 // Source donor tags: FL/RL/FR/RR, original wheel nodes, no spare spin.
 static V piv(int i){return {i<2?.794474f:-.790586f,.409387f,(i%2)==0?1.2912f:-1.01666f};}
 void put(Frame&f,const SourceTri&t,V (&&p)[3])const{
  V n=cross(p[2]-p[0],p[1]-p[0]).normal(),col=V{float(t.r),float(t.g),float(t.b)}*(.70f+.30f*clamp(n.y));
  if(f.meshCollect){teef_meshlight::Triangle caster{};caster.tex=Frame::SOLID;for(int k=0;k<3;k++){int j=k==1?2:k==2?1:k;caster.c[k]={p[j],t.p[j][3],t.p[j][4]};}assert(f.meshLight.submit(caster));}auto q=[&](int j){return Point{f.camera(p[j]),t.p[j][3],t.p[j][4],col};};f.tri(q(0),q(2),q(1),Frame::SOLID,.03f);
 }
 void draw(Frame&f,V centre,double heading,const double*spin=nullptr,const double*steer=nullptr)const{
  for(auto&t:triangles){V p[3];for(int j=0;j<3;j++){V a{t.p[j][2],t.p[j][1],t.p[j][0]};if(t.wheel>=1&&t.wheel<=4){int w=t.wheel-1;V pivot=piv(w);if(spin)a=pivot+roll(a-pivot,spin[w]);if(steer)a=pivot+yaw(a-pivot,steer[w]);}p[j]=centre+yaw(a,heading);}put(f,t,{p[0],p[1],p[2]});}
 }
 void drawRim(Frame&f,double angle)const{
  // Actual 288 steering rim donor triangles selected by exact source group
  // offset; translated to the independent open fixture. Pivot is bounds centre.
  for(int i=15439;i<15727;i++){auto&t=triangles[i];V p[3];for(int j=0;j<3;j++){V a{t.p[j][2],t.p[j][1],t.p[j][0]};p[j]=rimRig+rim(a-rimSource,angle);}put(f,t,{p[0],p[1],p[2]});}
 }
};
struct Restriction{const char* name;double approach,throttle,steer,brake;bool door;};
static const Restriction tests[]={
 {"REFERENCE / CHANNELS AVAILABLE",.67,1,1,1,true},
 {"LOWER DRIVE STROKE LIMIT",.44,.25,1,1,true},
 {"STEERING CHANNEL UNAVAILABLE",.67,1,0,1,true},
 {"BRAKE CHANNEL UNAVAILABLE",.53,1,1,0,true},
 {"DOOR CHANNEL UNAVAILABLE",.67,1,1,1,false}
};
struct Motor{double wheel=0,drive=0,brake=0;};
struct Rig {
 bool fit(const Motor&m,teef_char::BodyPose&p){
  auto&S=teef_human::population[WHO].seg;float hip=.5f*(S[4].a.y+S[25].a.y);
  p={};p.root={0,0,0};p.pelvis={0,.88f,0};p.centre=p.pelvis;p.right={1,0,0};p.up=Y;p.forward={0,0,1};p.headPivotY=.5f*(S[1].a.y+S[22].a.y)+.08f;p.naturalWalk=true;p.fullIntimation=true;p.rollingShoe=false;p.handClose=.50f;
  V origin=p.pelvis-Y*hip;p.chest=origin+Y*.5f*(S[1].a.y+S[22].a.y);p.neck=origin+Y*p.headPivotY;p.exposure=1;
  // Explicit wrist/ankle control endpoint fixture; not claimed palm/sole
  // surface contact or OEM pedal geometry. Both wrists follow same rim rotation.
  for(int si=0;si<2;si++){
   int j=1+si*21,k=S[j].a.x<0?0:1;float sign=k?1.f:-1.f;
   V hand=rimRig+CarMesh::rim({sign*.16f,0,-.105f},m.wheel);
   double pedal=k?m.drive:m.brake;V ankle={sign*.135f,.36f-float(.038*pedal),.49f+float(.025*pedal)};
   for(int leg=0;leg<2;leg++){
    int b=j+3*leg;V a=origin+S[b].a,e=leg?ankle:hand;
    float u=(S[b+1].a-S[b].a).length(),v=(S[b+2].a-S[b+1].a).length(),d=(e-a).length();
    if(!(d>fabsf(u-v)+.01f&&d<u+v-.006f))return false;
    V hint=a+(leg?V{sign*.04f,-.13f,.31f}:V{sign*.12f,-.18f,.20f});
    V mid=teef_human::ik(a,e,hint,u,v);V*dst=leg?p.legs[k]:p.arms[k];dst[0]=a;dst[1]=mid;dst[2]=e;
   }
  }return true;
 }
};
struct Vehicle{
 double x=0,z=-1.01666,heading=0,speed=0,distance=0,spin[4]{},steer[4]{},minNormal=1e9,maxNormal=0;
 BoingSetup cfg{};State suspension{};Input last{};Output out{};Motor m{};
 Vehicle(){assert(boing_preset(OFFROAD,&cfg));cfg.front=.46*wb;cfg.rear=.54*wb;cfg.track[0]=cfg.track[1]=track;cfg.pitch_inertia=cfg.mass*.21*wb*wb;cfg.roll_inertia=cfg.mass*.18*track*track;last.payload=75;for(auto&h:last.health)h=1.;for(int i=0;i<360;i++)assert(boing_step(&cfg,&suspension,&last,&last,stepDt,&out));}
 double error(P goal)const{return hypot(goal.x-x,goal.z-z);}
 Motor plan(P goal,const Restriction&r)const{
  double d=error(goal),target=std::min(1.65*sqrt(r.throttle),sqrt(2*.90*std::max(0.,d-.17)));
  if(d<.18)target=0;
  double desire=ri::clamp(2.6*(target-speed),-2.5,1.2);
  double a=ri::angle(atan2(goal.x-x,goal.z-z)-heading);
  double angle=atan2(2*wb*sin(a),std::max(1.4,d));angle=ri::clamp(angle,-.29*r.steer,.29*r.steer);
  Motor n;n.wheel=m.wheel+ri::clamp(steeringRatio*angle-m.wheel,-steeringRatio*.55*stepDt,steeringRatio*.55*stepDt);
  n.drive=desire>0?ri::clamp((desire+.14*speed)/1.3,0,r.throttle):0;
  n.brake=desire<0?ri::clamp(-desire/2.5,0,r.brake):0;
  if(target==0&&speed<.02){n.drive=0;n.brake=r.brake;}
  return n;
 }
 bool apply(Motor n){
  // Independent fictional actuator/mechanical model; no OEM tyre/engine fit.
  m=n;double old=speed,accel=1.3*m.drive-2.5*m.brake-.14*speed;
  speed=std::max(0.,speed+accel*stepDt);double v=.5*(old+speed),om=v*tan(m.wheel/steeringRatio)/wb,dy=om*stepDt;
  x+=v*stepDt*sin(heading+dy*.5);z+=v*stepDt*cos(heading+dy*.5);heading=ri::angle(heading+dy);distance+=v*stepDt;
  for(int j=0;j<4;j++){V p=CarMesh::piv(j);double u=v-om*p.x,w=(j%2==0?om*wb:0.);steer[j]=(j%2==0&&v>1e-9)?atan2(w,u):0;spin[j]+=hypot(u,w)*stepDt/rad;}
  Input in=last;in.ax=(speed-old)/stepDt;in.ay=v*om;
  if(!boing_step(&cfg,&suspension,&last,&in,stepDt,&out))return false;last=in;
  for(auto w:out.normal){if(!std::isfinite(w)||w<0)return false;minNormal=std::min(minNormal,w);maxNormal=std::max(maxNormal,w);}
  return true;
 }
 V centre()const{return V{float(x+1.01666*sin(heading)),0,float(z+1.01666*cos(heading))};}
};
struct Metrics{uint64_t approachPoses=0,fixturePoses=0,vertices=0,rejected=0,driveTicks=0;double sourceClear=1e9,footDrift=0,maxRootStep=0,maxWristError=0,maxFootError=0,maxSeg=0,maxArmStep=0;int entryTick=-1,doneTick=-1,blocked=0;};
struct Native {
 std::unique_ptr<Park> pk=std::make_unique<Park>();std::unique_ptr<Frame> f=std::make_unique<Frame>(*pk,Frame::DistrictProbeTag{});uint64_t frames=0,samples=0,rays=0,hits=0;
 Native(){f->resolution(1);f->useLuminar=true;assert(f->enableHumanTexmat(true));}
 void frameStart(V focus,V eye){f->tris.clear();for(auto&b:f->bins)b.clear();f->image.assign(f->width*f->height,pack({46,63,71}));f->depth.assign(f->image.size(),0);f->texmatShaded.fill(0);for(auto&b:f->humanSamples)b.fill(0);for(auto&b:f->humanLayerReads)b.fill(0);f->eye=eye;f->forward=(focus-eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=990;f->cy=357;f->brixtonMode=false;f->useCharacterShadows=false;f->fogRamp=0;f->wet=0;f->t=12;f->regionalLights={{focus+V{2,3,1},7}};f->meshCollect=true;f->meshReceive=true;f->meshReceiverTex=Frame::DIESEL_FIRST;f->meshLight.begin();}
 void floor(V focus,int n=10){for(int x=-n;x<n;x++)for(int z=-n;z<n;z++){float X=x*.4f+float(floorf(focus.x/.4f))*.4,Z=z*.4f+float(floorf(focus.z/.4f))*.4;V c=((x+z)&1)?V{82,94,96}:V{90,101,103};f->face({X,0,Z},{X+.4f,0,Z},{X+.4f,0,Z+.4f},{X,0,Z+.4f},c,Frame::DIESEL_FIRST);}}
 void finish(V focus,std::vector<unsigned char>&rgb){f->meshCollect=false;assert(f->meshLight.build());assert(f->meshLight.bake(focus+V{1.7f,4.1f,1},7.f,focus.x-4,focus.z-4,8.f,0.f,[](int tex,float u,float v){return !teef_human::surface(tex)||(teef_human::sample(tex,u,v)>>24)>=102;}));rays+=f->meshLight.stats.rays;hits+=f->meshLight.stats.blocked;f->raster();for(auto&b:f->humanSamples)for(auto n:b)samples+=n;for(size_t i=0;i<f->image.size();i++){auto c=f->image[i];rgb[3*i]=c;rgb[3*i+1]=c>>8;rgb[3*i+2]=c>>16;}frames++;}
 void approach(const CarMesh&car,const teef_char::BodyPose&p,std::vector<unsigned char>&rgb){V focus{.4f,.95f,-.30f};frameStart(focus,focus+V{3.8f,2.1f,3.2f});floor(focus);car.draw(*f,{0,0,0},0);teef_human::contactAuditOnly=false;teef_human::draw(*f,p,WHO,true);finish(focus,rgb);}
 void drive(const CarMesh&car,const Vehicle&v,std::vector<unsigned char>&rgb){V p=v.centre(),focus=p+V{0,.8f,.2f};frameStart(focus,focus+V{-4.5f,2.3f,-3.6f});floor(focus);car.draw(*f,p,v.heading,v.spin,v.steer);f->box({2,.01f,7.},{.35f,0,0},Y*.01f,{0,0,.25f},{56,168,120});finish(focus,rgb);}
 void fixture(const CarMesh&car,const Motor&m,const teef_char::BodyPose&p,std::vector<unsigned char>&rgb){V focus{0,.92f,.30f};frameStart(focus,focus+V{-2.5f,1.10f,1.5f});floor(focus);f->box({0,.80f,-.08f},{.25f,0,0},Y*.04f,{0,0,.26f},{72,82,88});f->box({0,.46f,-.1f},{.06f,0,0},Y*.32f,{0,0,.06f},{72,82,88});f->box({0,.99f,.61f},{.05f,0,0},Y*.22f,{0,0,.07f},{72,82,88});car.drawRim(*f,m.wheel);for(int k=0;k<2;k++){double m0=k?m.drive:m.brake;f->box({k?.135f:-.135f,.26f-float(.038*m0),.58f+float(.025*m0)},{.060f,0,0},Y*.025f,{0,0,.08f},{96,142,156});}
  teef_human::contactAuditOnly=false;teef_human::draw(*f,p,WHO,true);finish(focus,rgb);}
};
P toward(P p,P goal,double cap){P d=goal-p;d.y=0;double l=d.flat();return l<.14?P{}:d*(std::min(cap,std::max(.095,l*1.25))/l);}
int main(int argc,char**argv){
 assert(teef_human::load());CarMesh car;assert(car.load("/tmp/car1000-wave05-agent/native/JeepWrangler.meshz"));bool media=argc>1;Native n;std::vector<unsigned char>rgb;if(media)rgb.resize(1280*720*3);FILE*pipe=media?popen("ffmpeg -v error -y -f rawvideo -pix_fmt rgb24 -s 1280x720 -r 24 -i - -an -c:v libx264 -preset fast -crf 31 -threads 2 -pix_fmt yuv420p -movflags +faststart raw-driving.mp4","w"):nullptr;
 std::ofstream trace("drive-summary.csv"),cues("video-cues.csv"),act("actuation-trace.csv"),vid("video-frames.csv");vid<<"frame,case,view,tick\n";act<<"case,tick,admitted,x,z,heading,speed,dist,steering_column_rad,throttle,brake,road_FL,road_RL,road_FR,road_RR,spin_FL,spin_RL,spin_FR,spin_RR,normal_FL,normal_FR,normal_RL,normal_RR,heave,pitch,roll,source_wrist_error,source_ankle_error,source_segment_error\n";act<<std::setprecision(9);trace<<"case,approach_tick,door_result,mechanical_result,mechanical_ticks,elapsed_s,distance_m,final_x,final_z,goal_error_m,peak_speed,min_normal,max_normal,approach_poses,fixture_poses,source_vertices,min_sampled_exterior_clearance,max_root_delta,planted_drift,max_wrist_error,max_ankle_error,max_segment_error,rejected\n";cues<<"case,phase,begin,end\n";trace<<std::setprecision(9);
 ri::Floor floor=[](double,double){return 0.;};std::function<float(V)>field=[](V){return 0.f;};ri::GroundControl policy;policy.expected=floor;
 for(int id=0;id<5;id++){
  auto&r=tests[id];Metrics met;BalanceWalker w(WHO,0,floor,policy,field,0,true,{1.42,0,-3.05});P dock{1.42,0,-.34},goal{2,0,7};unsigned begin=n.frames;auto prev=w.sample().state;
  for(int t=0;t<800;t++){
   auto s=w.sample().state;w.step({toward(s.root,dock,r.approach)},stepDt);auto state=w.sample().state;auto p=w.pose();std::vector<V>pts;n.f->eye=p.root+V{0,1,2};teef_human::contactAuditOnly=true;teef_human::taskSurfaceAudit=&pts;teef_human::draw(*n.f,p,WHO,true);teef_human::taskSurfaceAudit=nullptr;teef_human::contactAuditOnly=false;assert(teef_human::groundAudit.valid);
   met.approachPoses++;met.vertices+=pts.size();double minx=1e9,minz=1e9,maxz=-1e9;for(auto v:pts){minx=std::min(minx,double(v.x));minz=std::min(minz,double(v.z));maxz=std::max(maxz,double(v.z));}
   double dx=std::max(0.,minx-double(car.high.x)),dz=std::max({0.,double(car.low.z)-maxz,minz-double(car.high.z)});double clear=hypot(dx,dz);met.sourceClear=std::min(clear,met.sourceClear);assert(clear>0);
   for(int k=0;k<2;k++)if(prev.feet[k].planted&&state.feet[k].planted)met.footDrift=std::max(met.footDrift,(state.feet[k].p-prev.feet[k].p).len());met.maxRootStep=std::max(met.maxRootStep,(state.root-prev.root).len());prev=state;
   if(media&&id==0&&t%5==0){vid<<n.frames<<','<<id<<",approach,"<<t<<'\n';n.approach(car,p,rgb);assert(fwrite(rgb.data(),1,rgb.size(),pipe)==rgb.size());}
   if((state.root-dock).flat()<.15&&state.velocity.flat()<.06&&state.feet[0].planted&&state.feet[1].planted){met.entryTick=t;break;}
  }assert(met.entryTick>=0&&!w.rejected);met.rejected+=w.rejected;if(media&&id==0)cues<<id<<",approach,"<<begin<<','<<n.frames<<'\n';
  // Entry is not admitted. Actual donor reports new triangle contacts at
  // every positive screened driver-door angle. Do not move door/occupant.
  const char*door=r.door?"HOLD_SOURCE_CLEARANCE":"HOLD_CHANNEL_UNAVAILABLE";
  // SEPARATE PRE-MOUNTED OPEN FIXTURE. Does not transition from the approach.
  Vehicle v;Rig rig;teef_char::BodyPose p;assert(rig.fit(v.m,p));double peak=0;int ticks=0;bool allow=r.steer>0&&r.brake>=1e-6&&r.throttle>0;const char*status=allow?"REACHED":"CONTROL_INTERLOCK";
  // Independent fixture does not depend on door actuator.
  bool renderDrive=media&&(id==0||id==1||id==2||id==3);
  begin=n.frames;
  for(int t=0;t<(allow?2000:100);t++){
   Motor req=allow?v.plan(goal,r):Motor{};if(!allow)req={};
   if(!rig.fit(req,p)){met.blocked++;status="ENDPOINT_UNREACHABLE";break;}
   teef_human::walkAudit={};std::vector<V>pts;n.f->eye=p.root+V{0,1,2};teef_human::contactAuditOnly=true;teef_human::taskSurfaceAudit=&pts;teef_human::draw(*n.f,p,WHO,true);teef_human::taskSurfaceAudit=nullptr;teef_human::contactAuditOnly=false;
   auto a=teef_human::walkAudit;assert(a.wrists==2&&a.feet==2&&a.nonfinite==0&&pts.size()==teef_human::population[WHO].lod[0].v.size());met.fixturePoses++;met.vertices+=pts.size();met.maxWristError=std::max(met.maxWristError,a.maxWristError);met.maxFootError=std::max(met.maxFootError,a.maxFootError);met.maxSeg=std::max(met.maxSeg,a.maxLengthError);
   if(a.maxWristError>.00025||a.maxFootError>.00025||a.maxLengthError>.00025){status="SOURCE_ENDPOINT_REJECTED";met.blocked++;break;}
   if(allow){assert(v.apply(req));met.driveTicks++;peak=std::max(peak,v.speed);}
   act<<id<<','<<t<<','<<allow<<','<<v.x<<','<<v.z<<','<<v.heading<<','<<v.speed<<','<<v.distance<<','<<v.m.wheel<<','<<v.m.drive<<','<<v.m.brake;for(auto q:v.steer)act<<','<<q;for(auto q:v.spin)act<<','<<q;for(auto q:v.out.normal)act<<','<<q;act<<','<<v.suspension.q[0]<<','<<v.suspension.q[1]<<','<<v.suspension.q[2]<<','<<a.maxWristError<<','<<a.maxFootError<<','<<a.maxLengthError<<'\n';
   if(renderDrive&&t%5==0){bool fixture=t<100||(t>=220&&t<300)||!allow;vid<<n.frames<<','<<id<<','<<(fixture?"fixture":"vehicle")<<','<<t<<'\n';if(fixture)n.fixture(car,v.m,p,rgb);else n.drive(car,v,rgb);assert(fwrite(rgb.data(),1,rgb.size(),pipe)==rgb.size());}
   ticks=t+1;
   if(allow&&v.error(goal)<.21&&v.speed<.03){met.doneTick=t;break;}
  }
  if(allow&&met.doneTick<0&&met.blocked==0)status="GOAL_NOT_REACHED";
  if(!allow)assert(v.distance==0&&v.speed==0&&v.x==0&&v.z==-1.01666);
  if(renderDrive)cues<<id<<",mechanical,"<<begin<<','<<n.frames<<'\n';
  trace<<id<<','<<met.entryTick<<','<<door<<','<<status<<','<<ticks<<','<<ticks/60.<<','<<v.distance<<','<<v.x<<','<<v.z<<','<<v.error(goal)<<','<<peak<<','<<(allow?v.minNormal:0)<<','<<v.maxNormal<<','<<met.approachPoses<<','<<met.fixturePoses<<','<<met.vertices<<','<<met.sourceClear<<','<<met.maxRootStep<<','<<met.footDrift<<','<<met.maxWristError<<','<<met.maxFootError<<','<<met.maxSeg<<','<<met.rejected<<'\n';trace.flush();
  printf("case=%d %s exterior=%s mech=%s approach_tick=%d driving_ticks=%d distance=%.6f final=(%.6f,%.6f) error=%.6f peak=%.6f source_vertices=%llu endpoint_max=%.9f/%.9f segment=%.9f rejected=%llu\n",id,r.name,door,status,met.entryTick,ticks,v.distance,v.x,v.z,v.error(goal),peak,(unsigned long long)met.vertices,met.maxWristError,met.maxFootError,met.maxSeg,(unsigned long long)met.rejected);fflush(stdout);
  assert(!met.rejected&&!met.blocked&&met.footDrift==0&&met.maxRootStep<.02);
  if(allow)assert(met.doneTick>=0);
 }
 if(pipe)assert(pclose(pipe)==0);printf("native_frames=%llu texmat_samples=%llu luminar_rays=%llu blocked=%llu verified_all=1\n",(unsigned long long)n.frames,(unsigned long long)n.samples,(unsigned long long)n.rays,(unsigned long long)n.hits);
}
