#pragma once
#include "operators.hpp"
#include <string_view>
namespace municipal {
// Actual source identities from staged Terra fleet records and the exact RCV18 Blender comparator.
// These are candidate art identities, not proof of current operator ownership, native admission or real-world model specification.
struct FleetPin { std::string_view sha;Vehicle kind;bool actualHackneyCategory;const char* note;};
inline constexpr FleetPin fleetPins[]={
 {"3fbfacd021225c158d9530f0b9254ee2ef879a571f36f1f0dc82e0bac0943e49",Vehicle::RCV26Trade,true,"Hackney 26t trade RCV candidate"},
 {"c2e85863b214d78eca0ddf896d39a98fbad207271d47d1bfd57bb55201a04bad",Vehicle::RCV26Split,true,"Hackney 26t split RCV candidate"},
 {"e8b328950ac695a00d689fc45756967077f20177450ffd3913678609dc719a09",Vehicle::RCV18Comparator,false,"St Helier comparator; Hackney exact body and lift unverified"},
 {"bee75b6f74b1d33bb080424f745d4fae610e0ba1fd96ccbaf7229c0578bd6ff7",Vehicle::MaintenanceVan,false,"Fictional VEH-081 van; scenario assignment only"},
 {"f434b97e20c182365ea9bf32c676524ce2495c1fd73a0256134611129d4dd814",Vehicle::CivicVan,false,"V04 fictional civic response Sprinter donor"},
};
inline const FleetPin* findPin(std::string_view sourceSha,Vehicle declared){
 for(const auto&f:fleetPins)if(f.sha==sourceSha&&f.kind==declared)return &f;
 return nullptr;
}
// The host must affirm it has admitted the native mesh and exact wardrobe.
// Merely matching a staged art hash is not sufficient for live membership.
inline Decision bindAsset(Actor&a,Id actor,Id vehicle,Vehicle declared,Role role,std::string_view sourceSha,
 bool nativeAssetAdmitted,uint8_t observedUniform,bool seated){
 return bind(a,actor,vehicle,declared,role,nativeAssetAdmitted&&findPin(sourceSha,declared),observedUniform,seated);
}
}
