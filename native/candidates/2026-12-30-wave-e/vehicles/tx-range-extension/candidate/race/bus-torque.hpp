#pragma once
// Candidate generic two-stage EV rear axle, from the earlier editable cutaway.
// This is a torque/energy interface only. It never integrates chassis motion,
// adds an external force, modifies steering, collision, road or tyre response.
struct BusTorque {
 double capacity=720000000.,stored=.7*capacity,ratio=9.,gear=.96,motor=.93;
 double brakeForceN=65000.,maxMotorRPM=0.,diffLimitNm=350.,transferBudgetNm=250.;
 double maxDriveMotorNm=1200.,maxRegenMotorNm=850.,maxDriveW=260000.,maxChargeW=140000.;
 double wheelJ=3.,rotorJ=.85,rad=.5,drive[4]{},regen[4]{},fric[4]{};
 double driveWork=0,regenWork=0,frictionWork=0,batteryDelta=0,loss=0,residual=0,whResidual=0,contactWork=0;
 double cumulativeDischarge=0,cumulativeCharge=0,cumulativeLoss=0,cumulativeFriction=0,peakDraw=0,peakCharge=0;
 double initialStored=stored;
 // Optional DC-link source offer; default zero retains exact EV behavior.
 double sourceOfferJ=0., sourceDirectJ=0., sourcePackJ=0., returnedRegenJ=0.;

