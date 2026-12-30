#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-adapter.hpp"
#include <cassert>
#include <iostream>
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
int main(){
 assert(teef_human::load());auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});f->resolution(1);f->useLuminar=true;assert(f->enableHumanTexmat(true));
 size_t frames=0;uint64_t writes=0;double maxHeadPitch=0,maxHeadYaw=0,maxHeadRoll=0;std::array<double,10> armRange{};
 for(unsigned who=0;who<10;who++){
  ri::Gait g(ri::profiles[who],[](double,double){return 0.;});g.reset();
  double mn=1e6,mx=-1e6;
  for(int t=0;t<360;t++){auto s=g.step({{0,0,t<25||t>=310?0.:1.25}},1./60.);
   auto p=ordinaryPose(s,who);V wr=p.arms[0][2]-p.arms[0][0];double forward=wr.dot(p.forward);if(t>80&&t<280){mn=std::min(mn,forward);mx=std::max(mx,forward);}
   maxHeadPitch=std::max(maxHeadPitch,double(fabs(p.headPitch)));maxHeadYaw=std::max(maxHeadYaw,double(fabs(p.headYaw)));maxHeadRoll=std::max(maxHeadRoll,double(fabs(p.headRoll)));
   if(t%30!=0)continue;
   f->tris.clear();for(auto&b:f->bins)b.clear();f->image.assign(f->width*f->height,pack({48,55,62}));f->depth.assign(f->image.size(),0);f->texmatShaded.fill(0);for(auto&b:f->humanSamples)b.fill(0);for(auto&b:f->humanLayerReads)b.fill(0);
   V focus=p.root+Y*.91f;f->eye=focus+V{2.5f,.35f,2.0f};f->forward=(focus-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=900;f->useLuminar=true;f->brixtonMode=false;f->useCharacterShadows=false;f->fogRamp=0;f->wet=0;f->t=12.f;f->regionalLights={{focus+V{2,3,1},7.f}};
   teef_human::draw(*f,p,who,true);f->raster();uint64_t n=0;for(auto&b:f->humanSamples)for(auto i:b)n+=i;assert(n);writes+=n;frames++;
  }armRange[who]=mx-mn;
 }
 auto a=teef_human::walkAudit;std::cout<<"actual native frames "<<frames<<" material reads "<<writes<<" lengthChecks "<<a.lengthChecks<<" lengthError "<<a.maxLengthError<<" feet "<<a.feet<<" ankleError "<<a.maxFootError<<" wrists "<<a.wrists<<" wristError "<<a.maxWristError<<" shoulderError "<<a.maxShoulderError<<" vertices "<<a.vertices<<" nonfinite "<<a.nonfinite<<" headVertices "<<a.headVertices<<" headMaxRadians "<<maxHeadYaw<<" "<<maxHeadPitch<<" "<<maxHeadRoll<<" armForwardRange ";for(auto v:armRange)std::cout<<v<<" ";std::cout<<"\n";
 assert(frames==120&&a.nonfinite==0&&a.maxLengthError<2e-6&&a.maxFootError<2e-5&&a.maxWristError<.002&&a.maxShoulderError<.002&&a.headVertices>0);
}
