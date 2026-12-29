#pragma once
// Explicit source semantic profile bindings, only for audited DLR/cable assets.
// Native role 69 is not globally remapped: building glazing continues on its old path.
#include <fstream>
#include <cstring>
#include <stdexcept>
#include <zlib.h>
namespace transit_glazing {
struct Vertex{float x,y,z,u,v;};
struct Face{uint8_t role,r,g,b;Vertex p[3];};
static_assert(sizeof(Face)==64);
enum class Family { DLR, LondonCable };
enum class Source:uint8_t { B07, B92, B23, London2026, IFSBaseline };
struct Admission{uint32_t triangles,glass,crc;Family family;};
inline Admission admission(Source id){
 switch(id){
 case Source::B07:return {44388,600,0x4b2d7d82u,Family::DLR};
 case Source::B92:return {45300,624,0x21ba1710u,Family::DLR};
 case Source::B23:return {148008,1656,0x406f17a7u,Family::DLR};
 case Source::London2026:return {49748,1352,0x26399024u,Family::LondonCable};
 case Source::IFSBaseline:return {50151,980,0xea936b8cu,Family::LondonCable};
 }throw std::invalid_argument("unadmitted transit glass source");
}
inline bool load(const char* path,std::vector<Face>& out,Source id){auto spec=admission(id);
 std::ifstream in(path,std::ios::binary);char magic[8];uint32_t n=0;in.read(magic,8);in.read((char*)&n,4);if(!in.good()||memcmp(magic,"WLTRI01\0",8)||n!=spec.triangles)return false;
 out.resize(n);in.read((char*)out.data(),sizeof(Face)*n);if(!in.good()||in.peek()!=EOF||crc32(0,reinterpret_cast<const Bytef*>(out.data()),uInt(sizeof(Face)*n))!=spec.crc)return false;
 if(std::count_if(out.begin(),out.end(),[](const Face&t){return t.role==69;})!=spec.glass)return false;
 for(const auto&t:out){if(t.role<66||t.role>77)return false;for(auto&p:t.p)if(!std::isfinite(p.x)||!std::isfinite(p.y)||!std::isfinite(p.z)||!std::isfinite(p.u)||!std::isfinite(p.v))return false;}
 return true;
}
inline V vtx(const Face&t,int j){return {t.p[j].x,t.p[j].y,t.p[j].z};}
inline vehicle_texmat::Profile profile(Family k){return k==Family::DLR?vehicle_texmat::Profile::RailSafety:vehicle_texmat::Profile::CableSafety;}
struct Stats{size_t sourceGlass=0,submittedGlass=0,culledRear=0,unchangedNonGlass=0;};
inline Stats draw(Frame&f,const std::vector<Face>&src,Source id,bool inside){
 auto spec=admission(id);if(src.size()!=spec.triangles)throw std::invalid_argument("unadmitted transit geometry");Family family=spec.family;
 Stats stat{};
 for(const auto&t:src){
  V a=vtx(t,0),b=vtx(t,1),c=vtx(t,2),n=cross(b-a,c-a).normal(),cent=(a+b+c)*(1.f/3);
  bool glass=t.role==69;int tex=Frame::DIESEL_FIRST+t.role-66;float lod=.03f;
  V sun=V{-.45f,.81f,-.31f}.normal();float light=.70f+.30f*fabsf(n.dot(sun));if(n.y<-.5f)light*=.91f;if(t.role==76)light=1;
  V col=V{float(t.r),float(t.g),float(t.b)}*light;
  if(glass){
    ++stat.sourceGlass;
    // Source authoring shells are closed. One visible outward boundary is a
    // complete optical pane; do not apply the whole stack to both faces.
    if((f.vehicleGlassEnabled||family==Family::DLR)&&n.dot(f.eye-cent)<0){++stat.culledRear;continue;}
    if(f.vehicleGlassEnabled){tex=Frame::vehicleGlassTex(profile(family));lod=inside?-.03f:.03f;}
    else if(family==Family::DLR){float cs=fabsf(n.dot((f.eye-cent).normal()));lod=.045f+.28f*(.04f+.96f*powf(1-cs,5));tex=Frame::BRIXTON_GLASS;col={168,194,203};}
    ++stat.submittedGlass;
  }else ++stat.unchangedNonGlass;
  auto p=[&](int k){return Point{f.camera(vtx(t,k)),t.p[k].u,t.p[k].v,col};};
  f.tri(p(0),p(1),p(2),tex,lod);
 }
 return stat;
}
}
