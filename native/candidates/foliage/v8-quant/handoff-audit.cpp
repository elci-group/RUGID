#include "quant-handoff.hpp"
#include <thread>
#include <atomic>
#include <vector>
#include <array>
#include <algorithm>
#include <cassert>
#include <iostream>
#include <cstdint>
using H=QuantHandoff;
uint64_t total=0;
static uint64_t payload(size_t i,unsigned pass){return ((i+1)*0x9e3779b97f4a7c15ull)^(uint64_t(pass)<<33);}
void run(size_t n,unsigned pass,unsigned skew){
 H h;std::vector<uint64_t> q(std::min(n,H::slots));
 std::thread producer([&]{for(size_t b=0;b<n;b+=H::block){assert(h.acquire(b));size_t end=std::min(b+H::block,n);
  for(size_t i=b;i<end;i++)if(i%11!=0){if(skew==0&&i%83==0)std::this_thread::yield();q[i&H::mask]=payload(i,pass);}
  h.publish(end);
 }});
 for(size_t b=0;b<n;b+=H::block){h.release(b);size_t end=std::min(b+H::block,n);h.await(end);
  for(size_t i=b;i<end;i++)if(i%11!=0){if(skew==1&&i%79==0)std::this_thread::yield();assert(q[i&H::mask]==payload(i,pass));total++;}
 }h.release(n);producer.join();
}
int main(){
 unsigned runs=0;
 for(unsigned k=0;k<8;k++)for(size_t n:{size_t(0),size_t(1),H::block-1,H::block,H::block+1,H::slots-1,H::slots,H::slots+1,H::slots+H::block+3,size_t(500000)}){run(n,k,k%2);runs++;}
 // Producer stalls for wrap, consumer cancels before retiring -> blocked producer exits.
 {H h;std::atomic<bool> parked{false},released{false};
  std::thread t([&]{assert(h.acquire(0));h.publish(H::block);assert(h.acquire(H::block));h.publish(H::slots);parked=true;assert(!h.acquire(H::slots));released=true;});
  while(!parked.load())std::this_thread::yield();h.cancel();t.join();assert(released);}
 // Consumer awaits a missing block; producer fails with exact exception.
 {H h;std::thread t([&]{try{throw std::range_error("expected");}catch(...){h.fail(std::current_exception());}});
  bool ok=false;try{h.await(1);}catch(const std::range_error&e){ok=std::string(e.what())=="expected";}t.join();assert(ok);}
 std::cout<<"runs="<<runs<<" ordered_active_values="<<total<<" producer_and_consumer_skew=1"<<" wrap_partial_and_zero=1 cancellation=1 producer_error=1\n";
}
