#include "durable.hpp"
#include <cassert>
#include <iostream>
using namespace rugid::mrmr;namespace d=rugid::mrmr::durable;
int main(){
 d::Snapshot s;s.tick=10;s.users={{0,0,0,5},{1,1,0,8}};s.bodies[10]={0,1,0,Matter,0,1,.25};
 for(auto&p:s.principals){p.inputSeq=19;p.ackTick=7;p.floor=1000000;p.ackCursor=p.floor;p.events={{8,10,"claim",s.bodies[10]},{9,10,"cross",s.bodies[10]}};}
 auto raw=d::encode(s,4096,8,true);assert(raw.substr(0,7)=="MRMRD03");auto y=d::decode(raw,4096,8,true);
 assert(y.principals[0].floor==1000000&&y.principals[0].events.size()==2&&y.principals[0].ackCursor==1000000&&d::encode(y,4096,8,true)==raw);
 assert(raw.find("1000001 8 10 claim")!=string::npos&&raw.find("1000002 9 10 cross")!=string::npos);
 unsigned rejected=0;auto rejects=[&](auto fn){bool fail=false;try{fn();}catch(const d::Error&){fail=true;}assert(fail);++rejected;};
 rejects([&]{d::decode(raw,4096,8,false);});
 rejects([&]{d::encode(s,4096,8,false);});
 rejects([&]{auto t=s;t.principals[0].floor++;d::encode(t,4096,8,true);});
 rejects([&]{auto t=s;t.principals[0].ackCursor+=3;d::encode(t,4096,8,true);});
 rejects([&]{auto t=s;t.principals[0].floor=SIZE_MAX-1;t.principals[0].ackCursor=SIZE_MAX-1;d::encode(t,4096,8,true);});
 rejects([&]{d::encode(s,4096,1,true);});
 rejects([&]{d::decode(raw.substr(0,raw.size()-1),4096,8,true);});
 rejects([&]{auto t=raw;t.back()^=1;d::decode(t,4096,8,true);});
 auto pack=[](string p){string x("MRMRD03\0",8);d::put64(x,p.size());d::put64(x,d::fnv(p));return x+p;};
 rejects([&]{auto t=raw.substr(d::Header);auto at=t.find("1000001 8 10 claim");assert(at!=string::npos);t.replace(at,7,"1000002");d::decode(pack(t),4096,8,true);});
 rejects([&]{auto t=raw.substr(d::Header);t+="\n";d::decode(pack(t),4096,8,true);});
 auto old=s;for(auto&p:old.principals){p.floor=0;p.ackCursor=0;}auto oldraw=d::encode(old,4096,8,false);assert(d::encode(d::decode(oldraw,4096,8,true),4096,8,false)==oldraw);
 std::cout<<"D03 codec: absolute floor=1000000, two suffix records, canonical roundtrip; "<<rejected<<" malformed/downgrade/cap cases refused; D02 opt-in migration read exact\n";
}
