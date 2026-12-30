#include <render.hpp>
#include <human-render.hpp>
#include <motion-filter.hpp>
#include "profiles.hpp"
#include "native-adapter.hpp"
#include <cassert>
#include <chrono>
#include <zlib.h>
#include <iostream>
double now(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
void ppm(Frame&f,const std::string&path){gzFile o=gzopen(path.c_str(),"wb5");assert(o);std::string a="P6\n"+std::to_string(f.width)+" "+std::to_string(f.height)+"\n255\n";assert(gzwrite(o,a.data(),a.size())==(int)a.size());std::vector<unsigned char> row(f.width*3);for(int y=0;y<f.height;y++){for(int x=0;x<f.width;x++){auto q=f.image[y*f.width+x];row[3*x]=q;row[3*x+1]=q>>8;row[3*x+2]=q>>16;}assert(gzwrite(o,row.data(),row.size())==(int)row.size());}assert(gzclose(o)==Z_OK);}
ri::P intent(int t,int fixture){if(t<60||t>=480)return {};if(fixture==0)return {0,0,1.25};if(fixture==1){if(t<200)return {0,0,1.05};if(t<340)return {.85,0,.6};return {1.,0,0};}return {0,0,1.1};}
double ground(int fixture,double x,double z){(void)x;if(fixture==2)return .032*std::sin(z*2)+.015*z;if(fixture==3)return z>=1.35?.45:0.;return 0.;}
int main(){
 assert(teef_human::load());auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});f->resolution(1);f->useLuminar=true;assert(f->enableHumanTexmat(true));
 double maxIK=0,maxNewSlip=0,maxOldSlip=0,sumNewSlip=0,sumOldSlip=0;size_t checks=0,stances=0;std::array<bool,8> rendered{};
 const int times[8]={55,90,115,165,210,280,365,550};
 for(unsigned who=0;who<10;who++)for(int fix=0;fix<4;fix++){
  ri::Gait g(ri::profiles[who],[fix](double x,double z){return ground(fix,x,z);});g.reset();teef_motion_filter::State old;
  auto last=g.sample();std::array<V,2> priorNew{},priorOld{},anchorRoot{};bool seen=false;
  for(int t=0;t<600;t++){
   auto s=g.step({intent(t,fix)},1./60.);auto p=ordinaryPose(s,who);auto raw=p;std::array<V,2> curNew{},curOld{};
   for(int k=0;k<2;k++){
    if(!seen||!last.state.feet[k].planted||!s.state.feet[k].planted)anchorRoot[k]=p.root;
    // Controlled comparison input: same accepted root and support interval; uncorrected
    // ankle target follows root by its stance displacement. Historical moving filter receives identical raw input.
    if(s.state.feet[k].planted){V d=p.root-anchorRoot[k];d.y=0;raw.legs[k][2]=p.legs[k][2]+d;}
    curNew[k]=exactSolvedAnkle(p,who,k);maxIK=std::max(maxIK,double((curNew[k]-p.legs[k][2]).length()));checks++;
   }
   if(fix==0||fix==1){auto oldOut=old.step(raw,0,0,0,false,[fix](V v){return float(ground(fix,v.x,v.z));},who);
    for(int k=0;k<2;k++){
     curOld[k]=exactSolvedAnkle(oldOut,who,k);
     if(seen&&last.state.feet[k].planted&&s.state.feet[k].planted){auto n=(curNew[k]-priorNew[k]).length(),o=(curOld[k]-priorOld[k]).length();maxNewSlip=std::max(maxNewSlip,double(n));maxOldSlip=std::max(maxOldSlip,double(o));sumNewSlip+=n;sumOldSlip+=o;stances++;}
    }
   }
   priorNew=curNew;priorOld=curOld;last=s;seen=true;
   if(who==8&&fix==1){
    for(int r=0;r<8;r++)if(t==times[r]){
      f->tris.clear();for(auto&b:f->bins)b.clear();f->image.assign(f->width*f->height,pack({48,55,62}));f->depth.assign(f->image.size(),0);f->texmatShaded.fill(0);for(auto&b:f->humanSamples)b.fill(0);for(auto&b:f->humanLayerReads)b.fill(0);
      V focus=p.root+Y*.9f;f->eye=focus+V{2.65f,.65f,2.6f};f->forward=(focus-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=720;f->useLuminar=true;f->brixtonMode=false;f->useCharacterShadows=false;f->fogRamp=0;f->wet=0;f->t=12.f;f->regionalLights={{focus+V{2,3,1},7.f}};
      for(int z=-4;z<5;z++)for(int x=-4;x<5;x++){float X=p.root.x+x*.5f,Z=p.root.z+z*.5f;V col=((z+x)&1)?V{73,85,90}:V{88,99,103};f->face({X,0,Z},{X+.5f,0,Z},{X+.5f,0,Z+.5f},{X,0,Z+.5f},col);}
      teef_human::draw(*f,p,who,true);
      // Small neutral graphical marker at each fixed anchor (not an impact or physical object).
      for(int k=0;k<2;k++)if(s.state.feet[k].planted){auto a=rv(s.state.feet[k].anchor);a.y=.002f;float w=.045f;V c{k==0?30.f:160.f,200,185};f->face(a+V{-w,0,-w},a+V{w,0,-w},a+V{w,0,w},a+V{-w,0,w},c);}
      f->raster();uint64_t writes=0;for(auto&b:f->humanSamples)for(auto n:b)writes+=n;assert(writes>0);ppm(*f,"frame-"+std::to_string(r)+".ppm.gz");std::cout<<"frame "<<r<<" tick "<<t<<" roleSamples "<<writes<<"\n";rendered[r]=true;
    }
   }
  }
 }
 for(auto b:rendered)assert(b);
 assert(maxIK<2e-5&&maxNewSlip<2e-5&&maxOldSlip>.001&&sumNewSlip<sumOldSlip*.001);
 std::cout<<"Native IK checks "<<checks<<" max residual m "<<maxIK<<" controlled comparison stance checks "<<stances<<" new max m "<<maxNewSlip<<" old max m "<<maxOldSlip<<" new total m "<<sumNewSlip<<" old total m "<<sumOldSlip<<"\n";
}
