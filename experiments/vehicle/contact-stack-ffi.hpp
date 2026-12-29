#pragma once
#include <array>
#include <cstdint>
#include <cstddef>
namespace rugid::texmat {
struct Law{double density,thickness,stiffness,yieldForce,hardening,stroke;};
struct Element{uint32_t id,law;std::array<double,3> lo,hi;uint32_t enabled,reserved;};
struct Input{uint32_t front,axis;int32_t direction;uint32_t reserved;double travel,work;};
struct Patch{uint32_t id,parent,active,reserved;double travel,residual,reaction,transmitted,work,touch,support;};
struct Result{uint32_t valid,count,stop,stopped;double travel,spent,remaining,reaction;};
struct StopImpulse{uint32_t valid,stopId;double impacterNs,supportNs,reboundJ,dissipatedJ;};
static_assert(sizeof(Law)==48 && sizeof(Element)==64 && sizeof(Input)==32 && sizeof(Patch)==72 && sizeof(Result)==48 && sizeof(StopImpulse)==40);
extern "C" Result rugid_texmat_contact_stack_v1(const Element*,size_t,const Law*,size_t,Input,Patch*,size_t);
extern "C" StopImpulse rugid_texmat_stop_impulse_v1(Result,double,double,uint32_t);
}
