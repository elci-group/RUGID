#pragma once
#include "submacro.hpp"
#include <cmath>
namespace rugid_submacro {
// Immutable frame-start snapshot. Caller binds a surveyed/author-approved local
// chart and stable surface owner, not merely a shared texture/material ID.
// One top chart = eight by eight cells; each cell is addressed on [0,1]^2.
struct Chart {
 U owner=0,tick=0;int page=-1;Key tileId{};
 std::array<Optical,64> values{};
 bool ready()const{return owner&&page>=8&&page<=10;}
 bool matches(U o,int p)const{return ready()&&owner==o&&page==p;}
 static Chart capture(const World&w,Key t,U owner,int page){
   if(!owner||page<8||page>10)throw std::invalid_argument("chart ownership/page");
   Chart c;c.owner=owner;c.page=page;c.tick=w.tick();c.tileId=t;
   for(int z=0;z<Side;++z)for(int x=0;x<Side;++x)c.values[z*Side+x]=w.top(t,x,z);
   return c;
 }
 Optical at(float u,float v)const{
   if(!ready()||!std::isfinite(u)||!std::isfinite(v)||u<0||u>1||v<0||v>1)return {};
   int x=std::min(7,int(u*8)),z=std::min(7,int(v*8));return values[z*8+x];
 }
};
}
