#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
namespace teef_plough {
constexpr uint32_t Owner=0x80000386u;
constexpr size_t Edge=4;
constexpr int Tagged=0x5031;
constexpr unsigned BrickPage=3;
constexpr unsigned char Record[]={0x83, 0x00, 0x0b, 0x00, 0xab, 0xee, 0xff, 0xff, 0x5f, 0x10, 0x00, 0x00, 0xee, 0xee, 0xff, 0xff, 0x68, 0x10, 0x00, 0x00, 0xee, 0xee, 0xff, 0xff, 0x86, 0x10, 0x00, 0x00, 0xc2, 0xee, 0xff, 0xff, 0x85, 0x10, 0x00, 0x00, 0x7b, 0xee, 0xff, 0xff, 0x7d, 0x10, 0x00, 0x00, 0x7b, 0xee, 0xff, 0xff, 0x50, 0x10, 0x00, 0x00, 0x28, 0xee, 0xff, 0xff, 0x08, 0x0f, 0x00, 0x00, 0x4a, 0xee, 0xff, 0xff, 0xf2, 0x0e, 0x00, 0x00, 0x74, 0xee, 0xff, 0xff, 0xe4, 0x0e, 0x00, 0x00, 0xdb, 0xee, 0xff, 0xff, 0x2e, 0x10, 0x00, 0x00, 0xab, 0xee, 0xff, 0xff, 0x3c, 0x10, 0x00, 0x00};
inline bool exactRecord(uint32_t id,const unsigned char* data,size_t count) {
 return id==Owner&&count==sizeof(Record)&&std::memcmp(data,Record,count)==0;
}
inline bool exactBrickProfile(const uint8_t* data) {
 if(!data)return false;
 uint32_t checksum=2166136261u;
 for(size_t i=0;i<64*64*4;i++)checksum=(checksum^data[i])*16777619u;
 return checksum==0xd590d796u;
}
struct UV {float u,v;};
struct Panel {unsigned count;UV p[6];};
// Conservative hand-traced upper-wall brick patches, not a photograph or calibrated scan.
constexpr Panel Panels[]={
  {4, {{0.93617490f,0.77710391f}, {0.64341726f,0.78328986f}, {0.63811682f,0.75132036f}, {0.94366484f,0.74543911f}}},
  {4, {{0.37787388f,0.78977820f}, {0.08000000f,0.80008530f}, {0.08000000f,0.75317309f}, {0.38061232f,0.74461440f}}},
  {4, {{0.86325685f,0.57348739f}, {0.67710708f,0.57789816f}, {0.67194481f,0.54206960f}, {0.86393186f,0.53989900f}}},
  {4, {{0.66061803f,0.67346092f}, {0.62161502f,0.67716477f}, {0.62703144f,0.54335162f}, {0.66552177f,0.54153694f}}},
  {4, {{0.55758136f,0.68072304f}, {0.46994152f,0.68159902f}, {0.47746292f,0.54064679f}, {0.56412988f,0.53808922f}}},
  {4, {{0.39157155f,0.66332868f}, {0.33739317f,0.66751150f}, {0.34694408f,0.51991929f}, {0.39428944f,0.51904369f}}},
  {4, {{0.30918335f,0.55992733f}, {0.11083065f,0.56073654f}, {0.11377861f,0.52596197f}, {0.31160768f,0.52413541f}}},
  {4, {{0.08439834f,0.67632792f}, {0.08000000f,0.67646702f}, {0.08000000f,0.53280845f}, {0.09688495f,0.53145238f}}},
  {4, {{0.64278469f,0.46740176f}, {0.61116344f,0.46757626f}, {0.61608059f,0.35082861f}, {0.64730683f,0.35256610f}}},
  {4, {{0.39690458f,0.47591344f}, {0.34971668f,0.47707369f}, {0.35245602f,0.34544945f}, {0.40477609f,0.34609214f}}},
  {4, {{0.10723642f,0.47447062f}, {0.08000000f,0.47719577f}, {0.08000000f,0.36115684f}, {0.11158436f,0.36090303f}}},
};
inline bool covered(float u,float v) {
 if(!(u>=.08f&&u<=.96f&&v>=.34f&&v<=.82f))return false;
 for(const auto& a:Panels){
   bool pos=false,neg=false;
   for(unsigned i=0;i<a.count;i++){
     const auto p=a.p[i],q=a.p[(i+1)%a.count];
     float c=(q.u-p.u)*(v-p.v)-(q.v-p.v)*(u-p.u);
     pos|=c>0;neg|=c<0;
     if(pos&&neg)break;
   }
   if(!pos||!neg)return true;
 }
 return false;
}
}
