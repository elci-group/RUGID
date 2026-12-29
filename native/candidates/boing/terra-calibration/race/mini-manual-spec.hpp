#pragma once
// Explicit model-specific calibration candidate for the recovered CARLA
// vehicle.mini.cooper_s_2021 asset. March 2021 BMW German ACEA market table,
// six-speed manual column; no DCT ambiguity, real engine map, mount fit or
// OEM clutch/tyre/suspension tuning claim. Optical mesh remains untouched.
struct MiniManualSpec {
 static constexpr const char* meshSha256="0a9dd9b604ad51e4c40f16630a1222c6fcd2b3202612df3372df9eb728d1f60c";
 static constexpr double bore=.082,stroke=.0946,compression=11.;
 static constexpr int cylinders=4,valvesPerCylinder=4;
 static constexpr double wheelbase=2.495,track=1.4885064363479614,
  radius=.30182161927223206,curbMass=1205.,CdA=.64;
 static constexpr double officialTrack=1.485,finalDrive=3.588;
 static constexpr double gears[7]={0.,3.923,2.136,1.393,1.088,.892,.756};
 static constexpr double ratio(int g){return gears[g]*finalDrive;}
 static double netTorque(double rpm){
  // Only the plateau (1350–4200 rpm) and rated power (5000–6000 rpm)
  // are manufacturer stated. All other sections are explicit approximations.
  if(rpm<200.||rpm>=6500.)return 0.;
  if(rpm<750.)return 120.*(rpm-200.)/550.;
  if(rpm<1350.)return 120.+160.*(rpm-750.)/600.;
  if(rpm<=4200.)return 280.;
  const double at5000=131000./(5000.*Ice::pi/30.);
  if(rpm<5000.)return 280.+(at5000-280.)*(rpm-4200.)/800.;
  if(rpm<=6000.)return 131000./(rpm*Ice::pi/30.);
  return (131000./(6000.*Ice::pi/30.))*(6500.-rpm)/500.;
 }
 static double combustion(double phase,double speed,double load){
  double rpm=speed*30./Ice::pi;
  if(rpm<200.||rpm>=6500.)return 0.;
  const double gross=netTorque(rpm)+3.+.025*speed;
  // Existing I4 phase shape, cycle-average equals supplied gross torque.
  double q=std::fmod(phase,Ice::pi);if(q<0)q+=Ice::pi;
  return gross*load*2.*std::pow(std::sin(q),2);
 }
};
