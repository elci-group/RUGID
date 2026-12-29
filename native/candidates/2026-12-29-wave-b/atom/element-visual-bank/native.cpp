#include "render.hpp"
#include "atom-texmat.hpp"
#include <cassert>
#include <memory>
#include <cstdio>
double now(){return 0;}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
using namespace rugid_atom;
int main(int argc,char**argv){assert(argc==2);bool on=atoi(argv[1])!=0;Bank bank;assert(bank.load("atom-texmat.bank"));
 auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});f->resolution(2);f->useLuminar=true;f->brixtonMode=true;f->brixtonTransport=false;f->fogRamp=0;f->useCharacterShadows=false;assert(f->texmatActive());
 f->eye={0,0,5};f->forward={0,0,-1};f->right={1,0,0};f->up={0,1,0};f->focus=960;f->cx=960;f->cy=506;
 f->image.assign(f->width*f->height,pack(V{19,32,43}));f->depth.assign(f->image.size(),0);f->brixtonEmission.assign(f->image.size(),0);f->tris.clear();for(auto&b:f->bins)b.clear();f->texmatShaded.fill(0);f->brixtonLit.fill(0);
 uint64_t samples=0;constexpr int A=24,B=16;for(auto e:elements){
  V c{(float(e.col)-8.5f)*.51f,(4.f-float(e.row))*.49f,0};V tint{float(e.r),float(e.g),float(e.b)};
  auto point=[&](int i,int j){float theta=6.2831853f*i/A,phi=3.14159265f*j/B;V n{cosf(theta)*sinf(phi),cosf(phi),sinf(theta)*sinf(phi)};V p=c+n*.183f;float rough=.62f,ao=1.f;auto shadeN=n;
   if(on){auto q=bank.sample(e.z,unsigned(float(i)*63/A),unsigned(float(j)*63/B),0);assert(q);samples++;shadeN=(n+V{(q->nx-128)/600.f,(q->ny-128)/600.f,0}).normal();rough=q->rough/255.f;ao=.7f+.3f*q->ao/255.f;}
   V key=V{-.4f,.7f,.7f}.normal();float d=.44f+.7f*std::max(0.f,shadeN.dot(key));float sp=powf(std::max(0.f,shadeN.dot((key+V{0,0,1}).normal())),6+34*(1-rough));return Point{f->camera(p),i/float(A),j/float(B),tint*(d*ao)+V{33,37,41}*sp};};
  for(int j=0;j<B;j++)for(int i=0;i<A;i++){auto a=point(i,j),b=point(i+1,j),c=point(i+1,j+1),d=point(i,j+1);if(j>0)f->tri(a,b,c,Frame::SOLID,.01f);if(j<B-1)f->tri(a,c,d,Frame::SOLID,.01f);}
 }
 f->raster();fprintf(stderr,"elements=118 native_triangles=%zu atomic_icon_channel_samples=%llu\n",f->tris.size(),(unsigned long long)samples);
 std::vector<unsigned char> row(f->width*3);for(int y=0;y<f->height;y++){for(int x=0;x<f->width;x++){auto q=f->image[y*f->width+x];row[3*x]=q;row[3*x+1]=q>>8;row[3*x+2]=q>>16;}assert(fwrite(row.data(),1,row.size(),stdout)==row.size());}
}
