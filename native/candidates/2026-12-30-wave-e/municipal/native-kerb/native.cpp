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
 std::cout<<std::fixed<<std::setprecision(10);
 std::cout<<"SOURCE "<<r.faces.size()<<" "<<r.curbs.size()<<" "<<r.lower.size()<<" "<<r.railings.size()<<" "<<t.loE<<" "<<t.hiN<<" "<<t.step<<" "<<t.w<<" "<<t.h<<"\n";
 int row, q, f;float u,x,z;
 while(std::cin>>row>>q>>f>>u>>x>>z){
  V p{x,0,z};auto w=t.sample(p);
  if(f<0){
    std::cout<<row<<" "<<q<<" "<<f<<" "<<u<<" "<<x<<" "<<z<<" "<<r.roleAt(p)<<" "<<w.valid<<" "<<w.h<<" "<<(w.valid?r.level(p,33,t):0)<<" "<<(w.valid?r.level(p,31,t):0)<<"\n";
  }else{
    assert(f<int(r.curbs.size())&&u>=0&&u<=1);
    const auto&e=r.curbs[f]; V a=e.a,b=e.b;
    float ha=max(0.f,r.pavementOffset(a)-.032f),hb=max(0.f,r.pavementOffset(b)-.032f);V c=lerp(a,b,u);float ht=mix(ha,hb,u);
    std::cout<<row<<" "<<q<<" "<<f<<" "<<u<<" "<<x<<" "<<z<<" "<<r.roleAt(p)<<" "<<w.valid<<" "<<w.h<<" "<<c.x<<" "<<c.z<<" "<<c.y<<" "<<c.y+ht<<" "<<ha<<" "<<hb<<" "<<(max(ha,hb)>=.004f)<<"\n";
  }
 }
 assert(std::cin.eof());assert(t.failedLoads==0);
}
