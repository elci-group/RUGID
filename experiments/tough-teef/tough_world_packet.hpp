#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>
#include "tough_geo_cache.hpp"
// RUGID Tough world submission, independent of renderer/API and target OS.
namespace rugid_tough {
constexpr size_t StaticLimit=8u*1024u*1024u,DynamicLimit=4u*1024u*1024u;
// Explicit material bank shared by the scene recorder and device backend.
constexpr int RiverKinds=8, BaseCloth=9;
constexpr std::array<int,11> OutfitSheets{19,20,21,29,30,31,32,33,36,39,40};
constexpr int FirstCharacter=BaseCloth+10;
constexpr int E20Ground=BaseCloth+1+OutfitSheets.size(), E20Shadow=E20Ground+1, E20Effect=E20Shadow+1, E20Start=E20Effect+1;
constexpr int DistrictFirst=50,DistrictCount=16,DistrictSize=256;
constexpr int SurfaceKinds=E20Start+DistrictFirst+DistrictCount;
constexpr size_t E20DynamicLimit=12u*1024u*1024u, WorldMaterialLimit=240u*1024u*1024u;
constexpr int surfaceFor(int id,int solid,int riverFirst){
 if(id==solid)return 0;
 if(id>=riverFirst&&id<riverFirst+RiverKinds)return 1+id-riverFirst;
 if(id==6)return BaseCloth;
 for(size_t i=0;i<OutfitSheets.size();i++)if(OutfitSheets[i]==id)return BaseCloth+1+int(i);
 return id>=0&&id<DistrictFirst+DistrictCount&&id!=solid?E20Start+id:-1;
}
struct WorldVertex{float x,y,z,u,v,r,g,b,lod;};
static_assert(sizeof(WorldVertex)==36,"Tough vertex transfer ABI");
struct WorldCell{
 const void* dataset=nullptr;
 int x=0,z=0;
 bool surveyed=false;
 bool operator==(const WorldCell& v)const{return dataset==v.dataset&&x==v.x&&z==v.z&&surveyed==v.surveyed;}
};
struct WorldPacket{
 std::array<std::vector<WorldVertex>,SurfaceKinds> pages;
 size_t count=0,limit=0;
 bool invalid=false;
 void reset(size_t maxBytes){
    count=0;limit=maxBytes/sizeof(WorldVertex);invalid=false;
    size_t retained=0;for(const auto& p:pages)retained+=p.capacity()*sizeof(WorldVertex);
    for(auto& p:pages){if(retained>maxBytes)std::vector<WorldVertex>().swap(p);else p.clear();}
 }
 void add(int material,const WorldVertex&a,const WorldVertex&b,const WorldVertex&c){
    if(invalid)return;
    if(material<0||material>=SurfaceKinds||count+3>limit){invalid=true;return;}
    auto& p=pages[material];
    p.push_back(a);p.push_back(b);p.push_back(c);count+=3;
 }
 size_t bytes()const{return count*sizeof(WorldVertex);}
};
struct WorldPlan{
 WorldCell cell{};
 bool buildStatic=false;
 // Absolute origin of all packet vertices. Keeping chunks local preserves
 // subpixel precision far away from the original Olympic Park origin.
 float x=0,z=0;
 bool e20=false;
};
constexpr size_t VehicleWorldLimit=12u*1024u*1024u;
struct WorldInstance{
 std::shared_ptr<const Mesh> mesh;
 uint8_t paint=0;
 float x=0,y=0,z=0,fx=1,fz=0;
 std::array<std::array<float,3>,9> palette{};
 std::array<float,6> crush{};
 float halfWidth=1.f,halfLength=2.2f;
};
struct WorldTelemetry{
 size_t staticBytes=0,geometryUpload=0,materialUpload=0,materialBytes=0;
 size_t draws=0,triangles=0,hudUpload=0,cacheHits=0;
 size_t modelDraws=0,modelUpload=0,modelBytes=0;
};
}
