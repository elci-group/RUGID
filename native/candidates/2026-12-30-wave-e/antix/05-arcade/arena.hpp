#pragma once
#include <algorithm>
#include <array>
#include <stdexcept>
// Pure fictional scoreboard. Sources add time-based points globally, without range, aiming, weapons or injury.
struct Arena {
 int tick=0,pressure=0,credits=6,serial=0,active=0,accepted=0,rejected=0,spent=0,peak=0;
 bool lost=false;int deniedSerial=0;std::array<int,4> sources{};
 static constexpr int limit=22;
 void begin(){if(active||credits<=0||lost)return;active=++serial;--credits;++spent;}
 bool tickScore(bool signalReady){
  // Four independent arcade timers, phase offset for smooth load. No opponent position is used.
  for(int i=0;i<4;i++)if(tick%60==15*i){++pressure;++sources[i];}
  bool resolved=false;
  if(active&&signalReady){if(active==deniedSerial)rejected++;else{pressure=std::max(0,pressure-9);accepted++;}active=0;resolved=true;}
  peak=std::max(peak,pressure);if(pressure>=limit)lost=true;++tick;return resolved;
 }
};
