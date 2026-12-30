#include "door-collider.hpp"
#include <cassert>
#include <iostream>
#include <iomanip>
#include <iterator>
#include <string>
using namespace jeep_wave06;
inline std::vector<uint8_t> read(char const*name){std::ifstream f(name,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
int main(){
 auto data=read("JeepWrangler-W06.dcoll"),w=read("pose-witness.bin");assert(w.size()==1440*17);
 Set x;assert(load(x,data)&&x.loaded);
 double maxerr=0;uint64_t count=0;unsigned ii=0;for(size_t off=0;off<w.size();off+=17){
  auto*p=w.data()+off;unsigned side=p[0];double ang=F(p+1);auto v=preview(x.doors[side],ii%48,ang,side);maxerr=std::max(maxerr,norm(v-V{F(p+5),F(p+9),F(p+13)}));ii++;count++;
 }
 assert(maxerr<1e-6&&count==1440);
 std::cout<<std::setprecision(12)<<"PASS native welded edge/volume/donor-pin, L="<<x.doors[0].volume<<" R="<<x.doors[1].volume<<" m3; "<<count<<" true Blender pose vertices, max discrepancy "<<maxerr<<" m\n";
 auto snapshot=x;
 int rejected=0;for(size_t i:{0,8,40,72,80,84,85,120,1400,2379}){
  auto altered=data;altered[i]^=1;assert(!load(x,altered));++rejected;
 }
 auto trunc=data;trunc.pop_back();assert(!load(x,trunc));rejected++;trunc=data;trunc.push_back(0);assert(!load(x,trunc));rejected++;
 // An attacker may rechecksum altered payload; source/pose receipt pin still fails closed.
 auto alter=data;alter[84+20]^=1;uint32_t c=crc32(0,alter.data()+84,alter.size()-84);for(int i=0;i<4;i++)alter[80+i]=uint8_t(c>>(i*8));assert(!load(x,alter));rejected++;
 assert(x.loaded);for(int i=0;i<2;i++)for(size_t j=0;j<x.doors[i].v.size();j++)assert(norm(x.doors[i].v[j]-snapshot.doors[i].v[j])==0);
 State s;
 for(unsigned side=0;side<2;side++){assert(tryOperational(s,x,side,0));for(int i=1;i<=84;i++){assert(!tryOperational(s,x,side,i*.5*std::acos(-1.0)/180)&&s.q==0);}}
 assert(!tryOperational(s,x,2,0)&&!tryOperational(s,x,0,std::nan(""))&&s.q==0);
 std::cout<<"PASS "<<rejected<<" malformed or changed inputs rejected transactionally; 168 nonzero operations refused while body clearance HOLD."<<std::endl;
}
