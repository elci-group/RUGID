#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-sensory.hpp"
#include <cassert>
#include <cstdio>
#include <memory>
#include <deque>
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
struct Overlay{
 std::vector<unsigned char>&rgb;int off;
 void px(int x,int y,int r,int g,int b){if(x<0||x>=640||y<48||y>=720)return;size_t p=(y*1280+(x+off))*3;rgb[p]=r;rgb[p+1]=g;rgb[p+2]=b;}
 void box(int x,int y,int w,int h,int r,int g,int b){for(int j=y;j<y+h;j++)for(int i=x;i<x+w;i++)px(i,j,r,g,b);}
 void dot(int x,int y,int rad,int r,int g,int b){for(int i=-rad;i<=rad;i++)for(int j=-rad;j<=rad;j++)if(i*i+j*j<=rad*rad)px(x+i,y+j,r,g,b);}
 void line(int x,int y,int X,int Y,int r,int g,int b,int rad=1){int n=int(ceil(hypot(X-x,Y-y)));for(int i=0;i<=n;i++){double t=n?double(i)/n:0;dot(int(round(x+(X-x)*t)),int(round(y+(Y-y)*t)),rad,r,g,b);}}
 void digits(int x,int y,int val,int color){constexpr unsigned bit[]={0x7b6f,0x2492,0x73e7,0x73cf,0x5bc9,0x79cf,0x79ef,0x7249,0x7bef,0x7bcf};char buf[16];snprintf(buf,sizeof buf,"%d",val);int r=color>>16,g=(color>>8)&255,b=color&255;for(char*c=buf;*c;c++,x+=13)if(*c>='0'&&*c<='9'){unsigned a=bit[*c-'0'];for(int i=0;i<15;i++)if((a>>(14-i))&1)box(x+(i%3)*3,y+(i/3)*3,3,3,r,g,b);}}
};
int main(){assert(teef_human::load());auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});f->resolution(1);f->useLuminar=true;assert(f->enableHumanTexmat(true));
 std::vector<unsigned char> data(f->width*f->height*3);
 const char*cmd="ffmpeg -v error -y -f rawvideo -pix_fmt rgb24 -s 1280x720 -r 24 -i - -vf \"drawbox=x=0:y=0:w=iw:h=48:c=0x142029:t=fill,drawbox=x=638:y=48:w=4:h=672:c=0x16242b:t=fill,drawtext=text='0.9  /  PRIOR GAIT':fontsize=22:x=22:y=12:fontcolor=white,drawtext=text='0.10  /  BALANCE-REGULATED GAIT':fontsize=22:x=662:y=12:fontcolor=0x72e1bd,drawtext=text='FIXED CAMERA  /  UNLOADED':fontsize=16:x=22:y=60:fontcolor=white:enable='lt(t,6)',drawtext=text='TRACKED CAMERA  /  ILLUSTRATIVE 8 kg PARCEL':fontsize=15:x=22:y=60:fontcolor=white:enable='gte(t,6)',drawtext=text='SAME REQUESTED SPEED  /  1.25 m/s':fontsize=14:x=662:y=60:fontcolor=white,drawtext=text='ACTUAL ROOT SPEED (last 1.5 s)':fontsize=14:x=22:y=589:fontcolor=white,drawtext=text='ACTUAL ROOT SPEED (last 1.5 s)':fontsize=14:x=662:y=589:fontcolor=white,drawtext=text='0':fontsize=13:x=25:y=690:fontcolor=white,drawtext=text='0':fontsize=13:x=665:y=690:fontcolor=white,drawtext=text='cm/s':fontsize=13:x=588:y=612:fontcolor=white,drawtext=text='cm/s':fontsize=13:x=1228:y=612:fontcolor=white,drawtext=text='Dot = estimated whole-body COM  /  small ground dot = vertical-load centre':fontsize=12:x=22:y=705:fontcolor=0xbacdd0\" -an -c:v libx264 -pix_fmt yuv420p -preset fast -crf 21 -movflags +faststart RUGID-Balance-Walk-0.10.mp4";
 FILE*pipe=popen(cmd,"w");assert(pipe);unsigned frames=0;uint64_t samples=0,rays=0,blocked=0;double maxGrip=0;
 for(int scene=0;scene<2;scene++){unsigned who=scene?3:8;double payload=scene?8:0;ri::Floor ground=[](double,double){return 0.;};ri::GroundControl policy;policy.expected=ground;std::function<float(V)> field=[](V){return 0.f;};
  BalanceWalker old(who,who%2,ground,policy,field,payload,false),revised(who,who%2,ground,policy,field,payload,true);std::array<std::deque<double>,2> hist;
  for(int t=0;t<360;t++){
   double y=scene?std::clamp((t-240)*.009,0.,.8):0.;ri::P desire=t<60||t>=300?ri::P{}:ri::P{1.25*sin(y),0,1.25*cos(y)};
   old.step({desire},1./60.);revised.step({desire},1./60.);for(int k=0;k<2;k++){hist[k].push_back((k?revised:old).sample().state.velocity.flat());if(hist[k].size()>90)hist[k].pop_front();}
   if(t>0&&(t*24/60)==((t-1)*24/60))continue;
   for(int mode=0;mode<2;mode++){const BalanceWalker&w=mode?revised:old;auto p=w.pose();auto&bs=w.balancePhysical();auto&s=w.sample().state;
    f->tris.clear();for(auto&b:f->bins)b.clear();f->image.assign(f->width*f->height,pack({48,55,62}));f->depth.assign(f->image.size(),0);f->texmatShaded.fill(0);for(auto&b:f->humanSamples)b.fill(0);for(auto&b:f->humanLayerReads)b.fill(0);
    V focus=scene?p.root+Y*.91f:V{0,.90f,1.45f};f->eye=focus+(scene?V{2.85f,.28f,2.15f}:V{4.45f,.26f,.04f});f->forward=(focus-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=scene?875:830;f->cy=300;f->useLuminar=true;f->brixtonMode=false;f->useCharacterShadows=false;f->fogRamp=0;f->wet=0;f->t=12.f;f->regionalLights={{focus+V{2,3,1},7.f}};
    f->meshCollect=true;f->meshReceive=true;f->meshReceiverTex=Frame::DIESEL_FIRST;f->meshLight.begin();int ix=int(floorf(p.root.x*2)),iz=int(floorf(p.root.z*2));
    for(int z=iz-12;z<=iz+12;z++)for(int x=ix-8;x<=ix+8;x++){float X=x*.5f,Z=z*.5f;V col=((z+x)&1)?V{73,85,90}:V{88,99,103};f->face({X,0,Z},{X+.5f,0,Z},{X+.5f,0,Z+.5f},{X,0,Z+.5f},col,Frame::DIESEL_FIRST);}
    teef_human::draw(*f,p,who,true);assert(teef_human::groundAudit.valid);f->meshCollect=false;assert(f->meshLight.build());assert(f->meshLight.bake(p.root+V{1.7f,4.1f,1.0f},7.f,p.root.x-4.f,p.root.z-4.f,8.f,0.f,[](int tex,float u,float v){return !teef_human::surface(tex)||(teef_human::sample(tex,u,v)>>24)>=102;}));rays+=f->meshLight.stats.rays;blocked+=f->meshLight.stats.blocked;f->raster();for(auto&b:f->humanSamples)for(auto n:b)samples+=n;
    for(int y=0;y<720;y++)for(int x=0;x<640;x++){auto a=f->image[y*1280+x+320];size_t i=y*1280+x+640*mode;data[3*i]=a;data[3*i+1]=a>>8;data[3*i+2]=a>>16;}
    Overlay m{data,mode*640};
    V C=f->screen(bs.com),G=f->screen(bs.cop);m.dot(int(C.x)-320,int(C.y),4,mode?92:255,mode?225:182,mode?173:98);m.dot(int(G.x)-320,int(G.y),4,mode?92:255,mode?225:182,mode?173:98);maxGrip=std::max(maxGrip,bs.gripError);
    m.box(0,576,640,144,20,32,40);m.box(24,621,535,74,35,51,60);
    for(int grid=0;grid<3;grid++)m.line(24,622+grid*36,559,622+grid*36,54,70,76,0);
    int start=90-hist[mode].size(),n=0;double last=0;for(double v:hist[mode]){int x=24+(start+n)*535/89,y=694-int(clamp(float(v/1.35),0.f,1.f)*70);if(n){int X=24+(start+n-1)*535/89,Y=694-int(clamp(float(last/1.35),0.f,1.f)*70);m.line(X,Y,x,y,mode?92:255,mode?211:167,mode?171:94,1);}last=v;n++;}
    m.digits(571,632,int(round(s.velocity.flat()*100)),mode?0x72e1bd:0xffbe7a);
   }
   assert(fwrite(data.data(),1,data.size(),pipe)==data.size());frames++;
  }
  assert(!old.rejected&&!revised.rejected);printf("scene=%d actor=%u load=%.0f oldSteps=%llu revisedSteps=%llu rejected=0\n",scene,who,payload,(unsigned long long)old.sample().state.steps,(unsigned long long)revised.sample().state.steps);
 }
 assert(pclose(pipe)==0&&frames==288);printf("frames=%u samples=%llu floorShadowRays=%llu blocked=%llu maxGripTargetResidual=%.9g\n",frames,(unsigned long long)samples,(unsigned long long)rays,(unsigned long long)blocked,maxGrip);
}
