#pragma once
// Generic native driving assist, not OEM ABS/TC calibration. All SI.
// This is an actuator request limiter only. It cannot modify wheel or
// chassis state. Prediction is the same one-tick native tyre update used
// after requests, including the signed contact velocity and friction ellipse.
struct IceContact {
 double a=0,b=0,cap=0,Cx=0,Cy=0,w=0,radius=wheelR,parkingThreshold=.65;
 double finalOmega(double torque,double brake,double dt)const{
  const double I=Ice::wheelI,r=radius;
  const double driven=w+dt*torque/I;
  const double free=driven-std::clamp(driven,-brake*dt/I,brake*dt/I);
  double tx=Cx*(r*free-a)/(1+Cx*r*r*dt/I),ty=-Cy*b;
  const double mag=std::hypot(tx,ty);
  if(mag>cap&&mag>0)tx*=cap/mag;
  return free-dt*r*tx/I;
 }
 double allowance(double tau,double request,double dt,bool braking)const{
  if(request<=0.)return 0.;
  // At parking speed the defined slip ratio is not a reliable ABS signal.
  // Permit the ordinary bounded wheel-brake impulse to hold the car.
  if(braking&&std::abs(a)<parkingThreshold)return request;
  if(!braking&&a<-.25)return 0.;
  const double sign=braking&&a<0.?-1.:1.;
  const double speed=std::max(.5,std::abs(a));
  const double maxSlip=.16*speed;
  auto okay=[&](double q){
   const double s=sign*(radius*finalOmega(braking?tau:q,braking?q:0.,dt)-a);
   return braking?s>=-maxSlip:s<=maxSlip;
  };
  if(okay(request))return request;
  if(!okay(0.))return 0.;
  double lo=0.,hi=request;
  for(int k=0;k<24;k++){double m=(lo+hi)*.5;if(okay(m))lo=m;else hi=m;}
  return lo;
 }
 double dragAllowance(double request,double dt)const{
  if(a<.65)return 0.;
  const double bound=-.16*std::max(.5,std::abs(a));
  auto okay=[&](double q){return radius*finalOmega(-q,0.,dt)-a>=bound;};
  if(okay(request))return request;if(!okay(0.))return 0.;
  double lo=0.,hi=request;
  for(int k=0;k<24;k++){double m=(lo+hi)*.5;if(okay(m))lo=m;else hi=m;}
  return lo;
 }
};
struct IceAssist {
 IceContact contacts[4]{};
 double driveCap=700.,dragCap=700.,brake[4]{};
 unsigned long long tcTicks=0,absTicks=0,stallTicks=0;
 double maxPredictionError=0.,brakeHeat=0.,maxPredictedSlip=0.,maxHighSpeedSlip=0.;
 void predict(double throttle,double pedal,double dt){
  driveCap=std::min(contacts[0].allowance(0.,700.,dt,false),contacts[1].allowance(0.,700.,dt,false));
  dragCap=std::min(contacts[0].dragAllowance(700.,dt),contacts[1].dragAllowance(700.,dt));
  if(throttle>0.&&driveCap<699.999)tcTicks++;
 }
 void requestBrake(double pedal,const double* drive,double dt){
  bool active=false;
  for(int i=0;i<4;i++){
   const double demand=std::clamp(pedal,0.,1.)*(i<2?700.:420.);
   brake[i]=contacts[i].allowance(drive[i],demand,dt,true);
   active|=brake[i]+1e-6<demand;
  }
  absTicks+=active;
 }
};
