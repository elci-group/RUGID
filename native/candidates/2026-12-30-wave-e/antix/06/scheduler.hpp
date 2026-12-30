#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>
#include <stdexcept>
namespace antix {
// Cooperative deterministic tick-budget broker, not a thread pool or wall-clock guarantee.
// Callback consumes exactly one work slot if ready; it may decline when no work remains.
struct Worker { uint32_t id; uint32_t weight; };
class Broker {
 std::vector<Worker> workers;
 std::vector<uint32_t> wheel;
 size_t cursor=0;
 uint32_t globalCap, perAgentCap;
public:
 Broker(std::vector<Worker> in,uint32_t global,uint32_t per):workers(std::move(in)),globalCap(global),perAgentCap(per){
  if(workers.empty()||workers.size()>256||global==0||per==0||global>65536||per>global)throw std::invalid_argument("budget");
  std::sort(workers.begin(),workers.end(),[](auto a,auto b){return a.id<b.id;});
  for(size_t i=0;i<workers.size();i++)if(!workers[i].id||!workers[i].weight||workers[i].weight>8||(i&&workers[i].id==workers[i-1].id))throw std::invalid_argument("worker");
  for(uint32_t level=0;level<8;level++)for(size_t i=0;i<workers.size();i++)if(workers[i].weight>level)wheel.push_back(i);
 }
 struct Result {uint32_t total=0;std::vector<uint32_t> assigned;};
 template<class Work> Result run(Work&&work){
  Result out;out.assigned.resize(workers.size());
  size_t misses=0;
  while(out.total<globalCap&&misses<wheel.size()){
   auto i=wheel[cursor];cursor=(cursor+1)%wheel.size();
   if(out.assigned[i]>=perAgentCap||!work(workers[i].id)){++misses;continue;}
   misses=0;++out.assigned[i];++out.total;
  }
  return out;
 }
};
}
