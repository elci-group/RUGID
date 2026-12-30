#include "contingency.hpp"
#include <cassert>
#include <iostream>
using namespace antix;
int main(){
 std::array<Ticket,4>a{{{0,Outcome::Success,true,true,1,99,11,50,80,4},{1,Outcome::Success,true,true,1,99,11,50,75,5},{2,Outcome::Failure,true,true,1,99,12,50,90,4},{3,Outcome::Failure,true,false,1,99,12,50,70,2}}};
 assert(chooseContinuation(a,{Outcome::Success,1,99,11,50})==1);
 assert(chooseContinuation(a,{Outcome::Failure,1,99,12,50})==2);
 assert(!chooseContinuation(a,{Outcome::Pending,1,99,11,50}));
 assert(!chooseContinuation(a,{Outcome::Success,2,99,11,50}));
 assert(!chooseContinuation(a,{Outcome::Success,1,98,11,50}));
 assert(!chooseContinuation(a,{Outcome::Success,1,99,12,50}));
 assert(!chooseContinuation(a,{Outcome::Success,1,99,11,51}));
 a[1].ready=false;assert(chooseContinuation(a,{Outcome::Success,1,99,11,50})==0);
 a[0].effort=NAN;assert(!chooseContinuation(a,{Outcome::Success,1,99,11,50}));
 std::swap(a[2],a[3]);assert(chooseContinuation(a,{Outcome::Failure,1,99,12,50})==2);
 std::cout<<"success/failure selection, pending, stale revision/state/scene/time, readiness, NaN, reorder: 10 checks passed\n";
}