 unsigned calls=0,accounted=0;bool valid=true;
 // Pilot05 is explicit and default-off. Generic limited-slip hypothesis, not
 // an OEM differential rating: coupling opposes actual excess wheel-speed
 // difference and can dissipate energy but cannot create it.
 bool controlled=false;int direction=1;
 double diff[4]{},longLimit[4]{},surfaceScale[4]{},requestedBrake[4]{};
 double differentialWork=0,differentialHeat=0,cumulativeDifferentialHeat=0;
 double differentialImpulse=0,aggregateWheelDelta=0,aggregateWheelResidual=0;
 double actualBrakeWork[4]{},actualRegenWork[4]{},actualFrictionWork[4]{},actualDriveWork[4]{};
 unsigned coupledTicks=0;
 bool validate()const{return valid&&std::isfinite(capacity+stored+ratio+gear+motor+brakeForceN+maxMotorRPM+maxDriveMotorNm+maxRegenMotorNm+maxDriveW+maxChargeW+wheelJ+rotorJ+rad)&&brakeForceN>0&&maxMotorRPM>=0&&capacity>0&&stored>=0&&stored<=capacity&&ratio>0&&gear>0&&gear<=1&&motor>0&&motor<=1&&maxDriveMotorNm>=0&&maxRegenMotorNm>=0&&maxDriveW>=0&&maxChargeW>=0&&wheelJ>0&&rotorJ>=0&&rad>0;}
 double inertia(int i)const{return wheelJ+(i>=2?rotorJ*ratio*ratio*.5:0.);}
 void request(double throttle,double brake,const double* omega,double dt){
  calls++;accounted=0;sourceDirectJ=sourcePackJ=returnedRegenJ=0.;driveWork=regenWork=frictionWork=batteryDelta=loss=residual=whResidual=contactWork=0;
  for(int i=0;i<4;i++)drive[i]=regen[i]=fric[i]=0;
  throttle=std::clamp(throttle,0.,1.);brake=std::clamp(brake,0.,1.);const double eff=gear*motor;
  double maxw=std::max(std::abs(omega[2]),std::abs(omega[3]));
  if(brake>0.){
   // Same single wheel brake impulse as native. Regen is an explicitly
   // accounted subset of rear axle request, never an extra force.
   const double total=brakeForceN*rad*brake;
   double wr=std::max(1e-9,maxw),regenTotal=0;
   if(maxw>.04)regenTotal=std::min({total*.45,maxRegenMotorNm*ratio/gear,maxChargeW/(eff*wr),std::max(0.,capacity-stored)/(dt*eff*wr)});
   for(int i=0;i<4;i++){
    regen[i]=i>=2?regenTotal*.5:0.;fric[i]=std::max(0.,total*(i<2?.55:.45)*.5-regen[i]);
   }
  }else if(throttle>0.&&stored>0.){
   const double omegaMotor=maxw*ratio;
   const double speedFactor=maxMotorRPM>0.?std::clamp((maxMotorRPM*6.283185307179586/60.-omegaMotor)/(maxMotorRPM*6.283185307179586/60.*.06),0.,1.):1.;
   const double mechanical=maxDriveMotorNm*ratio*gear*speedFactor;
   // Bound wheel speed including this whole rated motor impulse so the
   // requested work cannot cross electrical power/energy cap in one tick.
   const double wbound=std::max(.001,maxw+dt*mechanical/(2.*inertia(2)));
   const double torque=std::min({throttle*mechanical,maxDriveW*eff/wbound,stored*eff/(dt*wbound)});
   drive[2]=drive[3]=torque*.5;
  }
 }
 void account(int i,double old,double afterDrive,double afterBrake,double final,double dt){
  if(i!=int(accounted))valid=false;accounted++;
  const double I=inertia(i),before=.5*I*old*old,kd=.5*I*afterDrive*afterDrive,kb=.5*I*afterBrake*afterBrake,kn=.5*I*final*final;
  // Exact discrete impulse work using mean pre/post wheel speed.
  const double dw=drive[i]*dt*(old+afterDrive)*.5;
  const double actualBrake=(afterDrive-afterBrake)*I/dt;
  const double bw=actualBrake*dt*(afterDrive+afterBrake)*.5;
  const double tw=(afterBrake-final)*I/dt*dt*(afterBrake+final)*.5;
  if(dw < -1e-8||bw < -1e-8||!std::isfinite(dw+bw+tw)||std::abs(actualBrake)>regen[i]+fric[i]+1e-6)valid=false;
  const double regenShare=std::abs(actualBrake)>1e-12?std::min(regen[i],std::abs(actualBrake))/std::abs(actualBrake):0.;
  driveWork+=std::max(0.,dw);regenWork+=std::max(0.,bw)*regenShare;frictionWork+=std::max(0.,bw)*(1.-regenShare);contactWork+=tw;
  whResidual=std::max(whResidual,std::abs(kn-before-(dw-bw-tw)));
  if(std::abs(kd-before-dw)>1e-6||std::abs(kd-kb-bw)>1e-6||std::abs(kb-kn-tw)>1e-6)valid=false;
 }
 // Remaining contact torque budget: supplied by the actual Boing contact
 // frame and friction ellipse. Brake allocation never adds a chassis force.
 static void allocatePair(double demand,double capA,double capB,double& a,double& b){
   const double sum=capA+capB;
   if(sum<=0.){a=b=0.;return;}
   const double deliver=std::min(std::max(0.,demand),sum);
   // Project the split onto its feasible interval to keep exact zero-cap
   // channels zero despite floating-point cancellation at a fully saturated pair.
   const double hi=std::min(capA,deliver),lo=std::min(hi,std::max(0.,deliver-capB));
   a=std::clamp(deliver*(capA/sum),lo,hi);b=std::clamp(deliver-a,0.,capB);
 }
 void requestControlled(double throttle,double brake,const double* omega,const double* longitudinal,const double* limitTorque,const double* scales,double longitudinalBody,double dt){
   // Shared accounting reset, exactly one call, no second motion plant.
   request(0.,0.,omega,dt);
   differentialWork=differentialHeat=differentialImpulse=aggregateWheelDelta=aggregateWheelResidual=0.;
   for(int i=0;i<4;i++){
      diff[i]=0.;longLimit[i]=limitTorque[i];surfaceScale[i]=scales[i];requestedBrake[i]=0.;
      actualBrakeWork[i]=actualRegenWork[i]=actualFrictionWork[i]=actualDriveWork[i]=0.;
   }
   throttle=std::clamp(throttle,0.,1.);brake=std::clamp(brake,0.,1.);
   const double eff=gear*motor,maxw=std::max(std::abs(omega[2]),std::abs(omega[3]));
   if(brake>0.){
      const double total=brakeForceN*rad*brake;
      allocatePair(total*.55,longLimit[0],longLimit[1],requestedBrake[0],requestedBrake[1]);
      allocatePair(total*.45,longLimit[2],longLimit[3],requestedBrake[2],requestedBrake[3]);
      double regenTotal=0.;
      const double availL=std::abs(omega[2])>.04?requestedBrake[2]:0.;
      const double availR=std::abs(omega[3])>.04?requestedBrake[3]:0.;
      if(maxw>.04){
        regenTotal=std::min({availL+availR,maxRegenMotorNm*ratio/gear,maxChargeW/(eff*maxw),std::max(0.,capacity-stored)/(dt*eff*maxw)});
      }
      allocatePair(regenTotal,availL,availR,regen[2],regen[3]);
      for(int i=0;i<4;i++)fric[i]=std::max(0.,requestedBrake[i]-regen[i]);
   }else if(throttle>0.&&(stored>0.||sourceOfferJ>0.)&&direction!=0){
      const double omegaMotor=maxw*ratio;
   const double speedFactor=maxMotorRPM>0.?std::clamp((maxMotorRPM*6.283185307179586/60.-omegaMotor)/(maxMotorRPM*6.283185307179586/60.*.06),0.,1.):1.;
   const double mechanical=maxDriveMotorNm*ratio*gear*speedFactor;
      const double wbound=std::max(.001,maxw+dt*mechanical/(2.*inertia(2)));
      // Fictional enclosed yard reverse control (no pose/velocity override).
      const double reverseAuthority=direction<0?std::clamp((1.8+longitudinalBody)/.7,0.,1.):1.;
      // A single motor cannot arbitrarily vector all of its torque to the
      // high-grip side. Bound its equal share by the weaker contact plus
      // an explicitly limited, passive transfer allowance; 250 Nm reserves
      // 100 Nm under the 350 Nm illustrative clutch limit for transients.
      const double transferBudget=std::min(transferBudgetNm,.5*std::abs(longLimit[2]-longLimit[3]));
      const double feasibleAxle=2.*(std::min(longLimit[2],longLimit[3])+transferBudget);
      const double total=std::min({throttle*mechanical*reverseAuthority,maxDriveW*eff/wbound,(stored+sourceOfferJ)*eff/(dt*wbound),longLimit[2]+longLimit[3],feasibleAxle});
      const double worstSignedOmega=std::min(direction*omega[2],direction*omega[3]);
      // Motor request is only a nonnegative work input. Do not drive into
      // substantial backward axle spin even with a near-static body.
      if(worstSignedOmega>=0.||total*.5>=-2.*worstSignedOmega*inertia(2)/dt)
        drive[2]=drive[3]=direction*total*.5;
   }
   // Passive limited-slip clutch. Normal geometric inside/outside speed
   // difference is allowed. Excess spin can engage an equal/opposite
   // torque, bounded by its generic rating and one-tick equalization.
   if(throttle>0.||brake>0.){
      const double left=omega[2]+dt*drive[2]/inertia(2),right=omega[3]+dt*drive[3]/inertia(3);
      const double actual=left-right,expected=(longitudinal[2]-longitudinal[3])/rad;
      const double excess=std::max(0.,std::abs(actual)-std::abs(expected)-.15);
      const double equalize=std::abs(actual)/(dt*(1./inertia(2)+1./inertia(3)));
      const double coupling=std::min({diffLimitNm,100.*excess,equalize});
      if(coupling>0.){diff[2]=-std::copysign(coupling,actual);diff[3]=-diff[2];coupledTicks++;}
   }
 }
 void accountControlled(int i,double old,double afterDrive,double afterDiff,double afterBrake,double final,double dt){
   if(i!=int(accounted))valid=false;accounted++;
   const double I=inertia(i),before=.5*I*old*old,kd=.5*I*afterDrive*afterDrive,ks=.5*I*afterDiff*afterDiff,kb=.5*I*afterBrake*afterBrake,kn=.5*I*final*final;
   const double dw=drive[i]*dt*(old+afterDrive)*.5;
   const double cw=diff[i]*dt*(afterDrive+afterDiff)*.5;
   const double actualBrake=(afterDiff-afterBrake)*I/dt;
   const double bw=actualBrake*dt*(afterDiff+afterBrake)*.5;
   const double tw=(afterBrake-final)*I/dt*dt*(afterBrake+final)*.5;
   if(dw < -1e-8||bw < -1e-8||!std::isfinite(dw+bw+cw+tw)||std::abs(actualBrake)>regen[i]+fric[i]+1e-6)valid=false;
   const double regenShare=std::abs(actualBrake)>1e-12?std::min(regen[i],std::abs(actualBrake))/std::abs(actualBrake):0.;
   actualDriveWork[i]=std::max(0.,dw);actualBrakeWork[i]=std::max(0.,bw);actualRegenWork[i]=actualBrakeWork[i]*regenShare;actualFrictionWork[i]=actualBrakeWork[i]-actualRegenWork[i];
   driveWork+=actualDriveWork[i];regenWork+=actualRegenWork[i];frictionWork+=actualFrictionWork[i];contactWork+=tw;
   differentialWork+=cw;differentialImpulse+=diff[i]*dt;aggregateWheelDelta+=kn-before;
   whResidual=std::max(whResidual,std::abs(kn-before-(dw+cw-bw-tw)));
   if(std::abs(kd-before-dw)>1e-6||std::abs(ks-kd-cw)>1e-6||std::abs(ks-kb-bw)>1e-6||std::abs(kb-kn-tw)>1e-6)valid=false;
 }
 bool settleControlled(double dt){
   aggregateWheelResidual=aggregateWheelDelta-(driveWork+differentialWork-regenWork-frictionWork-contactWork);
   if(differentialWork>1e-8||std::abs(differentialImpulse)>1e-10||std::abs(aggregateWheelResidual)>1e-6)return false;
   differentialHeat=std::max(0.,-differentialWork);
   if(!settle(dt))return false;
   cumulativeDifferentialHeat+=differentialHeat;return true;
 }
 bool settle(double dt){
  if(accounted!=4||!valid)return false;
  const double eff=gear*motor;double drawn=driveWork/eff;double returned=regenWork*eff;
  if(sourceOfferJ>0.){
   if(!std::isfinite(sourceOfferJ)||sourceOfferJ<0.)return false;
   sourceDirectJ=std::min(drawn,sourceOfferJ);
   const double batteryDraw=drawn-sourceDirectJ;
   const double room=std::max(0.,capacity-stored+batteryDraw-returned);
   // Regenerative energy gets priority at the shared pack charge port.
   sourcePackJ=std::min({sourceOfferJ-sourceDirectJ,room,
                        std::max(0.,maxChargeW*dt-returned)});
   returnedRegenJ=returned;
   const double source=sourceDirectJ+sourcePackJ;
   const double charge=returned+sourcePackJ;
   batteryDelta=charge-batteryDraw; loss=drawn-driveWork+regenWork-returned;
   residual=driveWork-regenWork+batteryDelta+loss-source;
   if(!std::isfinite(batteryDelta+loss)||loss<0||std::abs(residual)>1e-8||
      stored+batteryDelta<-.00001||stored+batteryDelta>capacity+.00001||
      drawn/dt>maxDriveW+1e-5||charge/dt>maxChargeW+1e-5)return false;
   stored+=batteryDelta;cumulativeDischarge+=batteryDraw;cumulativeCharge+=charge;
   cumulativeLoss+=loss;cumulativeFriction+=frictionWork;
   peakDraw=std::max(peakDraw,batteryDraw/dt);peakCharge=std::max(peakCharge,charge/dt);
   return true;
  }
  returnedRegenJ=returned;
  batteryDelta=returned-drawn; loss=drawn-driveWork+regenWork-returned;
  residual=driveWork-regenWork+batteryDelta+loss;
  if(!std::isfinite(batteryDelta+loss)||loss<0||std::abs(residual)>1e-8||stored+batteryDelta<-.00001||stored+batteryDelta>capacity+.00001||drawn/dt>maxDriveW+1e-5||returned/dt>maxChargeW+1e-5)return false;
  stored+=batteryDelta; cumulativeDischarge+=drawn;cumulativeCharge+=returned;cumulativeLoss+=loss;cumulativeFriction+=frictionWork;peakDraw=std::max(peakDraw,drawn/dt);peakCharge=std::max(peakCharge,returned/dt);return true;
 }
};
