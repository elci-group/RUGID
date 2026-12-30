// Fictional game-policy test only. These probabilities are level-design
// inputs, not biological, medical, engineering-safety or real-world estimates.
#pragma once
#include <cstdint>
#include <cmath>
#include <algorithm>
#include <array>
#include <cstring>
#include <stdexcept>
namespace risk {
enum class Outcome {Clean,Delay,Mobility,Lost};
inline const char* label(Outcome o){return o==Outcome::Clean?"CLEAR":o==Outcome::Delay?"TIME LOSS":o==Outcome::Mobility?"MOBILITY PENALTY":"ATTEMPT LOST";}
struct Rates {double delay,mobility,lost;};
inline constexpr int stages=4;
inline constexpr double span=6.8;
inline constexpr std::array<Rates,4> risky={{{.14,.03,.01},{.20,.08,.025},{.28,.13,.055},{.30,.22,.12}}};
inline constexpr Rates safer{0.,0.,0.};
inline constexpr double delaySec=2.2,mobilitySec=3.0,mobilitySpeed=.32;
inline constexpr double safeSpeed=.64,riskSpeed=.88;
inline double speed(bool unsafe){return unsafe?riskSpeed:safeSpeed;}
struct Profile {const char*name;double lossWeight;};
inline constexpr Profile profiles[]={{"CAUTIOUS",10.0},{"BALANCED",2.2},{"RISK-SEEKING",.22}};
inline uint64_t scramble(uint64_t x){x+=0x9e3779b97f4a7c15ULL;x=(x^(x>>30))*0xbf58476d1ce4e5b9ULL;x=(x^(x>>27))*0x94d049bb133111ebULL;return x^(x>>31);}
inline double draw(uint64_t seed,int stage){return (scramble(seed+uint64_t(stage)*0x9e3779b97f4a7c15ULL)>>11)*0x1p-53;}
inline Outcome resolve(Rates p,double u){if(!(u>=0&&u<1))throw std::invalid_argument("draw");return u<p.lost?Outcome::Lost:u<p.lost+p.mobility?Outcome::Mobility:u<p.lost+p.mobility+p.delay?Outcome::Delay:Outcome::Clean;}
inline double resetCost(int stage){return 18.+8.*stage;} // equivalent-seconds configuration, not predicted retry duration
inline double loss(Rates p,int stage,bool unsafe){double slowExtra=mobilitySec*(1-mobilitySpeed/speed(unsafe));return p.delay*delaySec+p.mobility*slowExtra+p.lost*resetCost(stage);}
inline double cost(double routeLength,int stage,bool unsafe,Profile policy){return routeLength/speed(unsafe)+policy.lossWeight*loss(unsafe?risky[stage]:safer,stage,unsafe);}
inline uint64_t coverageSeed(){
 // Explicit test witness: published probabilities are unchanged. Seek a seed
 // exercising all three categories in chronological order; no hidden resampling
 // within the game. Statistical QA samples a separate fixed 100k seed sweep.
 for(uint64_t s=0;s<1000000;s++)if(resolve(risky[0],draw(s,0))==Outcome::Delay&&resolve(risky[1],draw(s,1))==Outcome::Clean&&resolve(risky[2],draw(s,2))==Outcome::Mobility&&resolve(risky[3],draw(s,3))==Outcome::Lost)return s;
 throw std::runtime_error("coverage seed unavailable");
}
struct Consequence{
 int stage=-1;Outcome event=Outcome::Clean;int remaining=0;bool terminal=false;double roll=-1;
 bool apply(int newStage,bool exposed,uint64_t seed){
  if(newStage<0||newStage>=stages||newStage<=stage||terminal)return false;
  stage=newStage;roll=draw(seed,stage);event=resolve(exposed?risky[stage]:safer,roll);
  if(event==Outcome::Delay)remaining=int(delaySec*60+.5);
  else if(event==Outcome::Mobility)remaining=int(mobilitySec*60+.5);
  else if(event==Outcome::Lost){terminal=true;remaining=0;}
  else remaining=0;
  return true;
 }
 double cap(double desired)const{return terminal?0:remaining>0&&event==Outcome::Delay?0:remaining>0&&event==Outcome::Mobility?std::min(desired,mobilitySpeed):desired;}
 void tick(){if(remaining>0)--remaining;}
};
}
