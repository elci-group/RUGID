#pragma once
#include <string>
#include <vector>
#include <cmath>
// Single panel proof; caller must validate site admission, frame thread ownership,
// actual geometry, and source revision before providing this capability.
namespace municipal {
struct Panel {
 static constexpr unsigned W=800,H=600;
 std::string admittedStop,instance,revision;
 uint64_t admittedContent=0;
 static uint64_t fingerprint(const std::vector<uint32_t>& data) {uint64_t h=1469598103934665603ULL; for(uint32_t px:data){for(unsigned sh=0;sh<32;sh+=8){h^=(px>>sh)&255;h*=1099511628211ULL;}}return h;}
 bool active=false;
 std::vector<uint32_t> pixels;
 void clear(){active=false;pixels.clear();}
 bool update(bool enabled,const std::string& stop,const std::string& owner,const std::string& rev,
             float distance,const std::vector<uint32_t>& image) {
   if(!enabled||admittedStop.empty()||instance.empty()||revision.empty()||
      stop!=admittedStop||owner!=instance||rev!=revision||
      !std::isfinite(distance)||distance<0||distance>(active?32.f:24.f)||image.size()!=W*H||admittedContent==0||fingerprint(image)!=admittedContent){
       clear();return false;
   }
   pixels=image;active=true;return true;
 }
};
}
