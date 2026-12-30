// Three-body, non-injurious isometric/isotonic strength contest using a common mechanical carriage.
#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-sensory.hpp"
#include <cassert>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
using ri::P;
constexpr double tugDt=1./60.,goal=.12,carriageMass=24.,drag=340.,spring=40.;
struct GripResult {
 bool valid=false;double mass=0,normal=0,capFriction=0,capMoment=0,handGap[2]{},comZ=0,supportLo=0,supportHi=0,handleY=0,copZ=0,footZ[2]{},footLoad[2]{},momentResidual=0,stretch[2]{},torso=0;uint64_t verts=0;
 teef_char::BodyPose pose{};
};
struct Athlete{
 int id,sign;double weight,strength,mu,effort=0,fatigue=0,force=0,feedback=0,prior=0,mechanicalWork=0;
 double offX,offZ,stagger;unsigned who;bool enabled=true,noGrip=false;
 ri::Floor floor=[](double,double){return 0.;};std::function<float(V)> flat=[](V){return 0.f;};ri::GroundControl policy;
 std::unique_ptr<BalanceWalker> w;teef_char::BodyPose neutral{};V centre{};GripResult last;
 Athlete(int i,int d,double bw,double cap,double friction,double s,double x,double z,unsigned rig):id(i),sign(d),weight(bw),strength(cap),mu(friction),offX(x),offZ(z),stagger(s),who(rig){
  policy.expected=floor;w=std::make_unique<BalanceWalker>(who,0,floor,policy,flat);
  for(int t=0;t<30;t++)w->step({},tugDt);neutral=w->pose();
  // Authored stationary sport stance has the same native ankle/hinge/ground acceptance
  // path as ordinary movement, without interpolated action clips.
  auto&p=neutral;
  p.legs[0][2]=p.legs[0][2]+p.forward*float(stagger);
  p.legs[1][2]=p.legs[1][2]-p.forward*float(stagger);
  V lower=Y*(-.045f);p.pelvis=p.pelvis+lower;p.chest=p.chest+lower;p.neck=p.neck+lower;
  for(int k=0;k<2;k++){p.legs[k][0]=p.legs[k][0]+lower;p.legs[k][1]=p.legs[k][1]+lower;for(int j=0;j<3;j++)p.arms[k][j]=p.arms[k][j]+lower;}
  float reach=10;auto&S=teef_human::population[who].seg;for(int j:{1,22})reach=std::min(reach,(S[j+1].a-S[j].a).length()+(S[j+2].a-S[j+1].a).length());
  centre=(p.arms[0][0]+p.arms[1][0])*.5f+p.forward*(.60f*reach)-Y*(.50f*reach);
  p.bodyWeight=weight;p.supportShare[0]=.5;p.supportShare[1]=.5;
 }
 GripResult solve(double q,Frame&fr,bool audit,double applied=-1){
  using namespace teef_human;
  GripResult out;auto p=neutral;
  // The shared carriage moves by q in world Z; facing direction maps its exact
  // attached handle position to each source body's local station frame.
  p.workCentre=centre+p.forward*float(-sign*q);p.workHalf={.125f,.081f,.101f};
  p.workRight=p.right;p.workForward=p.forward;p.workTask=true;p.workChain=true;
  p.workAim[0]=p.workAim[1]=noGrip?0:1;
  p.workCurl[0]=p.workCurl[1]=noGrip?.05f:.22f;
  // Bounded trunk lean changes with each athlete's own previous load feedback.
  // Feet remain planted. Do not translate a planted source mesh to fabricate work.
  p.workPitch=float(-std::clamp(feedback/weight*.24,0.,.085));
  p.workAdvance[0]=p.workAdvance[1]=.012f;p.workLift[0]=p.workLift[1]=.005f;
  p.workKg=0;p.workLoadFraction=0;p.bodyWeight=weight;
  teef_char::BodyPose fitted=p;GroundReport gr;
  if(!resolveGround(fitted,who,0,gr)||!WalkHinge::fit(fitted,who)||!taskNativeSolve(fitted,who,0))return out;
  AcceptedSensorSample s;if(!sampleAccepted(fitted,gr,w->sample(),who,s))return out;
  auto bal=measureBalance(fitted,gr,s,who,weight/9.81);if(!bal.valid)return out;
  // Obtain each real sampled sole load-centroid. The front/rear load split
  // resolves the horizontal hand force moment in the quasi-static body model.
  auto centres=[&](){for(int k=0;k<2;k++){double n=0,m=0;for(auto cell:gr.cells[k]){n+=cell.vertical;m+=cell.vertical*cell.world.z;}if(n<=0)return false;out.footZ[k]=m/n;out.footLoad[k]=n;}return true;};
  if(!centres())return out;
  if(applied>=0){
   double desired=bal.com.z+applied*p.workCentre.y/weight,den=out.footZ[0]-out.footZ[1];if(fabs(den)<1e-5)return out;
   p.supportShare[0]=std::clamp((desired-out.footZ[1])/den,.03,.97);p.supportShare[1]=1-p.supportShare[0];
   fitted=p;gr=GroundReport{};
   if(!resolveGround(fitted,who,0,gr)||!WalkHinge::fit(fitted,who)||!taskNativeSolve(fitted,who,0)||!sampleAccepted(fitted,gr,w->sample(),who,s))return out;
   bal=measureBalance(fitted,gr,s,who,weight/9.81);if(!bal.valid||!centres())return out;
  }
  out.mass=bal.mass;out.normal=gr.vertical[0]+gr.vertical[1];out.capFriction=mu*out.normal;
  out.comZ=bal.com.z;out.supportLo=1e6;out.supportHi=-1e6;for(auto c:bal.hull){out.supportLo=std::min(out.supportLo,c.z);out.supportHi=std::max(out.supportHi,c.z);}
  out.handleY=p.workCentre.y;
  double maxCop=.97*std::max(out.footZ[0],out.footZ[1])+.03*std::min(out.footZ[0],out.footZ[1]);
  out.capMoment=std::max(0.,(maxCop-out.comZ)*out.normal/std::max(.2,out.handleY));
  out.copZ=(out.footLoad[0]*out.footZ[0]+out.footLoad[1]*out.footZ[1])/out.normal;
  if(applied>=0)out.momentResidual=(out.copZ-out.comZ)*out.normal-applied*out.handleY;
  out.torso=p.workPitch;
  // Entry points use the actual native source-skin vertices, not proxy hand boxes.
  std::vector<V> vv;fr.eye=p.root+V{0,1,2};contactAuditOnly=true;taskSurfaceAudit=&vv;draw(fr,p,who,true);taskSurfaceAudit=nullptr;
  if(!groundAudit.valid||vv.size()!=population[who].lod[0].v.size())return out;
  out.verts=vv.size();const auto& cache=taskPoseCache().goal[who][0];
  for(int k=0;k<2;k++){
   double side=k?1.:-1.,best=1e6;int count=0;
   for(unsigned idx:cache[k].use){auto v=vv.at(idx)-p.workCentre;double x=v.dot(p.workRight)*side,y=v.dot(p.up),z=v.dot(p.workForward);
    if(fabs(y)<=p.workHalf.y+.018&&fabs(z)<=p.workHalf.z+.018){best=std::min(best,fabs(x-p.workHalf.x));count++;}}
   out.handGap[k]=best;out.stretch[k]=(fitted.arms[k][2]-fitted.arms[k][0]).length();
  }
  out.pose=p;out.valid=!noGrip&&std::min(gr.vertical[0],gr.vertical[1])>1&&std::max(out.handGap[0],out.handGap[1])<.014&&out.capMoment>0;
  return out;
 }
 double proposal(double q,double v,GripResult g){
  // A local effort governor uses own target displacement, observed direction,
  // own applied tension and current load capacity; no opponent strength is supplied.
  double err=goal-sign*q,adverse=std::max(0.,-sign*v);
  double req=std::clamp(.64+1.8*err+2.0*adverse+.12*feedback/std::max(1.,strength),0.,1.);
  effort+=std::clamp(req-effort,-2.4*tugDt,1.35*tugDt);
  fatigue=std::clamp(fatigue+tugDt*(.028*effort*effort-.009*(1-effort)),0.,.45);
  double cap=std::min({strength*(1-fatigue),g.capFriction,g.capMoment});
  force=enabled&&g.valid?std::max(0.,effort*cap):0.;
  return sign*force;
 }
};
// Local-to-world source pose transform, same actual native source geometry on all three.
V worldVector(V v,const Athlete&a){return a.sign<0?v:V{-v.x,v.y,-v.z};}
V worldPoint(V v,const Athlete&a){return worldVector(v,a)+V{float(a.offX),0,float(a.offZ)};}
teef_char::BodyPose place(teef_char::BodyPose p,const Athlete&a){
 for(auto v:{&p.centre,&p.root,&p.pelvis,&p.chest,&p.neck,&p.workCentre,&p.carryCentre})*v=worldPoint(*v,a);
 for(auto v:{&p.forward,&p.right,&p.up,&p.workForward,&p.workRight})*v=worldVector(*v,a);
 for(int k=0;k<2;k++){for(int j=0;j<3;j++){p.arms[k][j]=worldPoint(p.arms[k][j],a);p.legs[k][j]=worldPoint(p.legs[k][j],a);}p.carryHandle[k]=worldPoint(p.carryHandle[k],a);p.shoeUp[k]=worldVector(p.shoeUp[k],a);p.shoeForward[k]=worldVector(p.shoeForward[k],a);}return p;
}
struct Render{
 std::unique_ptr<Park>pk=std::make_unique<Park>();std::unique_ptr<Frame> f=std::make_unique<Frame>(*pk,Frame::DistrictProbeTag{});uint64_t frames=0,tex=0;
 Render(){f->resolution(1);f->useLuminar=true;assert(f->enableHumanTexmat(true));}
 void rod(V a,V b,V c=V{204,180,110}){V d=b-a;float l=d.length();if(l<.001)return;V z=d.normal(),x=cross(Y,z).normal();if(x.length()<.5)x={1,0,0};V y=cross(z,x).normal();f->box((a+b)*.5f,x*.025f,y*.025f,z*(l*.5f),c);}
 void draw(Athlete&a,Athlete&b,Athlete&c,double q,FILE*pipe){
  auto&g=*f;g.tris.clear();for(auto&bin:g.bins)bin.clear();g.image.assign(g.width*g.height,pack({42,55,65}));g.depth.assign(g.image.size(),0);g.texmatShaded.fill(0);for(auto&v:g.humanSamples)v.fill(0);for(auto&v:g.humanLayerReads)v.fill(0);
  V focus{0,.7f,0};g.eye=focus+V{4.5f,2.4f,-3.75f};g.forward=(focus-g.eye).normal();g.right=g.forward.side().normal();g.up=cross(g.right,g.forward).normal();g.focus=940;g.cy=375;g.brixtonMode=false;g.useCharacterShadows=false;g.fogRamp=0;g.wet=0;g.t=12;g.regionalLights={{V{1,5,1},7.f}};
  g.face({-2.4f,0,-2.6f},{2.4f,0,-2.6f},{2.4f,0,2.6f},{-2.4f,0,2.6f},{94,110,119},Frame::DIESEL_FIRST);
  g.box({0,.012f,float(-goal)},{1.60f,0,0},Y*.012f,{0,0,.018f},{65,207,144});g.box({0,.012f,float(goal)},{1.60f,0,0},Y*.012f,{0,0,.018f},{224,100,62});
  V joint{0,.89f,float(q)};
  // Rigid physical Y-frame: three individual handles are fixed offsets on one slider.
  for(auto v:{&a,&b,&c}){
   auto p=place(v->last.pose,*v);V h=p.workCentre;
   rod(joint,h);g.box(h,p.workRight*p.workHalf.x,Y*p.workHalf.y,p.workForward*p.workHalf.z,{169,139,76});
   teef_human::contactAuditOnly=false;teef_human::draw(g,p,v->who,true);
  }
  g.box(joint,{.13f,0,0},Y*.055f,{0,0,.09f},{70,143,170});
  g.raster();++frames;for(auto n:g.texmatShaded)tex+=n;
  std::vector<unsigned char> rgb(g.image.size()*3);for(size_t i=0;i<g.image.size();i++){auto x=g.image[i];rgb[3*i]=x;rgb[3*i+1]=x>>8;rgb[3*i+2]=x>>16;}assert(fwrite(rgb.data(),1,rgb.size(),pipe)==rgb.size());
 }
};
int main(int argc,char**argv){
 int mode=argc>1?atoi(argv[1]):0;bool media=argc>2;assert(teef_human::load());
 // Fictional configured exercise profiles, not measurements of real people.
 Athlete a(0,-1,1040,mode==1?70:240,mode==4?.035:.60,.23,0,-1.05,8);
 Athlete b(1,1,650,85,.60,.15,-.58,1.05,8);
 Athlete c(2,1,650,80,.60,.15,.58,1.05,8);
 if(mode==2)c.enabled=false;if(mode==3)a.noGrip=true;
 auto pk=std::make_unique<Park>();auto fr=std::make_unique<Frame>(*pk,Frame::DistrictProbeTag{});
 double q=0,v=0,maximumResidual=0,work=0,loss=0,energyError=0,maxA=0,maxB=0,maxC=0;uint64_t verts=0;int outcome=0,finish=-1,simul=0,both=0,invalid=0;
 std::ofstream f("trace.csv");f<<std::setprecision(17)<<"tick,q,v,FA,FB,FC,net,friction,accel,actA,actB,actC,fatA,fatB,fatC,capA,capB,capC,gripA,gripB,gripC,normalA,normalB,normalC,momentA,momentB,momentC,agap0,agap1,bgap0,bgap1,cgap0,cgap1,comA,supportLoA,supportHiA,handleYA,forceResidual,energyResidual,copA,copB,copC,loadA0,loadA1,loadB0,loadB1,loadC0,loadC1,momResidualA,momResidualB,momResidualC,capFrictA,capFrictB,capFrictC\n";
 std::unique_ptr<Render> rr;FILE*pipe=nullptr;if(media){rr=std::make_unique<Render>();pipe=popen("ffmpeg -v error -y -f rawvideo -pix_fmt rgb24 -s 1280x720 -r 20 -i - -an -c:v libx264 -crf 23 -pix_fmt yuv420p -threads 2 -movflags +faststart tug.mp4","w");assert(pipe);}
 for(int t=0;t<480;t++){
  a.last=a.solve(q,*fr,true);b.last=b.solve(q,*fr,true);c.last=c.solve(q,*fr,true);
  verts+=a.last.verts+b.last.verts+c.last.verts;
  invalid+=(!a.last.valid&&!a.noGrip)+!b.last.valid+!c.last.valid;
  double fa=a.proposal(q,v,a.last),fb=b.proposal(q,v,b.last),fc=c.proposal(q,v,c.last);
  // Coupled Newton integration: all three exert loads on one physical coordinate.
  // Opposite equal load is registered in each athlete's local effort and support gate.
  // Body positions remain fixed by the explicit quasi-static planted supports.
  // Resolve each actual proposed hand load back into the two planted soles.
  // No force may be committed if physical grip or support admission fails.
  a.last=a.solve(q,*fr,true,std::abs(fa));b.last=b.solve(q,*fr,true,std::abs(fb));c.last=c.solve(q,*fr,true,std::abs(fc));
  verts+=a.last.verts+b.last.verts+c.last.verts;
  if((fa&&(!a.last.valid||fabs(a.last.momentResidual)>.06))||(fb&&(!b.last.valid||fabs(b.last.momentResidual)>.06))||(fc&&(!c.last.valid||fabs(c.last.momentResidual)>.06))){std::cerr<<"support rejected "<<t<<" "<<a.last.momentResidual<<" "<<b.last.momentResidual<<" "<<c.last.momentResidual<<"\n";return 3;}
  double damping=-drag*v-spring*q,net=fa+fb+fc+damping,accel=net/carriageMass;
  double nq=q+v*tugDt+.5*accel*tugDt*tugDt,nv=v+accel*tugDt,dx=nq-q;
  double residual=carriageMass*(nv-v)/tugDt-net;
  double dE=.5*carriageMass*(nv*nv-v*v)+.5*spring*(nq*nq-q*q);
  double drive=(fa+fb+fc)*dx;double dis=drag*v*dx;
  energyError=std::max(energyError,std::abs(dE-(drive-dis)));
  maximumResidual=std::max(maximumResidual,std::abs(residual));work+=drive;loss+=dis;
  a.feedback=std::abs(fa);b.feedback=std::abs(fb);c.feedback=std::abs(fc);a.mechanicalWork+=fa*dx;b.mechanicalWork+=fb*dx;c.mechanicalWork+=fc*dx;
  maxA=std::max(maxA,-fa);maxB=std::max(maxB,fb);maxC=std::max(maxC,fc);both+=fb>1&&fc>1;simul+=fa<-1&&fb>1&&fc>1;
  f<<t<<','<<q<<','<<v<<','<<fa<<','<<fb<<','<<fc<<','<<net<<','<<damping<<','<<accel<<','<<a.effort<<','<<b.effort<<','<<c.effort<<','<<a.fatigue<<','<<b.fatigue<<','<<c.fatigue<<','<<a.strength<<','<<b.strength<<','<<c.strength<<','<<a.last.valid<<','<<b.last.valid<<','<<c.last.valid<<','<<a.last.normal<<','<<b.last.normal<<','<<c.last.normal<<','<<a.last.capMoment<<','<<b.last.capMoment<<','<<c.last.capMoment<<','<<a.last.handGap[0]<<','<<a.last.handGap[1]<<','<<b.last.handGap[0]<<','<<b.last.handGap[1]<<','<<c.last.handGap[0]<<','<<c.last.handGap[1]<<','<<a.last.comZ<<','<<a.last.supportLo<<','<<a.last.supportHi<<','<<a.last.handleY<<','<<residual<<','<<dE-(drive-dis)<<','<<a.last.copZ<<','<<b.last.copZ<<','<<c.last.copZ<<','<<a.last.footLoad[0]<<','<<a.last.footLoad[1]<<','<<b.last.footLoad[0]<<','<<b.last.footLoad[1]<<','<<c.last.footLoad[0]<<','<<c.last.footLoad[1]<<','<<a.last.momentResidual<<','<<b.last.momentResidual<<','<<c.last.momentResidual<<','<<a.last.capFriction<<','<<b.last.capFriction<<','<<c.last.capFriction<<'\n';
  if(media&&t%3==0)rr->draw(a,b,c,q,pipe);
  if(nq<=-goal||nq>=goal){outcome=nq<=-goal?1:-1;finish=t;break;}
  q=nq;v=nv;
 }
 if(pipe)assert(pclose(pipe)==0);
 std::cout<<std::setprecision(12)<<"mode="<<mode<<" outcome="<<outcome<<" finish="<<finish<<" q="<<q<<" maxA="<<maxA<<" maxB="<<maxB<<" maxC="<<maxC<<" simultaneous="<<simul<<" both="<<both<<" invalid="<<invalid<<" verts="<<verts<<" forceResidual="<<maximumResidual<<" energyResidual="<<energyError<<" workA="<<a.mechanicalWork<<" workB="<<b.mechanicalWork<<" workC="<<c.mechanicalWork<<" frames="<<(rr?rr->frames:0)<<" texmat="<<(rr?rr->tex:0)<<"\n";
}
