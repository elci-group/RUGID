#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-adapter.hpp"
#include "fixtures.hpp"
#include <cassert>
#include <cstdio>
#include <memory>
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
struct KneeOverlay{
 std::vector<unsigned char>&rgb;int off;
 void px(int x,int y,int r,int g,int b){if(x<0||x>=640||y<48||y>=680)return;size_t p=(y*1280+(x+off))*3;rgb[p]=r;rgb[p+1]=g;rgb[p+2]=b;}
 void dot(int x,int y,int rad,int r,int g,int b){for(int i=-rad;i<=rad;i++)for(int j=-rad;j<=rad;j++)if(i*i+j*j<=rad*rad)px(x+i,y+j,r,g,b);}
 void line(V a,V b,int r,int g,int c,int rad){double n=hypot(b.x-a.x,b.y-a.y);for(int i=0;i<=int(n);i++){double t=n>0?i/n:0;dot(int(round(a.x+(b.x-a.x)*t))-320,int(round(a.y+(b.y-a.y)*t)),rad,r,g,c);}}
};
int main(){assert(teef_human::load());auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});f->resolution(1);f->useLuminar=true;assert(f->enableHumanTexmat(true));
 std::vector<unsigned char> data(f->width*f->height*3);
 const char*cmd="ffmpeg -v error -y -f rawvideo -pix_fmt rgb24 -s 1280x720 -r 24 -i - -vf \"drawbox=x=0:y=0:w=iw:h=48:c=0x142029:t=fill,drawbox=x=638:y=48:w=4:h=672:c=0x16242b:t=fill,drawtext=text='0.6  /  UNCONSTRAINED KNEE':fontsize=22:x=22:y=12:fontcolor=white,drawtext=text='0.7  /  FORWARD HINGE':fontsize=22:x=662:y=12:fontcolor=0x72e1bd,drawtext=text='ORANGE = POSTERIOR KNEE':fontsize=17:x=22:y=h-35:fontcolor=0xffb27c,drawtext=text='TEAL = SIGNED FORWARD':fontsize=17:x=662:y=h-35:fontcolor=0x72e1bd,drawtext=text='ACTUAL NATIVE JOINT POINTS':fontsize=13:x=22:y=61:fontcolor=white,drawtext=text='SAME ANKLE TARGETS':fontsize=13:x=662:y=61:fontcolor=white\" -an -c:v libx264 -pix_fmt yuv420p -preset fast -crf 21 -movflags +faststart RUGID-Knee-Hinge-0.7.mp4";
 FILE*pipe=popen(cmd,"w");assert(pipe);unsigned frames=0,bad[2]{};uint64_t materialReads=0,rays=0,blocked=0;
 for(int scene=0;scene<2;scene++){unsigned who=scene?8:6;ri::Floor ground=[](double,double){return 0.;};ri::GroundControl policy;policy.expected=ground;std::function<float(V)> field=[](V){return 0.f;};GroundWalker walker(who,who%2,ground,policy,field,735.);
  for(int t=0;t<240;t++){
   double yaw=t<100?0:std::min(1.35,(t-100)*.018);ri::P desire=t<12||t>215?ri::P{}:ri::P{1.23*sin(yaw),0,1.23*cos(yaw)};auto&s=walker.step({desire},1./60.);
   if(t>0&&(t*36/60)==((t-1)*36/60))continue;
   for(int mode=0;mode<2;mode++){auto p=walker.pose();p.walkingHinge=mode!=0;f->tris.clear();for(auto&b:f->bins)b.clear();f->image.assign(f->width*f->height,pack({48,55,62}));f->depth.assign(f->image.size(),0);f->texmatShaded.fill(0);for(auto&b:f->humanSamples)b.fill(0);for(auto&b:f->humanLayerReads)b.fill(0);
    V focus=p.root+Y*.91f;f->eye=focus+(scene?V{2.65f,.22f,1.45f}:V{3.05f,.13f,.1f});f->forward=(focus-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=970;f->useLuminar=true;f->brixtonMode=false;f->useCharacterShadows=false;f->fogRamp=0;f->wet=0;f->t=12.f;f->regionalLights={{focus+V{2,3,1},7.f}};
    f->meshCollect=true;f->meshReceive=true;f->meshReceiverTex=Frame::DIESEL_FIRST;f->meshLight.begin();int ix=int(floorf(p.root.x*2)),iz=int(floorf(p.root.z*2));
    for(int z=iz-8;z<=iz+8;z++)for(int x=ix-8;x<=ix+8;x++){float X=x*.5f,Z=z*.5f;V col=((z+x)&1)?V{73,85,90}:V{88,99,103};f->face({X,0,Z},{X+.5f,0,Z},{X+.5f,0,Z+.5f},{X,0,Z+.5f},col,Frame::DIESEL_FIRST);}
    teef_human::draw(*f,p,who,true);assert(teef_human::groundAudit.valid);f->meshCollect=false;assert(f->meshLight.build());assert(f->meshLight.bake(p.root+V{1.7f,4.1f,1.0f},7.f,p.root.x-4.f,p.root.z-4.f,8.f,0.f,[](int tex,float u,float v){return !teef_human::surface(tex)||(teef_human::sample(tex,u,v)>>24)>=102;}));rays+=f->meshLight.stats.rays;blocked+=f->meshLight.stats.blocked;f->raster();for(auto&b:f->humanSamples)for(auto n:b)materialReads+=n;
    for(int y=0;y<720;y++)for(int x=0;x<640;x++){auto a=f->image[y*1280+x+320];size_t i=y*1280+x+640*mode;data[3*i]=a;data[3*i+1]=a>>8;data[3*i+2]=a>>16;}
    KneeOverlay m{data,640*mode};for(int k=0;k<2;k++){auto j=teef_human::kneeActual[k];V axis=(j.e-j.a).normal(),bend=(j.m-j.a)-axis*(j.m-j.a).dot(axis),fw=(p.forward-axis*p.forward.dot(axis)).normal();bool back=bend.dot(fw)<-.001f;bad[mode]+=back;
     auto a=f->screen(j.a),b=f->screen(j.m),c=f->screen(j.e);int red=back?255:mode?91:161,g=back?139:mode?226:174,blue=back?80:mode?179:180;
     m.line(a,b,red,g,blue,1);m.line(b,c,red,g,blue,1);m.dot(int(b.x)-320,int(b.y),5,red,g,blue);m.dot(int(c.x)-320,int(c.y),3,red,g,blue);}
   }
   assert(fwrite(data.data(),1,data.size(),pipe)==data.size());frames++;
  }
  assert(walker.rejected==0);printf("scene=%d actor=%u acceptedSteps=%llu\n",scene,who,(unsigned long long)walker.sample().state.steps);
 }
 assert(pclose(pipe)==0&&frames==288&&bad[0]>0&&bad[1]==0);printf("native frames=%u oldPosteriorVisible=%u newPosteriorVisible=%u humanSamples=%llu floorShadowRays=%llu blocked=%llu\n",frames,bad[0],bad[1],(unsigned long long)materialReads,(unsigned long long)rays,(unsigned long long)blocked);
}
