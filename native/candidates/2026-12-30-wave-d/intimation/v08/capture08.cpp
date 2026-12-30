#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-sensory.hpp"
#include "fixtures.hpp"
#include <cassert>
#include <cstdio>
#include <memory>
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
struct Canvas{std::vector<unsigned char>&data;void rect(int x,int y,int w,int h,int r,int g,int b){for(int Y=std::max(0,y);Y<std::min(720,y+h);Y++)for(int X=std::max(0,x);X<std::min(1280,x+w);X++){size_t i=3*(Y*1280+X);data[i]=r;data[i+1]=g;data[i+2]=b;}}
 void digits(int x,int y,int val,int rgb,bool percent=false){constexpr unsigned bit[]={0x7b6f,0x2492,0x73e7,0x73cf,0x5bc9,0x79cf,0x79ef,0x7249,0x7bef,0x7bcf};char buf[16];snprintf(buf,sizeof(buf),"%d",val);int r=rgb>>16,g=(rgb>>8)&255,b=rgb&255;
 for(char*c=buf;*c;c++,x+=17)if(*c>='0'&&*c<='9'){unsigned a=bit[*c-'0'];for(int i=0;i<15;i++)if((a>>(14-i))&1)rect(x+(i%3)*4,y+(i/3)*4,4,4,r,g,b);}
 if(percent){rect(x+1,y+1,4,4,r,g,b);rect(x+11,y+15,4,4,r,g,b);for(int i=0;i<6;i++)rect(x+12-i*2,y+i*3,2,3,r,g,b);}
 }};
