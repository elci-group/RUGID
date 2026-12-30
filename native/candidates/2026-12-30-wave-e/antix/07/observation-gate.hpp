#pragma once
#include <literacy.hpp>
#include <contingency.hpp>
namespace antix_observed {
struct Envelope {
 uint32_t agent=0,tick=0;
 uint64_t sceneGeneration=0;
 retina::Bytes payload;
};
struct Gate {
 uint32_t agent=0;
 uint64_t lastGeneration=0;
 uint32_t lastTick=0;
 bool has=false;
 explicit Gate(uint32_t a):agent(a){if(!a)throw std::invalid_argument("agent identity");}
 // Local trusted renderer/Retina producer supplies envelope identity and generation.
 // This is not a cryptographically authenticated network protocol.
 antix::Outcome accept(const Envelope&e,uint32_t now,uint64_t currentGeneration){
  if(e.agent!=agent||!e.sceneGeneration||e.sceneGeneration!=currentGeneration||e.tick!=now||(has&&(e.tick<=lastTick||e.sceneGeneration<=lastGeneration)))throw std::invalid_argument("stale or foreign observation");
  auto p=literacy::decode(e.payload);auto g=retina::decodeCanonical(p.geometry);
  if(g.tick!=e.tick)throw std::invalid_argument("packet tick mismatch");
  antix::Outcome o=antix::Outcome::Pending;
  if(literacy::contiguousWord(p)){
   auto w=literacy::observedWord(p);
   if(w=="OPEN")o=antix::Outcome::Success;else if(w=="SHUT")o=antix::Outcome::Failure;
  }
  lastTick=e.tick;lastGeneration=e.sceneGeneration;has=true;
  return o;
 }
};
}
