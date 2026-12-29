#include "durable.hpp"
#include <iostream>
int main(){
 using namespace rugid::mrmr;namespace d=rugid::mrmr::durable;
 d::Snapshot s;s.tick=10;s.users={{0,0,0,5},{1,1,0,8}};s.bodies[10]={0,1,0,Matter,0,1,.25};s.gates.push_back({0,1,Matter,4,1e12});
 for(auto&p:s.principals){p.inputSeq=1;p.ackTick=5;p.ackCursor=1;p.events.push_back({5,10,"claim",s.bodies[10]});}
 std::cout<<d::encode(s,d::MaxBytes,d::MaxEvents);
}
