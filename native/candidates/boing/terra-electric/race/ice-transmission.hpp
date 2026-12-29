#pragma once
// Illustrative 6-forward-ratio, single-clutch, open differential transmission.
// Ratio is dimensionless positive reduction. Neutral has no shaft contact.
// All physical updates consume/return angular impulses on the existing crank
// and wheel inertias; selection changes no angular speed or kinetic energy.
struct IceTransmission {
 bool miniManual=false;
 double ratioFor(int g)const{return miniManual?MiniManualSpec::ratio(g):ratios[g];}
 static constexpr double ratios[7]={0.,12.4,8.3,5.55,4.25,3.4,2.85};
 static constexpr int releaseTicks=29,neutralTicks=19,engageTicks=39,minHoldTicks=144;
 int gear=1,target=1,shiftTick=0,held=0; // shiftTick 0 means engaged except neutral
 int requested=-1; // -1 automatic; 0 neutral; 1..6 explicit; reverse unsupported
 double clutch=1.,usedRatio=12.4,workResidual=0.,lastHeat=0.,lastWheelWork=0.,lastEngineWork=0.;
 double maxResidual=0.,lastImpulse=0.;
 unsigned long long shifts=0,neutralSamples=0,upshifts=0,downshifts=0,shiftTicks=0;
 bool requestGear(int q){if(q< -1||q>6)return false;requested=q;return true;}
 bool shifting()const{return shiftTick>0;}
 static double rpm(double w){return w*30./Ice::pi;}
 int nextGear(const Ice&i,const double*w,double throttle,double brake)const{
  const double output=std::max(0.,(w[0]+w[1])*.5);
  int wanted=gear;
  if(requested>=0)wanted=requested;
  else if(gear==0)wanted=1;
  else if(held>=minHoldTicks){
    const double crankrpm=rpm(i.omega);
    if(gear<6&&throttle>.12&&brake<.2&&rpm(output*ratioFor(gear))>2700.+1600.*throttle
       && crankrpm>2500.+1200.*throttle)wanted=gear+1;
    else if(gear>1&&rpm(output*ratioFor(gear))<(throttle>.6?2100.:1450.)
       &&rpm(output*ratioFor(gear-1))<4800.)wanted=gear-1;
  }
  // Downshift admission uses actual wheel speed; no impossible crank-speed
  // selection, even while clutch is open. Check again at ratio swap.
  if(wanted>0&&rpm(output*ratioFor(wanted))>6100.)wanted=gear;
  return wanted;
 }
 bool step(Ice&i,double throttle,double brake,const double* wheels,double dt,double driveCap,double dragCap){
  if(!(std::isfinite(throttle)&&std::isfinite(brake)&&std::isfinite(driveCap)&&std::isfinite(dragCap)&&driveCap>=0&&dragCap>=0&&dt==1./240.))return false;
  if(gear<0||gear>6||target<0||target>6||requested< -1||requested>6)return false;
  for(int j=0;j<4;j++)if(!std::isfinite(wheels[j]))return false;
  if(!shifting()){
    int wanted=nextGear(i,wheels,throttle,brake);
    if(wanted!=gear){target=wanted;shiftTick=1;}
    else if(held<minHoldTicks)held++;
  }
  if(shiftTick){
    shiftTicks++;
    if(shiftTick<=releaseTicks)clutch=1.-double(shiftTick)/releaseTicks;
    else if(shiftTick<=releaseTicks+neutralTicks){
      clutch=0.;
      // Admit the actual ratio only while disconnected. No energy event.
      if(shiftTick==releaseTicks+neutralTicks){
        const double output=std::max(0.,(wheels[0]+wheels[1])*.5);
        if(target>0&&rpm(output*ratioFor(target))>6100.)target=gear;
        if(gear!=target){upshifts+=target>gear&&gear>0;downshifts+=target<gear&&target>0;shifts++;gear=target;}
      }
    }else clutch=double(shiftTick-releaseTicks-neutralTicks)/engageTicks;
    if(shiftTick==releaseTicks+neutralTicks+engageTicks){shiftTick=0;held=0;clutch=1.;}else shiftTick++;
  }else clutch=1.;
  if(gear==0)clutch=0.;
  usedRatio=ratioFor(gear);
  const double h=dt/4.,ratio=usedRatio;
  const double oldOmega=i.omega,oldTheta=i.theta;
  double totalGas=0.,totalFriction=0.,totalHeat=0.,sumJ=0.,engineWork=0.;
  double w[2]={wheels[0],wheels[1]},initial[2]={w[0],w[1]};
  throttle=std::clamp(throttle,0.,1.);brake=std::clamp(brake,0.,1.);
  // While shifting the disconnected crank gets only a bounded fraction of
  // requested fuel; no forced rev match. Neutral remains controllable.
  const double load=throttle*(1.-brake)*(gear!=0?(.25+.75*clutch):1.);
  i.load=load;i.lastClutch=0.;
  for(int k=0;k<4;k++){
    const double shaft=ratio*(w[0]+w[1])*.5;
    const double idle=std::clamp((900.*Ice::pi/30.-i.omega)*.027,0.,.45);
    const double requestedFuel=ratio>0.&&clutch>0.?std::min(load,2.*driveCap/(ratio*(miniManual?300.:155.))):load;
    double gas=miniManual?MiniManualSpec::combustion(i.theta,i.omega,std::max(requestedFuel,idle)):Ice::combustion(i.theta,i.omega,std::max(requestedFuel,idle));
    if(i.omega>=Ice::redline*.98)gas*=std::clamp((Ice::redline-i.omega)/(Ice::redline*.02),0.,1.);
    const double friction=std::min(3.+.025*i.omega,gas+Ice::I*i.omega/h);
    const double before=i.omega,driven=before+(gas-friction)*h/Ice::I;
    totalGas+=gas*(before+driven)*.5*h;totalFriction+=friction*(before+driven)*.5*h;
    double J=0.;
    if(ratio>0.&&clutch>0.){
      const double movement=std::clamp((std::abs(shaft)-35.)/45.,0.,1.);
      const double engagement=std::max(load,movement*(1.-brake))*clutch;
      const double cap=(miniManual?330.:140.)*engagement*h,rel=driven-shaft;
      const double inverse=1./Ice::I+ratio*ratio/(2.*Ice::wheelI);
      const double positive=std::min({cap,std::max(0.,Ice::I*(driven-750.*Ice::pi/30.)),2.*driveCap*h/ratio});
      const double negative=std::min({cap,2.*dragCap*h/ratio,std::max(0.,Ice::I*(Ice::redline-driven))});
      J=std::clamp(rel/inverse,-negative,positive);
      const double heat=J*(rel-.5*J*inverse);
      if(!std::isfinite(heat)||heat< -1e-10)return false;
      totalHeat+=std::max(0.,heat);
    }
    i.omega=driven-J/Ice::I;
    if(!std::isfinite(i.omega)||i.omega<0.)return false;
    engineWork+=.5*Ice::I*(i.omega*i.omega-driven*driven);
    for(double& s:w)s+=J*ratio*.5/Ice::wheelI;
    sumJ+=J;i.lastClutch+=J/dt;
    const double phase=i.theta;i.theta+=(before+i.omega)*.5*h;
    if(gas>0.)i.events+=static_cast<unsigned long long>(std::floor(i.theta/Ice::pi)-std::floor(phase/Ice::pi));
  }
  if(clutch==0.)neutralSamples++;
  lastImpulse=sumJ;i.drive[0]=i.drive[1]=sumJ*ratio*.5/dt;i.drive[2]=i.drive[3]=0.;
  const double wheelEnergy=.5*Ice::wheelI*(w[0]*w[0]+w[1]*w[1]-initial[0]*initial[0]-initial[1]*initial[1]);
  lastHeat=totalHeat;lastWheelWork=wheelEnergy;lastEngineWork=engineWork;
  workResidual=engineWork+wheelEnergy+totalHeat;
  i.lastResidual=.5*Ice::I*(i.omega*i.omega-oldOmega*oldOmega)+wheelEnergy+totalHeat-totalGas+totalFriction;
  i.gasJ+=totalGas;i.frictionJ+=totalFriction;i.clutchHeatJ+=totalHeat;i.clutchWheelJ+=wheelEnergy;
  i.audioPhase=oldTheta;++i.ticks;maxResidual=std::max(maxResidual,std::abs(workResidual));
  return std::isfinite(i.lastResidual)&&std::abs(i.lastResidual)<1e-8&&std::abs(workResidual)<1e-8;
 }
};
