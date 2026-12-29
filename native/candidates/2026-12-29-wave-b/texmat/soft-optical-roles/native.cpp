#include "render.hpp"
#include "human-default.hpp"
#include <cassert>
#include <memory>
#include <cstdio>
double now(){return 0;}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
using namespace trauma_core;
using namespace trauma_soft_visual;
int main(int argc,char**argv){assert(argc==2);int mode=atoi(argv[1]);assert(mode>=0&&mode<=2);
 Manifest m;m.registrySha=registryHash;m.syntheticFixture=true;for(size_t i=0;i<canonical.size();i++){BoneRecord b;b.id=canonical[i];b.shapeVerified=true;b.sourceShapeHash=b.placementProof=b.colliderHash=b.texmatProof=b.rigProof="synthetic-optical-fixture";b.role=MaterialRole::FauxStructuralBone;b.parent=i?0:-1;b.restLocal.origin={double(i)/100,0,0};m.bones.push_back(b);}
 HumanActor actor(m,mode==2?trauma_core::Mode::ExplicitLegacy:trauma_core::Mode::SkeletonRequired);auto before=actor.state().material.snapshot();
 auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});f->resolution(2);f->useLuminar=true;f->brixtonMode=true;f->brixtonTransport=true;f->fogRamp=0;f->useCharacterShadows=false;assert(f->texmatActive());
 f->eye={0,0,5};f->forward={0,0,-1};f->right={1,0,0};f->up={0,1,0};f->focus=1700;f->cx=960;f->cy=540;
 f->image.assign(f->width*f->height,pack(V{25,39,49}));f->depth.assign(f->image.size(),0);f->brixtonEmission.assign(f->image.size(),0);f->tris.clear();for(auto&b:f->bins)b.clear();f->texmatShaded.fill(0);f->brixtonLit.fill(0);
 uint64_t samples=0;constexpr int N=32;
 for(int role=0;role<9;role++){
  V c{(role%3-1)*1.35f,(1-role/3)*.90f,0.0f};
  auto point=[&](int i,int j){float u=i/float(N),v=j/float(N);auto a=actor.softOptical(specs[role].id,unsigned(u*63),unsigned(v*63),0,mode!=0);assert(a);samples++;
   float x=(u-.5f),y=(v-.5f);V p=c+V{x*1.21f,y*.70f,.20f*(1-4*x*x)*(1-4*y*y)};
   auto s=a->channels;V n=V{(s.nx-128)/110.f+x*.7f,(s.ny-128)/110.f+y*.7f,1}.normal();
   V rgb{float(a->tint.r),float(a->tint.g),float(a->tint.b)};float diff=.40f+.75f*std::max(0.f,n.dot(V{-.55f,.5f,.7f}.normal()));float oc=.60f+.40f*s.ao/255.f;
   float sp=powf(std::max(0.f,n.dot((V{-.55f,.5f,.7f}.normal()+V{0,0,1}).normal())),4+32*(1-s.rough/255.f));
   return Point{f->camera(p),u*4,v*4,rgb*(diff*oc)+V{45,49,51}*sp};};
  for(int j=0;j<N;j++)for(int i=0;i<N;i++){auto a=point(i,j),b=point(i+1,j),c=point(i+1,j+1),d=point(i,j+1);f->tri(a,b,c,Frame::SOLID,.01f);f->tri(a,c,d,Frame::SOLID,.01f);}
 }
 f->raster();assert(actor.state().material.snapshot()==before);fprintf(stderr,"samples=%llu native_triangles=%zu state_unchanged=yes\n",(unsigned long long)samples,f->tris.size());
 std::vector<unsigned char> row(f->width*3);for(int y=0;y<f->height;y++){for(int x=0;x<f->width;x++){auto q=f->image[y*f->width+x];row[x*3]=q;row[x*3+1]=q>>8;row[x*3+2]=q>>16;}assert(fwrite(row.data(),1,row.size(),stdout)==row.size());}
}
