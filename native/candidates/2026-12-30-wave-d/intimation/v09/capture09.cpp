#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-sensory.hpp"
#include <cassert>
#include <cstdio>
#include <memory>
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
struct TurnOverlay{
 std::vector<unsigned char>&rgb;int off;
 void pixel(int x,int y,int r,int g,int b){if(x<0||x>=640||y<48||y>=720)return;size_t p=(y*1280+(x+off))*3;rgb[p]=r;rgb[p+1]=g;rgb[p+2]=b;}
 void box(int x,int y,int w,int h,int r,int g,int b){for(int j=y;j<y+h;j++)for(int i=x;i<x+w;i++)pixel(i,j,r,g,b);}
 void dot(int x,int y,int rad,int r,int g,int b){for(int i=-rad;i<=rad;i++)for(int j=-rad;j<=rad;j++)if(i*i+j*j<=rad*rad)pixel(x+i,y+j,r,g,b);}
 void line(V a,V b,int r,int g,int c,int rad){int n=int(ceil(hypot(b.x-a.x,b.y-a.y)));for(int i=0;i<=n;i++){double t=n>0?double(i)/n:0;dot(int(round(a.x+(b.x-a.x)*t))-320,int(round(a.y+(b.y-a.y)*t)),rad,r,g,c);}}
 void digits(int x,int y,int val,int color){constexpr unsigned bit[]={0x7b6f,0x2492,0x73e7,0x73cf,0x5bc9,0x79cf,0x79ef,0x7249,0x7bef,0x7bcf};char buf[16];snprintf(buf,sizeof buf,"%d",val);int r=color>>16,g=(color>>8)&255,b=color&255;for(char*c=buf;*c;c++,x+=13)if(*c>='0'&&*c<='9'){unsigned a=bit[*c-'0'];for(int i=0;i<15;i++)if((a>>(14-i))&1)box(x+(i%3)*3,y+(i/3)*3,3,3,r,g,b);}}
};
int main(){assert(teef_human::load());auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});f->resolution(1);f->useLuminar=true;assert(f->enableHumanTexmat(true));
 std::vector<unsigned char> data(f->width*f->height*3);
 const char*cmd="ffmpeg -v error -y -f rawvideo -pix_fmt rgb24 -s 1280x720 -r 24 -i - -vf \"drawbox=x=0:y=0:w=iw:h=48:c=0x142029:t=fill,drawbox=x=638:y=48:w=4:h=672:c=0x16242b:t=fill,drawtext=text='0.8  /  PREVIOUS TURN':fontsize=22:x=22:y=12:fontcolor=white,drawtext=text='0.9  /  CURVATURE-AWARE TURN':fontsize=22:x=662:y=12:fontcolor=0x72e1bd,drawtext=text='LEFTWARD CURVE':fontsize=17:x=22:y=60:fontcolor=white:enable='lt(t,6)',drawtext=text='RIGHTWARD CURVE':fontsize=17:x=22:y=60:fontcolor=white:enable='gte(t,6)',drawtext=text='SAME VOLUNTARY DIRECTION COMMAND':fontsize=14:x=662:y=60:fontcolor=white,drawtext=text='OLD MOTOR TARGET':fontsize=15:x=22:y=610:fontcolor=white,drawtext=text='TURN EFFORT  /  UNIT-LESS':fontsize=15:x=662:y=610:fontcolor=white,drawtext=text='INSIDE':fontsize=14:x=664:y=652:fontcolor=white,drawtext=text='OUTSIDE':fontsize=14:x=965:y=652:fontcolor=white,drawtext=text='HEAD LEAD / RELATIVE PELVIS (deg)':fontsize=14:x=662:y=687:fontcolor=white,drawtext=text='Green = committed foot heading  |  Blue = swing heading':fontsize=15:x=22:y=680:fontcolor=0xbacdd0,drawtext=text='ORDINARY WALKING  /  SAME SOURCE ASSETS':fontsize=14:x=22:y=640:fontcolor=0xbacdd0\" -an -c:v libx264 -pix_fmt yuv420p -preset fast -crf 21 -movflags +faststart RUGID-Natural-Turn-0.9.mp4";
 FILE*pipe=popen(cmd,"w");assert(pipe);unsigned frames=0;uint64_t materials=0,shadowRays=0,shadowBlocked=0;double peakEff=0,peakLead=0;
 for(int scene=0;scene<2;scene++){int sign=scene?1:-1;unsigned who=scene?3:8;
  ri::Floor ground=[](double,double){return 0.;};ri::GroundControl policy;policy.expected=ground;std::function<float(V)> field=[](V){return 0.f;};
  SensorWalker old(who,who%2,ground,policy,field,735.,false);TurnWalker revised(who,who%2,ground,policy,field,735.);
  for(int t=0;t<360;t++){
   double goal=sign*std::clamp((t-45)*.011,0.,1.6);ri::P desire=t<12||t>332?ri::P{}:ri::P{1.2*sin(goal),0,1.2*cos(goal)};old.step({desire},1./60.);revised.step({desire},1./60.);
   if(t>0&&(t*24/60)==((t-1)*24/60))continue;
   for(int mode=0;mode<2;mode++){const SensorWalker&w=mode?static_cast<const SensorWalker&>(revised):old;auto p=w.pose();auto&s=w.sample().state;
    f->tris.clear();for(auto&b:f->bins)b.clear();f->image.assign(f->width*f->height,pack({48,55,62}));f->depth.assign(f->image.size(),0);f->texmatShaded.fill(0);for(auto&b:f->humanSamples)b.fill(0);for(auto&b:f->humanLayerReads)b.fill(0);
    V focus=p.root+Y*.91f;f->eye=focus+(scene?V{-2.8f,.45f,2.65f}:V{2.8f,.45f,2.65f});f->forward=(focus-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=885;f->cy=310;f->useLuminar=true;f->brixtonMode=false;f->useCharacterShadows=false;f->fogRamp=0;f->wet=0;f->t=12.f;f->regionalLights={{focus+V{2,3,1},7.f}};
    f->meshCollect=true;f->meshReceive=true;f->meshReceiverTex=Frame::DIESEL_FIRST;f->meshLight.begin();int ix=int(floorf(p.root.x*2)),iz=int(floorf(p.root.z*2));
    for(int z=iz-8;z<=iz+8;z++)for(int x=ix-8;x<=ix+8;x++){float X=x*.5f,Z=z*.5f;V col=((z+x)&1)?V{73,85,90}:V{88,99,103};f->face({X,0,Z},{X+.5f,0,Z},{X+.5f,0,Z+.5f},{X,0,Z+.5f},col,Frame::DIESEL_FIRST);}
    teef_human::draw(*f,p,who,true);assert(teef_human::groundAudit.valid);f->meshCollect=false;assert(f->meshLight.build());assert(f->meshLight.bake(p.root+V{1.7f,4.1f,1.0f},7.f,p.root.x-4.f,p.root.z-4.f,8.f,0.f,[](int tex,float u,float v){return !teef_human::surface(tex)||(teef_human::sample(tex,u,v)>>24)>=102;}));shadowRays+=f->meshLight.stats.rays;shadowBlocked+=f->meshLight.stats.blocked;f->raster();for(auto&b:f->humanSamples)for(auto n:b)materials+=n;
    for(int y=0;y<720;y++)for(int x=0;x<640;x++){auto a=f->image[y*1280+x+320];size_t i=y*1280+x+640*mode;data[3*i]=a;data[3*i+1]=a>>8;data[3*i+2]=a>>16;}
    TurnOverlay m{data,mode*640};
    for(int k=0;k<2;k++){V ankle=teef_human::kneeActual[k].e;const bool plant=s.feet[k].planted;V tip=ankle+p.shoeForward[k]*.24f;
      // Actual posed shoe heading, not the controller's unaccepted forecast.
      auto a=f->screen(ankle),b=f->screen(tip);m.line(a,b,plant?90:100,plant?225:173,plant?173:255,2);m.dot(int(a.x)-320,int(a.y),4,plant?90:100,plant?225:173,plant?173:255);}
    m.box(0,596,640,124,20,32,40);
    if(mode){
      int in=sign>0?1:0,out=1-in;double u=s.turn.turnEffort[in],v=s.turn.turnEffort[out];m.box(22,675,240,10,45,64,71);m.box(22,675,int(u*240),10,92,211,171);m.digits(268,672,int(round(u*100)),0xe1f0ee);m.box(323,675,240,10,45,64,71);m.box(323,675,int(v*240),10,115,174,211);m.digits(569,672,int(round(v*100)),0xe1f0ee);
      double lead=std::abs(s.turn.enabled?ri::angle(s.turn.head-s.yaw):0.);m.digits(590,689,int(round(lead*180/ri::pi)),0xe1f0ee);
      peakEff=std::max(peakEff,std::abs(u-v));peakLead=std::max(peakLead,lead);
    }
   }
   assert(fwrite(data.data(),1,data.size(),pipe)==data.size());frames++;
  }
  assert(old.rejected==0&&revised.rejected==0);printf("scene=%d actor=%u oldSteps=%llu revisedSteps=%llu oldYaw=%.9g revisedYaw=%.9g\n",scene,who,(unsigned long long)old.sample().state.steps,(unsigned long long)revised.sample().state.steps,old.sample().state.yaw,revised.sample().state.yaw);
 }
 assert(pclose(pipe)==0&&frames==288&&peakEff>.05);printf("native frames=%u humanSamples=%llu floorShadowRays=%llu blocked=%llu peakEffortDifference=%.9g peakRelativeHeadLead=%.9g\n",frames,(unsigned long long)materials,(unsigned long long)shadowRays,(unsigned long long)shadowBlocked,peakEff,peakLead);
}
