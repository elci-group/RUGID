#include "scheduler.hpp"
#include <cassert>
#include <iostream>
#include <array>
int main(){
 antix::Broker b({{4,1},{2,1},{1,2},{3,1}},1,1);
 std::array<int,5> n{},last{},maxgap{};last.fill(-1);
 for(int t=0;t<10000;t++){
  auto x=b.run([&](auto id){++n[id];maxgap[id]=std::max(maxgap[id],t-last[id]);last[id]=t;return true;});
  assert(x.total==1);
 }
 assert(n[1]==4000&&n[2]==2000&&n[3]==2000&&n[4]==2000);
 for(int i=1;i<=4;i++)assert(maxgap[i]<=5);
 antix::Broker c({{1,8},{2,1},{3,1}},7,3);
 auto a=c.run([](auto id){return id==3;});assert(a.total==3&&a.assigned[2]==3);
 auto z=c.run([](auto){return false;});assert(z.total==0);
 int bad=0;auto fail=[&](auto ws,unsigned g,unsigned p){try{antix::Broker d(ws,g,p);}catch(const std::invalid_argument&){bad++;}};
 fail(std::vector<antix::Worker>{},1,1);fail(std::vector<antix::Worker>{{1,0}},1,1);fail(std::vector<antix::Worker>{{1,9}},1,1);fail(std::vector<antix::Worker>{{1,1},{1,2}},1,1);fail(std::vector<antix::Worker>{{0,1}},1,1);fail(std::vector<antix::Worker>{{1,1}},1,2);fail(std::vector<antix::Worker>{{1,1}},0,0);
 assert(bad==7);
 std::cout<<"weighted single-slot grants=4000,2000,2000,2000; worst eligible grant gap=5; idle reallocation=3; empty=0; malformed rejects=7\n";
}
