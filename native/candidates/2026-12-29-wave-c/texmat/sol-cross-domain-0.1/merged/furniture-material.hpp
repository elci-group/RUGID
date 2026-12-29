#pragma once
#include <cstdint>
#include <array>
namespace teef_furniture {
// Logical role IDs isolated to these six legacy prop classes. Preserve original
// albedo and geometry; pages alias the existing, immutable cooked 64x64 bank.
// Aliases are prior artistic material profiles, not OEM/material calibration.
enum class Role:uint8_t {
 None=0, LampMast, LampArm, LampBase, LampHousing, LampDiffuser,
 BenchWood, BenchLeg, PostBody, PostBand, ConeBody, ConeBand,
 RailTube, RailUpright, RampDeck, RampEdge, RampBrace, RampEnd
};
struct Binding{Role role; uint8_t prop; uint8_t page; const char* name;};
inline constexpr std::array<Binding,17> binding{{
 {Role::LampMast,1,16,"lamp.mast.coat"}, {Role::LampArm,1,21,"lamp.arm.finish"},
 {Role::LampBase,1,16,"lamp.base.coat"}, {Role::LampHousing,1,21,"lamp.housing.finish"},
 {Role::LampDiffuser,1,33,"lamp.diffuser.opaque-appearance"},
 {Role::BenchWood,2,17,"bench.wood"}, {Role::BenchLeg,2,16,"bench.support.coat"},
 {Role::PostBody,3,16,"post.body.coat"}, {Role::PostBand,3,21,"post.band.smooth-proxy"},
 {Role::ConeBody,6,30,"cone.body.colour"}, {Role::ConeBand,6,33,"cone.band.smooth-proxy"},
 {Role::RailTube,4,37,"rail.tube.finish"}, {Role::RailUpright,4,37,"rail.upright.finish"},
 {Role::RampDeck,5,28,"ramp.deck"}, {Role::RampEdge,5,30,"ramp.edge.coloured-proxy"},
 {Role::RampBrace,5,17,"ramp.brace.wood-proxy"}, {Role::RampEnd,5,18,"ramp.end"}
}};
inline constexpr const Binding* find(Role r){
 auto u=unsigned(r);return u>0&&u<=binding.size()?&binding[u-1]:nullptr;
}
inline constexpr bool valid(Role r,unsigned prop){auto u=unsigned(r);return u>0&&u<=binding.size()&&binding[u-1].prop==prop;}
inline constexpr unsigned page(Role r){auto u=unsigned(r);return u>0&&u<=binding.size()?binding[u-1].page:255;}
static_assert(page(Role::LampMast)==16&&page(Role::ConeBody)==30&&page(Role::RampEnd)==18);
}
