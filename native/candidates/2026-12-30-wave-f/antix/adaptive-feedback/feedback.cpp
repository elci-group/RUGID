// Adaptive reasoning: ordinary lightweight virtual ball and bucket game; no weapon system.
#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-sensory.hpp"
#include <mesh-retina.hpp>
#include <iostream>
#include <fstream>
#include <iomanip>
#include <random>
#include <cassert>
#include <optional>
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
namespace rr=retina;namespace mm=meshret;using D=rr::Vec;
constexpr double h=1./240.,R=.045,lip=.58,inner=.152,bz=3.12,dragK=.093;
V v3(D a){return{float(a.x),float(a.y),float(a.z)};}D d3(V a){return{a.x,a.y,a.z};}
struct Ball{D p,v;};
struct Land{bool hit=false,entered=false;int n=0;D cross{},end{};};
void step(Ball& b,double wind,double k=dragK){
 double u=b.p.z>=.55&&b.p.z<=2.72?wind:0.;
 D rel=D{u,0,0}-b.v;D a=rel*(k*rel.norm())+D{0,-9.81,0};b.v=b.v+a*h;b.p=b.p+b.v*h;
}
struct Sample{int tick;D p;};
struct MeshGen{
 std::vector<mm::Triangle> tris;uint32_t id;explicit MeshGen(uint32_t n):id(n){}
 void tri(D a,D b,D c,uint32_t surface,rr::Color co){mm::Triangle t;t.a=a;t.b=b;t.c=c;t.primitive=++id;t.surface=surface;t.rgb=co;t.uv={0,0,1,0,1,1};tris.push_back(t);}
 void quad(D a,D b,D c,D d,uint32_t s,rr::Color co){tri(a,b,c,s,co);tri(a,c,d,s,co);}
 auto finish(){return std::make_shared<const mm::Mesh>(std::move(tris));}
};
auto ballMesh(){
 MeshGen m(10000);auto p=[](double a,double b){return D{R*cos(a)*sin(b),R*cos(b),R*sin(a)*sin(b)};};
 for(int i=0;i<12;i++)for(int j=0;j<24;j++){double a=2*M_PI*j/24,aa=2*M_PI*(j+1)/24,b=M_PI*i/12,bb=M_PI*(i+1)/12;auto c=rr::Color{240,151,58};if(i==0)m.tri(p(a,b),p(aa,bb),p(a,bb),42,c);else if(i==11)m.tri(p(a,b),p(aa,b),p(a,bb),42,c);else m.quad(p(a,b),p(aa,b),p(aa,bb),p(a,bb),42,c);}
 return m.finish();
}
auto envMesh(){
 MeshGen m(50000);m.quad({-4,0,-1},{4,0,-1},{4,0,5},{-4,0,5},100,{91,108,113});
 for(int i=0;i<32;i++){double a=i*2*M_PI/32,b=(i+1)*2*M_PI/32;auto p=[](double z,double a,double r){return D{r*cos(a),z,bz+r*sin(a)};};auto c=rr::Color{65,164,178};m.quad(p(0,a,inner+.012),p(0,b,inner+.012),p(lip,b,inner+.012),p(lip,a,inner+.012),101,c);m.quad(p(lip,a,inner),p(lip,b,inner),p(lip,b,inner+.012),p(lip,a,inner+.012),102,{115,209,217});m.tri({0,.012,bz},p(.012,a,inner),p(.012,b,inner),103,{52,113,132});}
 return m.finish();
}
class Sensor{
 std::shared_ptr<const mm::Mesh> ball=ballMesh(),environ=envMesh();
 public:rr::Eye eye;mm::Count rays{};uint64_t samples=0;explicit Sensor(rr::Eye e):eye(e){}
 std::optional<Sample> observe(D p,int tick,bool blocked){
  if(blocked)return{};D d=(p-eye.p).unit();if(d.dot(eye.f)<.46)return{};
  mm::Snapshot s(uint64_t(tick+1),{{ball,p},{environ,{}}});auto hit=s.nearest(eye.p,d,rays,s.generation());if(hit.surface!=42)return{};
  // An idealised visible centre pixel/active depth cue. The controller receives
  // quantised reconstructed centre only, never simulator p or wind.
  D estimate=eye.p+d*(hit.distance+R);auto q=[](double x){return round(x*200)/200.;};samples++;return Sample{tick,{q(estimate.x),q(estimate.y),q(estimate.z)}};
 }
};
struct Flight{Land land;std::vector<Sample> observations;std::vector<Ball> frames;};
Flight fly(Ball b,double wind,Sensor*sensor=nullptr,bool blind=false,bool capture=false,double k=dragK){
 Flight out;bool checked=false,inside=false;Ball old=b;
 for(int i=1;i<=600;i++){
  old=b;step(b,wind,k);if(capture&&i%4==0)out.frames.push_back(b);
  if(!checked&&sensor&&i%20==0&&i>12){auto a=sensor->observe(b.p,i,blind);if(a)out.observations.push_back(*a);}
  if(!checked&&b.p.y<=lip+R&&old.p.y>lip+R&&b.v.y<0){
   checked=true;double u=(old.p.y-(lip+R))/(old.p.y-b.p.y);out.land.cross=old.p+(b.p-old.p)*u;
   inside=hypot(out.land.cross.x,out.land.cross.z-bz)<=inner-R;out.land.entered=inside;
  }
  if(inside){double x=b.p.x,z=b.p.z-bz,d=hypot(x,z);if(d>inner-R){double nx=x/d,nz=z/d;b.p.x=nx*(inner-R);b.p.z=bz+nz*(inner-R);double r=b.v.x*nx+b.v.z*nz;if(r>0){b.v.x-=1.25*r*nx;b.v.z-=1.25*r*nz;}}}
  if(b.p.y<=R+(inside?.012:0)){b.p.y=R+(inside?.012:0);out.land.hit=inside;out.land.n=i;out.land.end=b.p;if(capture)out.frames.push_back(b);return out;}
 }
 out.land.n=600;out.land.end=b.p;return out;
}
D crossing(Ball b,double w){for(int i=0;i<600;i++){Ball o=b;step(b,w);if(b.p.y<=lip+R&&o.p.y>lip+R&&b.v.y<0)return o.p+(b.p-o.p)*((o.p.y-lip-R)/(o.p.y-b.p.y));}throw std::runtime_error("no rim plane");}
D aim(D p,double wind){
 // A bounded derivative-free search handles discontinuities at the finite fan region.
 D v{0,2.25,4.5};
 auto error=[&](D z){D a=crossing({p,z},wind);return hypot(a.x,a.z-bz);};
 double e=error(v),step=.62;
 for(int j=0;j<120&&step>.0004&&e>.0001;j++){
  D best=v;double value=e;
  for(int x=-1;x<=1;x++)for(int z=-1;z<=1;z++)if(x||z){
   D q{std::clamp(v.x+x*step,-6.,6.),v.y,std::clamp(v.z+z*step,2.,8.)};
   double o=error(q);if(o<value){value=o;best=q;}
  }
  if(value<e-1e-8){v=best;e=value;}else step*=.5;
 }
 return v;
}
struct Fit{double w=0,rmse=0;int hypotheses=0;bool known=false;};
Fit infer(Ball initial,const std::vector<Sample>&obs){
 Fit f;if(obs.size()<4)return f;double best=1e100;
 auto error=[&](double w){Ball b=initial;int tick=0;double e=0;for(auto&s:obs){while(tick<s.tick){step(b,w);++tick;}auto r=b.p-s.p;e+=r.dot(r);}f.hypotheses++;return e/obs.size();};
 for(double w=-14;w<=14.00001;w+=.25){double e=error(w);if(e<best){best=e;f.w=w;}}
 double c=f.w;for(double w=c-.28;w<=c+.28001;w+=.01){double e=error(w);if(e<best){best=e;f.w=w;}}
 f.rmse=sqrt(best);f.known=f.rmse<.04;return f;
}
class Motor{
 ri::Floor floor=[](double,double){return 0.;};std::function<float(V)>flat=[](V){return 0.f;};ri::GroundControl policy;
 std::unique_ptr<BalanceWalker>w;std::unique_ptr<Park>pk=std::make_unique<Park>();std::unique_ptr<Frame>fr=std::make_unique<Frame>(*pk,Frame::DistrictProbeTag{});
 unsigned who=8,k=1;float u,l;V shoulder,hint,wristBase;teef_char::BodyPose base;
 public:D release{};rr::Eye eye{{0,1,0},{0,0,1}};uint64_t verts=0;double maxerr=0,maxJoint=0;int rejections=0;
 Motor(){policy.expected=floor;w=std::make_unique<BalanceWalker>(who,0,floor,policy,flat);for(int i=0;i<30;i++)w->step({},1./60.);base=w->pose();
  auto&S=teef_human::population[who].seg;int j= S[1].a.x>0?1:22;u=(S[j+1].a-S[j].a).length();l=(S[j+2].a-S[j+1].a).length();shoulder=base.arms[k][0];hint=shoulder-Y*.26f+base.right*.17f;
  wristBase=shoulder+base.forward*.35f-Y*.18f+base.right*.035f;
  auto f=poseAt(wristBase,false);release=hand(f);
  fr->eye=base.root+V{0,1,2};teef_human::contactAuditOnly=true;teef_human::draw(*fr,base,who,true);eye=rr::Eye(d3(teef_human::walkAudit.headPoint),d3(base.forward),d3(base.up));
 }
 teef_char::BodyPose poseAt(V wr,bool opened){auto p=base;p.arms[k][1]=teef_human::ik(shoulder,wr,hint,u,l);p.arms[k][2]=wr;p.handClose=opened?.05f:.25f;return p;}
 D hand(const teef_char::BodyPose&p){
  std::vector<V> v;fr->eye=p.root+V{0,1,2};teef_human::contactAuditOnly=true;teef_human::taskSurfaceAudit=&v;teef_human::draw(*fr,p,who,true);teef_human::taskSurfaceAudit=nullptr;
  assert(teef_human::groundAudit.valid&&!v.empty());verts+=v.size();auto &h=teef_human::taskPoseCache().goal[who][0][k];V c{};for(auto i:h.use)c=c+v.at(i);c=c/float(h.use.size());
  // A simple held-ball palm attachment, no finger friction calibration.
  return d3(c+Y*.045f);
 }
 std::pair<teef_char::BodyPose,D> solve(D goal,V start,bool opened=false){
  V wr=start;D observed{};teef_char::BodyPose p;
  for(int i=0;i<10;i++){V d=wr-shoulder;float limit=u+l-.005f;if(d.length()>limit)wr=shoulder+d.normal()*limit;p=poseAt(wr,opened);observed=hand(p);D diff=goal-observed;if(diff.norm()<.00005)break;wr=wr+v3(diff)*.90f;}
  maxerr=std::max(maxerr,(observed-goal).norm());maxJoint=std::max(maxJoint,std::max(fabs((p.arms[k][1]-p.arms[k][0]).length()-u),fabs((p.arms[k][2]-p.arms[k][1]).length()-l)));
  if((observed-goal).norm()>.002)rejections++;return{p,observed};
 }
 Ball throwBall(D desired,std::vector<std::pair<teef_char::BodyPose,D>>*prep=nullptr){
  constexpr double tick=1./60.,T=.10;
  if(prep){for(int i=-6;i<=0;i++){double t=i*tick,offset=((t+T)*(t+T)-T*T)/(2*T);D goal=release+desired*offset;auto a=solve(goal,wristBase+v3(desired*offset));prep->push_back(a);}}
  // The last two accepted source-palm samples give the actual ball release
  // velocity. They are separated by one native 60 Hz tick.
  auto prev=solve(release-desired*tick,wristBase-v3(desired*tick));auto end=solve(release,wristBase);if(prep){(*prep)[prep->size()-2]=prev;prep->back()=end;}return {end.second,(end.second-prev.second)*(1/tick)};
 }
 teef_char::BodyPose follow(D v,double t){
  double f=std::min(.030,t),fade=std::clamp((t-.06)/.3,0.,1.);
  V wr=wristBase+v3(v*(f-f*f/.06));wr=wr*(1-fade)+base.arms[k][2]*fade;
  V d=wr-shoulder;if(d.length()>u+l-.008f)wr=shoulder+d.normal()*(u+l-.008f);
  return poseAt(wr,true);
 }
};
struct Renderer{
 std::unique_ptr<Park> pk=std::make_unique<Park>();std::unique_ptr<Frame> f=std::make_unique<Frame>(*pk,Frame::DistrictProbeTag{});std::shared_ptr<const mm::Mesh> env=envMesh(),sphere=ballMesh();uint64_t frames=0,tex=0;
 Renderer(){f->resolution(1);f->useLuminar=true;assert(f->enableHumanTexmat(true));}
 void render(teef_char::BodyPose p,D ball,FILE*pipe){
  auto&g=*f;g.tris.clear();for(auto&b:g.bins)b.clear();g.image.assign(g.width*g.height,pack({48,62,71}));g.depth.assign(g.image.size(),0);g.texmatShaded.fill(0);for(auto&b:g.humanSamples)b.fill(0);for(auto&b:g.humanLayerReads)b.fill(0);
  V focus{0,.70f,1.55f};g.eye=focus+V{4.6f,1.9f,-1.5f};g.forward=(focus-g.eye).normal();g.right=g.forward.side().normal();g.up=cross(g.right,g.forward).normal();g.focus=950;g.cy=375;g.brixtonMode=false;g.useCharacterShadows=false;g.fogRamp=0;g.wet=0;g.t=12;g.regionalLights={{V{1,4,2},7.f}};
  auto draw=[&](const mm::Mesh&m,D off){for(auto t:m.triangles()){V color{float(t.rgb.r),float(t.rgb.g),float(t.rgb.b)};auto at=[&](D q,int i){return Point{g.camera(v3(q+off)),t.uv[i*2],t.uv[i*2+1],color};};g.tri(at(t.a,0),at(t.b,1),at(t.c,2),t.surface==100?Frame::DIESEL_FIRST:Frame::SOLID);}};
  draw(*env,{});draw(*sphere,ball);
  // A clearly fictional bidirectional fan fixture; no disclosed wind strength.
  V c{-1.75f,.80f,1.62f};g.box(c,{.10f,0,0},Y*.53f,{0,0,.53f},{95,107,112});g.box(c+V{.11f,0,0},{.03f,0,0},Y*.075f,{0,0,.075f},{58,66,70});
  for(int k=0;k<4;k++){double a=k*M_PI/2+frames*.35;V axis{0,float(cos(a)),float(sin(a))},perp{0,float(-sin(a)),float(cos(a))};g.box(c+V{.14f,0,0}+axis*.24f,{.019f,0,0},axis*.19f,perp*.065f,{162,166,164});}
  teef_human::contactAuditOnly=false;teef_human::draw(g,p,8,true);g.raster();++frames;for(auto q:g.texmatShaded)tex+=q;
  std::vector<unsigned char> rgb(g.image.size()*3);for(size_t i=0;i<g.image.size();i++){auto x=g.image[i];rgb[i*3]=x;rgb[i*3+1]=x>>8;rgb[i*3+2]=x>>16;}assert(fwrite(rgb.data(),1,rgb.size(),pipe)==rgb.size());
 }
};
int main(int argc,char**argv){
 assert(teef_human::load());Motor motor;Sensor sensor(motor.eye);std::mt19937 rng(412071);std::uniform_real_distribution<double> windMag(5.5,11.5),guess(-12,12);
 std::ofstream f("trials.csv"),s("samples.csv");f<<std::setprecision(15)<<"case,mode,attempt,wind,hypothesis,vx,vy,vz,release_x,release_y,release_z,cross_x,cross_z,hit,entered,samples,estimate,rmse,hypotheses,known\n";s<<std::setprecision(15)<<"case,mode,attempt,tick,x,y,z\n";
 auto attempt=[&](int c,std::string mode,int i,double w,double hyp,bool blind=false,bool media=false,Renderer*rr=nullptr,FILE*pipe=nullptr){
  D want=aim(motor.release,hyp);std::vector<std::pair<teef_char::BodyPose,D>> prep;Ball b=motor.throwBall(want,media?&prep:nullptr);auto out=fly(b,w,&sensor,blind,media);Fit fit=infer(b,out.observations);
  f<<c<<','<<mode<<','<<i<<','<<w<<','<<hyp<<','<<b.v.x<<','<<b.v.y<<','<<b.v.z<<','<<b.p.x<<','<<b.p.y<<','<<b.p.z<<','<<out.land.cross.x<<','<<out.land.cross.z<<','<<out.land.hit<<','<<out.land.entered<<','<<out.observations.size()<<','<<fit.w<<','<<fit.rmse<<','<<fit.hypotheses<<','<<fit.known<<'\n';
  for(auto a:out.observations)s<<c<<','<<mode<<','<<i<<','<<a.tick<<','<<a.p.x<<','<<a.p.y<<','<<a.p.z<<'\n';
  if(media){for(auto &p:prep){rr->render(p.first,p.second,pipe);}
   for(size_t t=0;t<out.frames.size();t+=2){auto pose=motor.follow(b.v,t/60.);rr->render(pose,out.frames[t].p,pipe);}
  }
  return std::make_pair(out.land,fit);
 };
 int count=argc>1?atoi(argv[1]):80;int first=0,second=0,third=0,random=0;double windError=0;
 for(int i=0;i<count;i++){
  double w=(i%2?1.:-1.)*windMag(rng);auto p=attempt(i,"learn",1,w,0);
  first+=p.first.hit;if(p.first.hit){second++;third++;}else{
   double h=p.second.known?p.second.w:0.;windError+=fabs(h-w);auto z=attempt(i,"learn",2,w,h);second+=z.first.hit;if(z.first.hit)third++;else {auto q=attempt(i,"learn",3,w,z.second.known?z.second.w:h);third+=q.first.hit;}
  }
  auto g=attempt(i,"guess",1,w,guess(rng));random+=g.first.hit;
 }
 // Adversarial observability and changed-world controls.
 auto blind=attempt(1000,"blind",1,9.25,0,true);auto blind2=attempt(1000,"blind",2,9.25,blind.second.known?blind.second.w:0,true);
 auto sh=attempt(1001,"changed",1,8.5,0);auto sh2=attempt(1001,"changed",2,-9.5,sh.second.w);auto sh3=attempt(1001,"changed",3,-9.5,sh2.second.w);
 uint64_t mediaFrames=0,tex=0;
 if(argc>2){Renderer rr;FILE*pipe=popen("ffmpeg -v error -y -f rawvideo -pix_fmt rgb24 -s 1280x720 -r 30 -i - -an -c:v libx264 -pix_fmt yuv420p -crf 23 -threads 2 -movflags +faststart demo.mp4","w");assert(pipe);
  auto a=attempt(2000,"demo",1,9.25,0,false,true,&rr,pipe);int split=rr.frames;auto b=attempt(2000,"demo",2,9.25,a.second.w,false,true,&rr,pipe);std::ofstream v("video-receipt.txt");v<<split<<" "<<rr.frames<<" "<<a.first.hit<<" "<<b.first.hit<<"\n";
  assert(pclose(pipe)==0);mediaFrames=rr.frames;tex=rr.tex;
 }
 std::cout<<"cases="<<count<<" initial="<<first<<" within2="<<second<<" within3="<<third<<" randomGuess="<<random<<" blind="<<blind.first.hit<<","<<blind2.first.hit<<" changed="<<sh.first.hit<<","<<sh2.first.hit<<","<<sh3.first.hit<<" mean_abs_wind_error="<<windError/std::max(1,count)<<" vertices="<<motor.verts<<" corrections="<<motor.rejections<<" max_hand_error="<<motor.maxerr<<" maxjoint="<<motor.maxJoint<<" ray_tri="<<sensor.rays.tri<<" visible_samples="<<sensor.samples<<" frames="<<mediaFrames<<" texmat="<<tex<<"\n";
}
