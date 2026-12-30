#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-sensory.hpp"
#include "climb.hpp"
#include <cassert>
#include <cstdio>
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
using namespace teef_human;
struct View{std::unique_ptr<Park> pk=std::make_unique<Park>();std::unique_ptr<Frame> f=std::make_unique<Frame>(*pk,Frame::DistrictProbeTag{});uint64_t samples=0,rays=0,hits=0;
 View(){f->resolution(1);f->useLuminar=true;assert(f->enableHumanTexmat(true));}
 void paint(const teef_char::BodyPose&p,int who,climb::Rungs ladder,bool gap){
  f->tris.clear();for(auto&b:f->bins)b.clear();f->image.assign(1280*720,pack({40,50,59}));f->depth.assign(f->image.size(),0);f->texmatShaded.fill(0);for(auto&b:f->humanSamples)b.fill(0);
  // Fixed perspective across the entire climb, all rungs visible. 
  V focus={0,1.82f,.16f};f->eye=focus+V{2.9f,.12f,-2.75f};f->forward=(focus-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=800;f->cy=360;
  f->brixtonMode=false;f->useCharacterShadows=false;f->fogRamp=0;f->wet=0;f->t=12;f->regionalLights={{focus+V{2,2,-2},7.f}};
  f->meshCollect=true;f->meshReceive=true;f->meshReceiverTex=Frame::DIESEL_FIRST;f->meshLight.begin();
  for(int z=-5;z<=5;z++)for(int x=-5;x<=5;x++){float X=x*.55f,Z=z*.55f;V col=((z+x)&1)?V{80,90,94}:V{85,95,99};f->face({X,0,Z},{X+.55f,0,Z},{X+.55f,0,Z+.55f},{X,0,Z+.55f},col,Frame::DIESEL_FIRST);}
  float top=ladder.y(ladder.count-1)+.13f;
  for(float x:{-.31f,.31f}){f->box({x,top*.5f,ladder.z},V{.021f,0,0},Y*(top*.5f),V{0,0,.037f},{114,125,132});}
  for(int r=0;r<ladder.count;r++)if(ladder.available(r)){f->box({0,ladder.y(r),ladder.z},V{.31f,0,0},Y*.018f,V{0,0,.035f},{162,170,174});}
  draw(*f,p,who,true);assert(groundAudit.valid);f->meshCollect=false;
  assert(f->meshLight.build());assert(f->meshLight.bake({2,4.5f,-1.5f},7.f,-3,-3,6,0,[](int tex,float u,float v){return !surface(tex)||(sample(tex,u,v)>>24)>=102;}));rays+=f->meshLight.stats.rays;hits+=f->meshLight.stats.blocked;f->raster();for(auto&b:f->humanSamples)for(auto v:b)samples+=v;
 }
};
int main(int argc,char**argv){using namespace climb;assert(load());int who=argc>1?atoi(argv[1]):0;int miss=argc>2?atoi(argv[2]):-1;int smoke=argc>3;View v;std::vector<unsigned char>rgb(1280*720*3);
 ri::Floor ff=[](double,double){return 0.;};std::function<float(V)> query=[](V){return 0.f;};ri::GroundControl gp;gp.expected=ff;BalanceWalker w(who,who%2,ff,gp,query);auto base=w.pose();Rungs ladder;ladder.missing=miss;Controller c(who,ladder,base);
 FILE*pipe=nullptr;char cmd[1024];if(!smoke){snprintf(cmd,sizeof(cmd),"ffmpeg -v error -y -f rawvideo -s 1280x720 -pix_fmt rgb24 -r 24 -i - -vf \"drawbox=x=0:y=0:w=iw:h=49:c=0x18292c:t=fill,drawtext=text='RUGID   /   LADDER INTIMATION':fontsize=23:x=27:y=11:fontcolor=white,drawtext=text='%s':fontsize=18:x=785:y=15:fontcolor=0xabddcf\" -an -c:v libx264 -pix_fmt yuv420p -preset fast -threads 2 -crf 21 -movflags +faststart scene-%d-%d.mp4",miss<0?"AVAILABLE RUNGS":"RUNG REMOVED",who,miss);pipe=popen(cmd,"w");assert(pipe);}
 int frames=0,end=-1;
 for(int t=0;t<1800;t++){if(t>60&&!c.done&&!c.blocked)c.tick(1./60);if((c.done||c.blocked)&&end<0)end=t;if(end>=0&&t>end+75)break;if(smoke){if(t!=0&&t!=95&&t!=150&&t!=230&&t!=340&&t!=475&&t!=650)continue;}else if(t&&t*24/60==(t-1)*24/60)continue;
  v.paint(c.pose(),who,ladder,miss>=0);for(size_t i=0;i<v.f->image.size();i++){auto px=v.f->image[i];rgb[3*i]=px;rgb[3*i+1]=px>>8;rgb[3*i+2]=px>>16;}
  if(smoke){snprintf(cmd,sizeof(cmd),"ffmpeg -v error -y -f rawvideo -s 1280x720 -pix_fmt rgb24 -i - -frames:v 1 -threads 1 -q:v 3 smoke-%d-%d-%d.jpg",who,miss,t);FILE*p=popen(cmd,"w");assert(p&&fwrite(rgb.data(),1,rgb.size(),p)==rgb.size()&&pclose(p)==0);}else assert(fwrite(rgb.data(),1,rgb.size(),pipe)==rgb.size());frames++;
 }
 if(pipe)assert(pclose(pipe)==0);
 printf("rig %d missing %d frames %d completed %d stopped %d transitions %d skips %d native TexMat samples %llu floor Luminar rays %llu hits %llu\n",who,miss,frames,c.done,c.blocked,c.transitions,c.skips,(unsigned long long)v.samples,(unsigned long long)v.rays,(unsigned long long)v.hits);
}
