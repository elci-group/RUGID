#include <cassert>
#include <render.hpp>
#include <east_terrain.hpp>
#include <route-surfaces.hpp>
#include <cassert>
#include <iomanip>
#include <iostream>
double now(){return 0;}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
int main(int argc,char**argv){
 assert(argc==2);
 auto path=std::string(argv[1]);teef_east::TerrainLayer t((path+"/route-terrain.tld").c_str());assert(t.ready);
 RouteSurfaces r; assert(r.load(path.c_str(),t));
 assert(r.faces.size()==78131&&r.curbs.size()==25922&&r.lower.size()==191);
 unsigned id=0; for(auto&e:r.curbs){float a=max(0.f,r.pavementOffset(e.a)-.032f),b=max(0.f,r.pavementOffset(e.b)-.032f); unsigned i=id++;if(max(a,b)<.004f)continue;float data[]={e.a.x,e.a.y,e.a.z,e.b.x,e.b.y,e.b.z,e.a.y+a,e.b.y+b,(e.b-e.a).span()/1.8f,max(a,b)/1.2f};fwrite(&i,4,1,stdout);fwrite(data,4,10,stdout);} }