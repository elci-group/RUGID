#include "wakefield.hpp"
#include <iostream>
#include <iomanip>
#include <chrono>
#include <fstream>
#include <string>
#include <cassert>
using namespace rugid::wakefield;
int main(){std::cout<<std::setprecision(9);for(unsigned n:{64,96,256}){
 Grid g(n,n,.4);for(unsigned z=0;z<n;z++)for(unsigned x=0;x<n;x++)g.at(x,z).h=.06;double start=n*.2;
 auto t0=std::chrono::steady_clock::now();
 for(int k=0;k<240;k++){double p=start-1.+k/120.;g.clearObjects();assert(g.addObject({1,p,start,1.5,0,.65,.04,5,3}));assert(g.addRain(p,start,.00002,.65));assert(g.step(1./120));}
 auto t1=std::chrono::steady_clock::now();double ms=std::chrono::duration<double,std::milli>(t1-t0).count()/240;
 auto bytes=g.checkpoint();size_t cap=bytes.capacity();assert(g.restore(bytes));std::ifstream status("/proc/self/status");std::string line;while(std::getline(status,line))if(line.rfind("VmHWM:",0)==0)std::cout<<n<<" "<<line<<"\n";
 std::cout<<n<<" grid owned="<<g.ownedBytes()<<" checkpointBytes="<<bytes.size()<<" checkpointCapacity="<<cap<<" totalOwnedPlusCheckpoint="<<g.ownedBytes()+cap<<" ticks="<<g.counters.tick<<" internal="<<g.counters.substeps<<" ms/tick="<<ms<<"\n";
 }}
