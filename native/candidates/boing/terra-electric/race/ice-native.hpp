// Native adapter for the retained generic hatchback I4 foundation study.
// All quantities SI. Fixed illustrative reduction; no model-specific calibration.
struct Ice {
 static constexpr double pi=3.14159265358979323846,I=.19,redline=6500.*pi/30.,ratio=10.,wheelI=1.05;
 double theta=0.,omega=900.*pi/30.,drive[4]{},load=0.,audioPhase=0.;
 double gasJ=0.,frictionJ=0.,clutchHeatJ=0.,clutchWheelJ=0.,lastResidual=0.,lastClutch=0.;
 unsigned long long events=0,ticks=0;
 // Formula exactly from foundation powertrain.py combustion for angular phase.
 static double combustion(double phase,double speed,double throttle){
   double normalized=std::clamp(speed/redline,0.,1.);
   double curve=std::max(0.,1.-.65*std::pow((normalized-.55)/.55,2));
   double q=std::fmod(phase,pi);if(q<0)q+=pi;
   return speed>=200.*pi/30.?155.*curve*throttle*2.*std::pow(std::sin(q),2):0.;
 }
 bool request(double throttle,double brake,const double* wheels,double dt,bool controlled=false,double driveCap=700.,double dragCap=700.){
   double startOmega=omega,startTheta=theta,totalGas=0,totalFriction=0,totalHeat=0,sumJ=0;
   double w[2]={wheels[0],wheels[1]},initial[2]={w[0],w[1]};
   double h=dt/4.;
   throttle=std::clamp(throttle,0.,1.);brake=std::clamp(brake,0.,1.);
   load=throttle*(1.-brake);lastClutch=0.;
   for(int j=0;j<4;j++){
     const double transmission=ratio*(w[0]+w[1])*.5;
     const double idle=std::clamp((900.*pi/30.-omega)*.027,0.,.45);
     const double requested=controlled?std::min(load,2.*driveCap/(ratio*155.)):load;
     const double effective=std::max(requested,idle);
     double gas=combustion(theta,omega,effective);
     // Fuel cut, not an angular-speed overwrite.
     if(omega>=redline*.98)gas*=std::clamp((redline-omega)/(redline*.02),0.,1.);
     // Foundation friction law, lower-bounded by available rotational impulse.
     const double friction=std::min(3.+.025*omega,gas+I*omega/h);
     const double before=omega;
     const double driven=before+(gas-friction)*h/I;
     totalGas+=gas*(before+driven)*.5*h;
     totalFriction+=friction*(before+driven)*.5*h;
     // The gearbox is disengaged when parked/braking at low road speed.
     // Else a bounded, passive clutch exchanges angular impulse with both wheels.
     // Equal-share open differential; no extra body force.
     const double movement=std::clamp((std::abs(transmission)-35.)/45.,0.,1.);
     const double engagement=std::max(load,movement*(1.-brake));
     const double cap=140.*engagement*h;
     const double rel=driven-transmission;
     const double inverse=1./I+ratio*ratio/(2.*wheelI);
     const double lockImpulse=rel/inverse;
     double J=std::clamp(lockImpulse,-cap,cap);
     if(controlled){
       // Preserve a 750rpm nominal idle reserve through clutch release,
       // not an imposed crank speed. Brake/TC limit only transmitted torque.
       const double reserve=std::max(0.,I*(driven-750.*pi/30.));
       const double positive=std::min({cap,reserve,2.*driveCap*h/ratio});
       const double negative=std::min(cap,2.*dragCap*h/ratio);
       J=std::clamp(lockImpulse,-negative,positive);
     }
     omega=driven-J/I;
     for(double& s:w)s+=J*ratio*.5/wheelI;
     double heat=J*(rel-.5*J*inverse);
     if(heat < -1e-10||!std::isfinite(omega)||omega<0.)return false;
     totalHeat+=std::max(0.,heat);sumJ+=J;lastClutch+=J/dt;
     const double priorPhase=theta;theta+=(before+omega)*.5*h;
     if(gas>0.)events+=static_cast<unsigned long long>(std::floor(theta/pi)-std::floor(priorPhase/pi));
   }
   drive[0]=drive[1]=sumJ*ratio*.5/dt;
   drive[2]=drive[3]=0.;
   double wheelEnergy=.5*wheelI*(w[0]*w[0]+w[1]*w[1]-initial[0]*initial[0]-initial[1]*initial[1]);
   lastResidual=.5*I*(omega*omega-startOmega*startOmega)+wheelEnergy+totalHeat-totalGas+totalFriction;
   gasJ+=totalGas;frictionJ+=totalFriction;clutchHeatJ+=totalHeat;clutchWheelJ+=wheelEnergy;
   
   // Crank path supplies absolute phase to audio, independently of visual frame.
   audioPhase=startTheta;++ticks;
   return std::isfinite(lastResidual)&&std::abs(lastResidual)<1e-8;
 }
 double rpm()const{return omega*30./pi;}
 // Exact native tick trajectory interpolated to an audio sample; a stylized
 // four-stroke exhaust pulse train, not a recording or calibrated acoustic model.
 double sample(double f) const{
   double crank=audioPhase+(theta-audioPhase)*std::clamp(f,0.,1.);
   double q=std::sin(crank);
   double waves=std::sin(2.*crank)+.32*std::sin(4.*crank)+.13*std::sin(6.*crank);
   return std::clamp((.13+.37*load)*waves+.045*q,-.94,.94);
 }
};
