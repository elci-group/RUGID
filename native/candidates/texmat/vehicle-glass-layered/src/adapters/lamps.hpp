#pragma once
#include <cstdint>
#include <algorithm>
namespace teef_lamps {
enum Lens : unsigned char { Dark, Head, Red, Amber, Reverse };
enum Signal : unsigned char { None, Left, Right, Hazard };
struct Input { bool ignition=true, dipped=true, main=false, reverse=false, regenBrakeRequest=false; float serviceBrake=0; Signal signal=None; };
struct State { Signal prior=None; uint64_t epoch=0; void tick(Input i,uint64_t tick){if(i.signal!=prior){prior=i.signal;epoch=tick;}} };
inline float output(Lens role,bool left,Input i,State s,uint64_t t){
 switch(role){
 case Head:return i.ignition?(i.main?1.f:i.dipped?.65f:0.f):0.f;
 case Red:return (i.serviceBrake>.01f||i.regenBrakeRequest)?1.f:(i.ignition&&(i.dipped||i.main))?.12f:0.f;
 case Amber:return t>=s.epoch&&((t-s.epoch)%160)<80&&(i.signal==Hazard||(i.ignition&&i.signal==(left?Left:Right)))?1.f:0.f;
 case Reverse:return i.ignition&&i.reverse?1.f:0.f;
 default:return 0.f; }
}
}