int main(){
 assert(teef_human::load());auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});f->resolution(1);f->useLuminar=true;assert(f->enableHumanTexmat(true));
 std::vector<unsigned char> data(f->width*f->height*3);
 const char*cmd="ffmpeg -v error -y -f rawvideo -pix_fmt rgb24 -s 1280x720 -r 24 -i - -vf \"drawtext=text='RUGID   /   INTIMATION 0.8':fontsize=22:x=22:y=20:fontcolor=white,drawtext=text='PLANNED  /  EXPECTED RIDGE':fontsize=18:x=22:y=52:fontcolor=0x73dfb7:enable='lt(t,4)',drawtext=text='FUSED  /  SURPRISE RIDGE':fontsize=18:x=22:y=52:fontcolor=0x73dfb7:enable='between(t,4,7.999)',drawtext=text='OBSERVATION UNAVAILABLE  /  NO INVENTED SIGNAL':fontsize=16:x=22:y=52:fontcolor=0xffb27c:enable='gte(t,8)',drawtext=text='FUNCTIONAL SENSE STATE':fontsize=20:x=923:y=25:fontcolor=white,drawtext=text='Confidence bars, not nerve recordings':fontsize=14:x=923:y=55:fontcolor=0xb9cbd1,drawtext=text='PEAK OBSERVED ERROR (mm)':fontsize=14:x=923:y=497:fontcolor=white,drawtext=text='PEAK AUTOMATIC OFFSET (mm)':fontsize=14:x=923:y=574:fontcolor=white,drawtext=text='Grey = unknown or stale':fontsize=14:x=923:y=661:fontcolor=0xb9cbd1,drawtext=text='SLOW MOTION  0.5x':fontsize=14:x=23:y=688:fontcolor=white,drawtext=text='FORECAST TERRAIN':fontsize=15:x=923:y=100:fontcolor=white,drawtext=text='OBSERVED TERRAIN':fontsize=15:x=923:y=147:fontcolor=white,drawtext=text='HEAD ORIENTATION':fontsize=15:x=923:y=194:fontcolor=white,drawtext=text='TRUNK ORIENTATION':fontsize=15:x=923:y=241:fontcolor=white,drawtext=text='JOINT POSITION / RATE':fontsize=15:x=923:y=288:fontcolor=white,drawtext=text='PLANTAR CONTACT':fontsize=15:x=923:y=335:fontcolor=white,drawtext=text='MOTOR INTENTION':fontsize=15:x=923:y=382:fontcolor=white,drawtext=text='MOTOR COPY ESTIMATE':fontsize=15:x=923:y=429:fontcolor=white\" -an -c:v libx264 -pix_fmt yuv420p -preset fast -crf 21 -movflags +faststart RUGID-Sensory-Walk-0.8.mp4";
 FILE*pipe=popen(cmd,"w");assert(pipe);unsigned frames=0;uint64_t reads=0,functionalSamples=0;double maxDelta=0,maxShift=0;
 for(int scene=0;scene<3;scene++){unsigned who=8;GroundFixture field{3};if(scene==0){field.active=true;field.centre={-.077,0,.70};}
  ri::Floor ground=[&](double x,double z){return field.h(x,z);};ri::GroundControl policy;policy.expected=[&](double x,double z){return scene==0?ground(x,z):0;};
  std::function<float(V)> actual=[&](V p){return float(ground(p.x,p.z));};SensorWalker walker(who,0,ground,policy,actual,735);
  int start=-1,injected=-1;ri::P plan{};double hd=0;double displayedDelta=0,displayedShift=0;
  for(int t=0;t<120;t++){
   // 120 simulation ticks/60 =2 seconds, rendered at half speed using 96 video frames.
   SenseAvailability mask;if(scene==2)mask.enabled[unsigned(ri::SenseChannel::ObservedTerrain)]=false;auto&s=walker.step({{0,0,t<10||t>=112?0.:1.25}},1./60.,mask);
   if(s.planned&&start<0&&s.state.swing>=0){start=t;plan=s.state.end;hd=s.state.headingEnd;}
   if(scene>0&&injected<0&&start>=0&&t>=start+3&&s.state.swing>=0){field.active=true;field.centre=plan+ri::rotate({.008,0,.04},hd);field.yaw=hd;injected=t;}
   if(t>0&&(t*48/60)==((t-1)*48/60))continue;
   auto p=walker.pose();f->tris.clear();for(auto&b:f->bins)b.clear();f->image.assign(f->width*f->height,pack({48,55,62}));f->depth.assign(f->image.size(),0);f->texmatShaded.fill(0);for(auto&b:f->humanSamples)b.fill(0);for(auto&b:f->humanLayerReads)b.fill(0);
   V focus=p.root+Y*.91f;f->eye=focus+V{3.15f,.25f,1.1f};f->forward=(focus-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=985;f->cx=448;f->cy=355;f->useLuminar=true;f->brixtonMode=false;f->useCharacterShadows=false;f->fogRamp=0;f->wet=0;f->t=12.f;f->regionalLights={{focus+V{2,3,1},7.f}};
   // Explicit local visual terrain mesh sampled from the very same height field.
   int ix=int(floorf(p.root.x*20)),iz=int(floorf(p.root.z*20));
   auto point=[&](float x,float z){return V{x,float(ground(x,z)),z};};
   for(int j=iz-48;j<=iz+48;j++)for(int i=ix-48;i<=ix+48;i++){float X=i*.05f,Z=j*.05f;auto A=point(X,Z),B=point(X+.05f,Z),C=point(X+.05f,Z+.05f),D=point(X,Z+.05f);
    float h=std::max({A.y,B.y,C.y,D.y}),line=((i/5+j/5)&1)?1.f:.85f;V col=V{84,105,111}*line+V{90,39,-35}*clamp(h/.020f,0.f,1.f);
    f->face(A,B,C,D,col);}
   teef_human::draw(*f,p,who,true);auto&r=teef_human::groundAudit;assert(r.valid);f->raster();for(auto&b:f->humanSamples)for(auto n:b)reads+=n;
   for(size_t i=0;i<f->image.size();i++){auto a=f->image[i];data[3*i]=a;data[3*i+1]=a>>8;data[3*i+2]=a>>16;}
   Canvas c{data};c.rect(905,0,375,720,20,32,40);c.rect(905,0,4,720,72,123,122);c.rect(20,79,310,3,84,137,132);
   auto&obs=walker.observations();auto&ad=walker.advice();functionalSamples+=ri::channelCount;
   for(unsigned k=0;k<ri::channelCount;k++){const auto&sig=obs.channels[k];int y=126+47*k;c.rect(924,y,277,11,45,64,71);
    if(sig.known&&sig.reliability()>0){c.rect(924,y,int(277*sig.reliability()),11,92,211,171);c.digits(1215,y-3,int(round(sig.reliability()*100)),0xe1f0ee);}
    else c.rect(924,y,14,11,103,111,116);
   }
   displayedDelta=std::max(displayedDelta,ad.residual);displayedShift=std::max(displayedShift,(s.state.end-s.state.originalEnd).flat());maxDelta=std::max(maxDelta,displayedDelta);maxShift=std::max(maxShift,displayedShift);
   c.rect(925,524,310,11,45,64,71);c.rect(925,524,int(310*clamp(float(displayedDelta/.025),0.f,1.f)),11,237,150,84);c.digits(925,542,int(round(displayedDelta*1000)),0xffc08a);
   c.rect(925,600,310,11,45,64,71);c.rect(925,600,int(310*clamp(float(displayedShift/.065),0.f,1.f)),11,92,211,171);c.digits(925,618,int(round(displayedShift*1000)),0xe1f0ee);
   assert(fwrite(data.data(),1,data.size(),pipe)==data.size());frames++;
  }
  printf("scene %d steps %llu voluntary %llu response %llu rejected %llu\n",scene,(unsigned long long)walker.sample().state.steps,(unsigned long long)walker.sample().state.plannedShifts,(unsigned long long)walker.sample().state.responseTicks,(unsigned long long)walker.rejected);
 }
 assert(pclose(pipe)==0&&frames==288);printf("frames=%u samples=%llu functionalChannelSamples=%llu maxDelta=%.9g maxShift=%.9g\n",frames,(unsigned long long)reads,(unsigned long long)functionalSamples,maxDelta,maxShift);
}
