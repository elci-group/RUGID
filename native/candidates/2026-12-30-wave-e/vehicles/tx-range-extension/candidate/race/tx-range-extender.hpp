#pragma once
// Scenario-only series hybrid energy manager. No force/torque or chassis API.
// LEVC October 2017 brochure p11: 60 kW range-extender petrol engine (shaft,
// not guaranteed electrical output), tank 36 L, curb fuel 90%. Efficiencies,
// startup/ramp/hysteresis thresholds below are explicit illustrative priors.
struct TxRangeExtender {
 enum class Phase : unsigned { Off, Starting, Running };
 enum class Policy : unsigned { Auto, PureEV };
 static constexpr double maxShaftW=60000., tankL=36., lhvJPerL=32e6,
    shaftEfficiency=.33, generatorEfficiency=.92, startChemicalW=12000.,
    idleChemicalW=6000., riseWPerSecond=30000., lowSoc=.20, highSoc=.24;
 static constexpr unsigned startTicks=480, minRunTicks=1440, minOffTicks=480;
 bool enabled=false, fault=false;
 Policy policy=Policy::Auto; Phase phase=Phase::Off;
 unsigned phaseTicks=minOffTicks, starts=0, stops=0, faultTrips=0, ticks=0;
 double initialFuelJ=0., fuelJ=0., fuelSpentJ=0., offeredJ=0., overheadJ=0.,
    lastShaftW=0., totalElectricalJ=0., totalDirectJ=0., totalPackJ=0.,
    totalShaftJ=0., totalHeatJ=0., totalOverheadJ=0., totalRegenJ=0.,
    maxShaftSeenW=0., maxBalanceResidualJ=0.;
 bool configure(double liters) {
    if(enabled||!std::isfinite(liters)||liters<0.||liters>tankL)return false;
    enabled=true;fuelJ=initialFuelJ=liters*lhvJPerL;return true;
 }
 bool valid()const{
    return enabled&&std::isfinite(fuelJ)&&fuelJ>=0.&&fuelJ<=initialFuelJ&&
     initialFuelJ<=tankL*lhvJPerL&&
     (policy==Policy::Auto||policy==Policy::PureEV)&&
     (phase==Phase::Off||phase==Phase::Starting||phase==Phase::Running)&&
     std::isfinite(lastShaftW)&&lastShaftW>=0.&&lastShaftW<=maxShaftW;
 }
 void stop(){
    if(phase!=Phase::Off){phase=Phase::Off;phaseTicks=0;lastShaftW=0.;++stops;}
 }
 bool setPolicy(Policy p){
    if(!enabled||(p!=Policy::Auto&&p!=Policy::PureEV))return false;
    policy=p;return true;
 }
 bool setFault(bool f){
    if(!enabled)return false;
    if(f&&!fault)++faultTrips;fault=f;return true;
 }
 // Beginning of a *pending* native tick; no energy published until accept().
 // Offer is potential source energy, not fuel already burnt/electricity made.
 bool prepare(double dt,double stored,double capacity){
    if(!valid()||dt!=step||!std::isfinite(stored+capacity)||capacity<=0.||stored<0.||stored>capacity)return false;
    offeredJ=overheadJ=0.;++ticks;
    const double soc=stored/capacity;
    if(fault||policy==Policy::PureEV||fuelJ<=0.){stop();++phaseTicks;return true;}
    if(phase==Phase::Running&&phaseTicks>=minRunTicks&&soc>=highSoc)stop();
    if(phase==Phase::Off){
       if(phaseTicks<minOffTicks||soc>lowSoc){++phaseTicks;return true;}
       phase=Phase::Starting;phaseTicks=0;++starts;
    }
    if(phase==Phase::Starting){
       overheadJ=std::min(fuelJ,startChemicalW*dt);
       if(++phaseTicks>=startTicks){phase=Phase::Running;phaseTicks=0;}
       return true; // startup contributes no electric energy
    }
    overheadJ=std::min(fuelJ,idleChemicalW*dt);
    const double shaftBoundW=std::min(maxShaftW,lastShaftW+riseWPerSecond*dt);
    offeredJ=std::min(shaftBoundW*generatorEfficiency*dt,
      std::max(0.,fuelJ-overheadJ)*shaftEfficiency*generatorEfficiency);
    ++phaseTicks;return true;
 }
 bool accept(double dt,double directJ,double packJ,double regenJ){
    const double elec=directJ+packJ;
    if(!std::isfinite(elec+regenJ)||directJ<0.||packJ<0.||regenJ<0.||elec>offeredJ+1e-10)return false;
    const double shaft=elec/generatorEfficiency;
    const double chemical=shaft/shaftEfficiency+overheadJ;
    if(chemical>fuelJ+1e-8)return false;
    // Avoid negative fuel at final partial tick; residual checked after cap.
    const double actualChemical=std::min(fuelJ,chemical);
    const double heat=actualChemical-elec;
    if(heat < -1e-10)return false;
    // Remaining fuel derives from the cumulative usage ledger. This avoids
    // repeatedly subtracting tiny burns from a gigajoule-scale tank state.
    fuelSpentJ=std::min(initialFuelJ,fuelSpentJ+actualChemical);fuelJ=initialFuelJ-fuelSpentJ;
    totalElectricalJ+=elec;totalDirectJ+=directJ;totalPackJ+=packJ;
    totalShaftJ+=shaft;totalHeatJ+=heat;totalOverheadJ+=overheadJ;totalRegenJ+=regenJ;
    lastShaftW=shaft/dt;maxShaftSeenW=std::max(maxShaftSeenW,lastShaftW);
    if(lastShaftW>maxShaftW&&lastShaftW<=maxShaftW+1e-8)lastShaftW=maxShaftW;
    if(fuelJ==0.)stop();
    maxBalanceResidualJ=std::max({maxBalanceResidualJ,
       std::abs(initialFuelJ-fuelJ-fuelSpentJ),std::abs(fuelSpentJ-totalElectricalJ-totalHeatJ)});
    return valid()&&maxBalanceResidualJ<.005;
 }
};
