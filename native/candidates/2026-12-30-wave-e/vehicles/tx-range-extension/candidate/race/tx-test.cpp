#include <cassert>
#include "render.hpp"
#include "east_terrain.hpp"
#include "route-surfaces.hpp"
#include "race.hpp"
#include <chrono>
#include <iostream>
#include <iomanip>
#include <cstring>
double now(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
struct GroundSample{double h;int role;bool valid;double gripScale=1.;};
unsigned checks=0;
void check(bool pass,const char*why,int i){++checks;if(!pass){std::cerr<<"FAIL "<<why<<" tick "<<i<<" check "<<checks<<"\n";std::abort();}}
int main(int argc,char**argv){
 using namespace race;std::string mode=argc>1?argv[1]:"mapped";bool split=mode=="split",full=mode=="full",empty=mode=="empty",map=mode=="mapped";bool legacy=mode=="legacy";
 teef_east::TerrainLayer terrain("assets/route-terrain.tld");RouteSurfaces surfaces;Course c;
 check(terrain.ready&&surfaces.load("assets",terrain)&&c.load("course.txt"),"actual source course",0);
 auto ground=[&](V p){auto q=terrain.sample(p);int role=surfaces.roleAt(p);return GroundSample{q.valid?(role>=0?surfaces.level(p,role,terrain):q.h):0.,role,q.valid};};
 Vehicle v;v.setup(c,ground(c.p[0]).h);const char*sha="8c800fc40fa3941c5d417f6608475e11da2947ce6451a0e61030e11790a62348";
 if(legacy){check(v.configureMiniDriver75(MiniManualSpec::meshSha256)&&v.initialise(ground),"legacy",0);for(int i=0;i<600;i++){check(v.advance(v.autopilot(c),c,ground),"legacy step",i);std::cout<<std::setprecision(17)<<v.X<<','<<v.Z<<','<<v.U<<','<<v.W<<','<<v.yaw<<','<<v.loads[0]<<','<<v.loads[3]<<','<<v.ice.omega<<'\n';}return 0;}
 auto prior=v;check(!v.configureTaxiTX2017("wrong",.5),"wrong SHA rejected",0);check(!std::memcmp(&v,&prior,sizeof v),"wrong SHA atomic",0);
 Vehicle unladen=v;check(unladen.configureTaxiTX2017(sha,.5,false)&&unladen.initialise(ground),"unladen",0);
 check(unladen.mass==2230.,"unladen 2230",0);
 check(v.configureTaxiTX2017(sha,empty?0.:full?1.:.5)&&v.initialise(ground),"loaded exact source candidate",0);check(v.mass==2305.,"MIRO 2305 no double count",0);check(v.cfg.front+v.cfg.rear>2.9859&&v.cfg.front+v.cfg.rear<2.9861,"source wheelbase",0);
 // Request-envelope checks at stationary, 60%, and 101% rated motor rpm. Isolated, not road top-speed qualification.
 if(!empty&&!full){auto b=v.bus;double speed[4]{},lng[4]{},cap[4]{1e5,1e5,1e5,1e5},scale[4]{1,1,1,1};b.requestControlled(1.,0.,speed,lng,cap,scale,0.,step);
 check(std::abs((b.drive[2]+b.drive[3])/(b.ratio*b.gear)-255.)<1e-9,"static rated request",0);
 const double radps=11500.*6.283185307179586/60./b.ratio;
 for(auto&w:speed)w=.60*radps;b.requestControlled(1.,0.,speed,lng,cap,scale,0.,step);
 check((b.drive[2]+b.drive[3])*speed[2]/b.gear<=110000.,"rated power envelope at speed",0);
 for(auto&w:speed)w=1.01*radps;b.requestControlled(1.,0.,speed,lng,cap,scale,0.,step);
 check(b.drive[2]==0.&&b.drive[3]==0.,"zero positive drive above rated motor speed",0);}

 double sum=0;for(int k=0;k<4;k++)sum+=v.terraLoaded.wheelNormalN[k];check(std::abs(sum-v.mass*9.80665)<1e-6,"static weight identity",0);check(v.terraLoaded.wheelNormalN[1]>v.terraLoaded.wheelNormalN[0]&&v.terraLoaded.wheelNormalN[3]>v.terraLoaded.wheelNormalN[2],"right seat weight transfer",0);
 fprintf(stderr,"MIRO %.3f kg vs unloaded %.3f kg shift %.7f/%.7f static %.4f %.4f %.4f %.4f\n",v.mass,unladen.mass,v.terraLoaded.longitudinalCG_shift,v.terraLoaded.lateralCG,v.terraLoaded.wheelNormalN[0],v.terraLoaded.wheelNormalN[1],v.terraLoaded.wheelNormalN[2],v.terraLoaded.wheelNormalN[3]);
 auto refuse=[&](InputCmd in,auto sampler,const char*label){Vehicle before=v;check(!v.advance(in,c,sampler),label,0);check(std::memcmp(&before,&v,sizeof(Vehicle))==0,"byte exact rollback",0);};
 refuse({0,NAN,0,1},ground,"nonfinite cmd");unsigned calls=0;auto invalidFourth=[&](V p){auto q=ground(p);if(++calls==4)q.gripScale=NAN;return q;};refuse({0,.3,0,1},invalidFourth,"invalid fourth grip");
 double maxR=0,maxForce=0,maxEllipse=0,maxMotorPower=0,maxTorque=0,maxSlip=0;unsigned driven=0,braked=0,regenTicks=0;double peak=0;
 const int limit=map?36000:4800;
 std::cout<<"tick,U,W,nFL,nFR,nRL,nRR,pitch,roll,storedJ,drawJ,regenJ,lossJ,fricJ,diffHeatJ,torqueRL,torqueRR\n";
 for(int i=0;i<limit;i++){
  auto input=v.autopilot(c);if(!map){input.throttle=empty?.9:(full?0.:(i<1200?.65:0.));input.brake=full?.75:(i>=1200&&!empty?.65:0.);}
  if(full&&i==0){/* give repeatable physical initial moving state for full-SOC brake, not a normal start */ v.U=5.;for(auto&w:v.omega)w=5./v.bus.rad;}
  unsigned hub=0;auto sample=[&](V p){auto q=ground(p);if(split&&(hub++%4==2))q.gripScale=.3;return q;};
  check(v.advance(input,c,sample),"native step",i);auto&b=v.bus;
  check(b.calls==unsigned(i+1)&&v.ticks==i+1,"one commit",i);
  check(v.singleForceResidual<1e-6&&v.maxEllipseExcess<1e-8,"single momentum force/shared ellipse",i);
  check(b.drive[0]==0&&b.drive[1]==0&&b.drive[2]==b.drive[3],"rear axle only, equal motor split",i);
  check(b.stored>=-1e-8&&b.stored<=b.capacity+1e-8&&b.cumulativeLoss>=0,"battery bounds",i);
  check(std::abs((b.stored-b.initialStored)-(b.cumulativeCharge-b.cumulativeDischarge))<.0003,"cumulative storage",i);
  check(b.differentialHeat>=0&&std::abs(b.differentialImpulse)<1e-10&&std::abs(b.aggregateWheelResidual)<1e-6,"passive differential and exact impulse work",i);
  double mp=b.driveWork/(step*b.gear);maxMotorPower=std::max(maxMotorPower,mp);maxTorque=std::max(maxTorque,(std::abs(b.drive[2])+std::abs(b.drive[3]))/(b.ratio*b.gear));check(mp<=110000.0001&&maxTorque<=255.000001,"OEM motor caps (not measured map)",i);
  check(b.peakCharge<=45000.0001&&b.peakDraw<=110000./b.motor+.001,"scenario battery power caps",i);
  for(int j=0;j<4;j++){check(v.loads[j]>0&&std::isfinite(v.omega[j])&&std::isfinite(v.spin[j]),"wheel contact",i);maxSlip=std::max(maxSlip,std::abs(v.slip[j]));}
  maxR=std::max(maxR,b.whResidual);maxForce=std::max(maxForce,v.singleForceResidual);maxEllipse=std::max(maxEllipse,v.maxEllipseExcess);peak=std::max(peak,v.speed());driven+=b.driveWork>0;braked+=b.frictionWork>0;regenTicks+=b.regenWork>0;
  if(i%24==0)std::cout<<std::setprecision(14)<<i<<','<<v.U<<','<<v.W<<','<<v.loads[0]<<','<<v.loads[1]<<','<<v.loads[2]<<','<<v.loads[3]<<','<<v.state.q[1]<<','<<v.state.q[2]<<','<<b.stored<<','<<b.cumulativeDischarge<<','<<b.cumulativeCharge<<','<<b.cumulativeLoss<<','<<b.cumulativeFriction<<','<<b.cumulativeDifferentialHeat<<','<<b.drive[2]<<','<<b.drive[3]<<'\n';
  if(map&&v.laps>=2)break;
 }
 check(v.txHighSpeedSlip<=.160001&&v.txPredictError<1e-9,"TX rolling slip predictor",v.ticks);
 if(map)check(v.laps>=2&&v.off==0&&v.barrier==0&&driven>0&&regenTicks>0,"two clean source mapped laps",v.ticks);
 if(split)check(braked>0&&regenTicks>0&&v.speed()<.15,"split grip stops",v.ticks);
 if(full)check(v.bus.cumulativeCharge==0&&v.bus.cumulativeDischarge==0&&v.bus.cumulativeFriction>0,"full battery friction-only",v.ticks);
 if(empty)check(v.bus.cumulativeDischarge==0&&v.bus.cumulativeCharge==0,"empty battery no propulsion",v.ticks);
 std::cerr<<std::setprecision(12)<<"PASS "<<mode<<" ticks "<<v.ticks<<" checks "<<checks<<" laps "<<v.laps<<" best "<<v.best<<" peakSpeed "<<peak<<" finalSpeed "<<v.speed()<<" off "<<v.off<<" barrier "<<v.barrier<<" motorPower "<<maxMotorPower<<" motorTorque "<<maxTorque<<" discharge "<<v.bus.cumulativeDischarge<<" charge "<<v.bus.cumulativeCharge<<" friction "<<v.bus.cumulativeFriction<<" tc "<<v.txTcTicks<<" abs "<<v.txAbsTicks<<" rollingSlip "<<v.txHighSpeedSlip<<" prediction "<<v.txPredictError<<" maxSlip "<<maxSlip<<" wheelResidual "<<maxR<<" forceResidual "<<maxForce<<" ellipseResidual "<<maxEllipse<<"\n";
}
