#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-sensory.hpp"
#include <work-task.hpp>
#include <cassert>
#include <cstdio>
#include <unistd.h>
#include <fcntl.h>
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
int main(){using namespace work011;using namespace teef_human;fflush(stdout);int out=dup(1),quiet=open("/dev/null",O_WRONLY);assert(dup2(quiet,1)>=0);close(quiet);assert(load());auto pk=std::make_unique<Park>();auto f=std::make_unique<Frame>(*pk,Frame::DistrictProbeTag{});f->resolution(1);assert(f->enableHumanTexmat(true));fflush(stdout);assert(dup2(out,1)>=0);close(out);std::vector<V> points;taskSurfaceAudit=&points;
 unsigned frames=0;for(int who=0;who<10;who++)for(int mirror=0;mirror<2;mirror++){
 ri::Floor ff=[](double,double){return 0.;};std::function<float(V)> field=[](V){return 0.f;};ri::GroundControl gp;gp.expected=ff;BalanceWalker w(who,who%2,ff,gp,field);for(int i=0;i<30;i++)w.step({},1./60.);auto base=w.pose();auto st=fixture(base,who,mirror);
#ifdef V012
 st.coherent=false;
#endif
 Task task(who,st,base);for(int t=0;t<480;t++){assert(task.step(t==30?Event::Take:t==210?Event::Place:Event::Tick,1./60.,base));if(t%53!=0)continue;auto p=task.pose();for(int l=0;l<3;l++){points.clear();f->tris.clear();for(auto&b:f->bins)b.clear();f->image.assign(1280*720,pack({60,69,75}));f->depth.assign(f->image.size(),0);V focus=p.root+Y*.9f;f->eye=focus+(l==0?V{2.1f,.3f,2.02f}:l==1?V{8.f,3,11.5f}:V{24.f,6,31.f});f->forward=(focus-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=900;f->cy=360;f->useLuminar=true;f->brixtonMode=false;f->useCharacterShadows=false;f->fogRamp=0;f->wet=0;f->t=12.f;f->regionalLights={{focus+V{2,3,1},7.f}};draw(*f,p,who,true);assert(groundAudit.valid&&points.size()==population[who].lod[l].v.size());assert(fwrite(points.data(),sizeof(V),points.size(),stdout)==points.size());assert(fwrite(turnActualLinks.data(),sizeof(Link),43,stdout)==43);if((who==3||who==8)&&l==0){f->raster();assert(fwrite(f->image.data(),4,f->image.size(),stdout)==f->image.size());assert(fwrite(f->depth.data(),sizeof(f->depth[0]),f->depth.size(),stdout)==f->depth.size());}++frames;}}}
 assert(frames==600);fprintf(stderr,"600 geometry and link poses, 40 RGB+depth frames\n");}
