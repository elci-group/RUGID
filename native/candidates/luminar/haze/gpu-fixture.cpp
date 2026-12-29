#include "haze.hpp"
#include <fstream>
#include <cassert>
using namespace haze;
int main(){
 Camera c{{0,2,0},{0,0,1},{1,0,0},{0,1,0},256,144,128,72,180};
 Weather w;w.enabled=true;w.visibilityM=180;w.humidity=.9;w.fogStrength=.9;w.pm25=70;w.plumes.push_back({{1,3,25},{9,5,10},{0,0,0},0,60,.08f});
 Light l;Config g;g.tile=16;
 Volume v;assert(v.build(c,w,l,{},g));
 std::ofstream o("gpu-fixture.bin",std::ios::binary);
 int m[]={c.width,c.height,v.stats.nx,v.stats.ny,v.stats.nz};o.write((char*)m,sizeof m);
 float q[]={g.nearZ,g.farZ};o.write((char*)q,sizeof q);
 for(auto&s:v.data())o.write((char*)&s,sizeof s);
 std::vector<uint32_t> rgb(size_t(c.width)*c.height);std::vector<float> z(rgb.size());
 for(int y=0;y<c.height;y++)for(int x=0;x<c.width;x++){size_t i=size_t(y)*c.width+x;rgb[i]=0xff000000u|uint32_t(x)|uint32_t(y*255/c.height)<<8|uint32_t(255-x)<<16;z[i]=(y<12?0.f:1.f/(.3f+float(x*x)/140+float(y)));}z[13]=NAN;z[32]=-1;
 o.write((char*)rgb.data(),rgb.size()*4);o.write((char*)z.data(),z.size()*4);
 assert(v.apply(rgb.data(),z.data(),rgb.size()));o.write((char*)rgb.data(),rgb.size()*4);assert(o.good());
}
