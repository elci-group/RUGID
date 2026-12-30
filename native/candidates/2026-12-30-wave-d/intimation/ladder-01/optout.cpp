#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-sensory.hpp"
#include <cassert>
#include <cstdio>
#include <unistd.h>
#include <fcntl.h>
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
int main(){fflush(stdout);int out=dup(1),quiet=open("/dev/null",O_WRONLY);assert(out>=0&&quiet>=0&&dup2(quiet,1)>=0);close(quiet);assert(teef_human::load());auto pk=std::make_unique<Park>();auto f=std::make_unique<Frame>(*pk,Frame::DistrictProbeTag{});f->resolution(1);assert(f->enableHumanTexmat(true));fflush(stdout);assert(dup2(out,1)>=0);close(out);unsigned frames=0;
 for(int who=0;who<10;who++){double load=who%2?8:0;ri::Floor ff=[](double,double){return 0.;};std::function<float(V)> field=[](V){return 0.f;};ri::GroundControl gp;gp.expected=ff;BalanceWalker w(who,who%2,ff,gp,field,load,true);
 for(int i=0;i<200;i++){w.step({i<30?ri::P{}:ri::P{.09,0,1.08}},1./60.);if(i!=9&&i!=78&&i!=162)continue;auto p=w.pose();
 for(int l=0;l<3;l++){f->tris.clear();for(auto&b:f->bins)b.clear();f->image.assign(1280*720,pack({60,69,75}));f->depth.assign(f->image.size(),0);V focus=p.root+Y*.9f;f->eye=focus+(l==0?V{2.1f,.3f,2.02f}:l==1?V{8.f,3,11.5f}:V{24.f,6,31.f});f->forward=(focus-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=900;f->cy=360;f->useLuminar=true;f->brixtonMode=false;f->useCharacterShadows=false;f->fogRamp=0;f->wet=0;f->t=12.f;f->regionalLights={{focus+V{2,3,1},7.f}};teef_human::draw(*f,p,who,true);f->raster();assert(fwrite(f->image.data(),4,f->image.size(),stdout)==f->image.size());assert(fwrite(f->depth.data(),sizeof(f->depth[0]),f->depth.size(),stdout)==f->depth.size());frames++;}}assert(!w.rejected);}
 assert(frames==90);fprintf(stderr,"exact-stream frames %u\n",frames);}
