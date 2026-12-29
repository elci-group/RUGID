#include "legacy_context.hpp"
#include <cassert>
#include <iostream>
using namespace trauma_exertion;
int main(){
 trauma_body::Profile p{}; bio::Context x{};bio::Reserves r{};
 p.conditioning=7500;x.supply=8500;x.heat=1000;r.fuel=.75;r.water=.82;r.wake=.91;
 Context c=exerciseContext(p,x,r);assert(c.conditioning==750000&&c.supply==850000&&c.heat==100000&&c.nutrition==750000&&c.hydration==820000&&c.wake==910000);
 ExerciseSidecar side;Result got;for(int j=0;j<23;++j)assert(!side.advance240({330000,Motion::Shorten},c,got));assert(side.partialTicks()==23);
 bool held=false;try{side.save();}catch(const std::logic_error&){held=true;}assert(held);
 held=false;try{side.advance240({330000,Motion::Hold},c,got);}catch(const std::invalid_argument&){held=true;}assert(held&&side.partialTicks()==23);
 assert(side.advance240({330000,Motion::Shorten},c,got));assert(side.partialTicks()==0);
 auto expect=advance(State{},{330000,Motion::Shorten},c);assert(expect.state==side.state());
 auto save=side.save();ExerciseSidecar recovered;recovered.load(save);
 assert(recovered.state()==side.state());
 for(int j=0;j<24;++j){auto cc=c;cc.sleeping=j<12;assert(side.advance240({200000,Motion::Hold},cc,got)==(j==23));}
 auto mean=c;mean.sleeping=false;auto target=advance(expect.state,{100000,Motion::Hold},mean);
 assert(target.state==side.state());
 std::cout<<"PASS actual 0.4 Context/Profile/Reserves read-only bridge; exact 24 tick aggregation, invalid mode rollback, partial checkpoint rejected, mixed sleep intent and snapshot restore. No legacy damage or force gate called.\n";
}
