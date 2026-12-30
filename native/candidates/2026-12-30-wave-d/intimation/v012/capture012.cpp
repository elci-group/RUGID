#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-sensory.hpp"
#include "work-task.hpp"
#include <cstdio>
#include <cassert>
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
struct View {
 std::unique_ptr<Park> pk=std::make_unique<Park>();std::unique_ptr<Frame> f=std::make_unique<Frame>(*pk,Frame::DistrictProbeTag{});
 uint64_t samples=0,shadow=0,hits=0;bool lite=false;
 View(){f->resolution(1);f->useLuminar=true;assert(f->enableHumanTexmat(true));}
 void paint(const teef_char::BodyPose&p,unsigned who,const work011::Station&st,int camera){
  f->tris.clear();for(auto&b:f->bins)b.clear();f->image.assign(f->width*f->height,pack({55,65,72}));f->depth.assign(f->image.size(),0);f->texmatShaded.fill(0);for(auto&b:f->humanSamples)b.fill(0);for(auto&b:f->humanLayerReads)b.fill(0);
  V focus=p.root+V{0,.91f,.11f};f->eye=focus+V{2.21f,.42f,2.48f};if(camera){focus=p.root+V{0,1.15f,.14f};f->eye=focus+V{-1.54f,.38f,1.33f};}
  f->forward=(focus-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=camera?960:1050;f->cy=camera?371:361;
  f->brixtonMode=false;f->useCharacterShadows=false;f->fogRamp=0;f->wet=0;f->t=12.f;f->regionalLights={{focus+V{2,3,1},7.f}};
  f->meshCollect=true;f->meshReceive=true;f->meshReceiverTex=Frame::DIESEL_FIRST;f->meshLight.begin();
  for(int z=-9;z<=7;z++)for(int x=-5;x<=6;x++){float X=x*.55f,Z=z*.55f;V col=((z+x)&1)?V{78,88,88}:V{84,94,94};f->face({X,0,Z},{X+.55f,0,Z},{X+.55f,0,Z+.55f},{X,0,Z+.55f},col,Frame::DIESEL_FIRST);}
  // Supported scene object: table corners, four legs and apron. The tabletop top plane
  // is exactly the immutable parcel contact elevation, with no camera-dependent offset.
  V c=(st.start+st.dest)*.5f-Y*(st.half.y+.022f);float halfH=(c.y-.022f)/2;float halfDepth=.155f;
  f->box(c,st.right*.47f,Y*.022f,st.forward*halfDepth,{117,100,78});
  for(float x:{-.405f,.405f})for(float z:{-.10f,.10f})f->box(c+st.right*x+st.forward*z-Y*(halfH+.022f),st.right*.019f,Y*halfH,st.forward*.019f,{72,81,83});
  f->box(c-Y*.053f,st.right*.425f,Y*.025f,st.forward*.10f,{68,76,80});
  teef_human::draw(*f,p,who,true);assert(teef_human::groundAudit.valid);f->meshCollect=false;
  assert(f->meshLight.build());assert(f->meshLight.bake(p.root+V{1.6f,4.1f,1.5f},7.f,p.root.x-3,p.root.z-3,6.f,0.f,[](int tex,float u,float v){return !teef_human::surface(tex)||(teef_human::sample(tex,u,v)>>24)>=102;}));shadow+=f->meshLight.stats.rays;hits+=f->meshLight.stats.blocked;
  f->raster();for(auto&b:f->humanSamples)for(auto n:b)samples+=n;
 }
};
int main(int argc,char**argv){using namespace work011;assert(teef_human::load());View v;std::vector<unsigned char>rgb(1280*720*3);
 bool smoke=argc>1;FILE*pipe=nullptr;if(!smoke){pipe=popen("ffmpeg -v error -y -f rawvideo -pix_fmt rgb24 -s 1280x720 -r 24 -i - -vf \"drawbox=x=0:y=0:w=iw:h=49:c=0x18292c:t=fill,drawtext=text='RUGID  /  WORK MOTION 0.12':fontsize=23:x=27:y=11:fontcolor=white,drawtext=text='NATIVE SOURCE RIG   /   FIXED CAMERA   /   REAL TIME':fontsize=14:x=820:y=16:fontcolor=0xabddcf,drawtext=text='01   Reach and secure':fontsize=19:x=28:y=665:fontcolor=white:box=1:boxcolor=0x223338@0.95:boxborderw=8:enable='lt(t,2.3)',drawtext=text='02   Lift and hold':fontsize=19:x=28:y=665:fontcolor=white:box=1:boxcolor=0x223338@0.95:boxborderw=8:enable='between(t,2.3,3.49)',drawtext=text='03   Transfer and set down':fontsize=19:x=28:y=665:fontcolor=white:box=1:boxcolor=0x223338@0.95:boxborderw=8:enable='between(t,3.5,5.32)',drawtext=text='04   Release and withdraw':fontsize=19:x=28:y=665:fontcolor=white:box=1:boxcolor=0x223338@0.95:boxborderw=8:enable='between(t,5.33,7.99)',drawtext=text='05   Reverse angle  /  second source rig':fontsize=19:x=28:y=665:fontcolor=white:box=1:boxcolor=0x223338@0.95:boxborderw=8:enable='gte(t,8)' \" -an -c:v libx264 -pix_fmt yuv420p -threads 2 -preset fast -crf 21 -movflags +faststart RUGID-Work-Motion-0.12.mp4","w");assert(pipe);}
 int written=0;
 for(int camera=0;camera<2;camera++){int who=camera?3:8;ri::Floor ff=[](double,double){return 0.;};std::function<float(V)> field=[](V){return 0.f;};ri::GroundControl gp;gp.expected=ff;BalanceWalker w(who,who%2,ff,gp,field);for(int i=0;i<30;i++)w.step({},1./60.);auto base=w.pose();Task task(who,fixture(base,who,camera),base);
 for(int t=0;t<480;t++){w.step({},1./60.);assert(task.step(t==30?Event::Take:t==210?Event::Place:Event::Tick,1./60.,w.pose()));if(smoke){if(t!=0&&t!=71&&t!=144&&t!=225&&t!=282&&t!=392)continue;}else if(t&&t*24/60==(t-1)*24/60)continue;
  v.paint(task.pose(),who,task.station(),camera);for(size_t i=0;i<v.f->image.size();i++){auto px=v.f->image[i];rgb[3*i]=px;rgb[3*i+1]=px>>8;rgb[3*i+2]=px>>16;}
  if(smoke){char cmd[220];snprintf(cmd,sizeof(cmd),"ffmpeg -v error -y -f rawvideo -s 1280x720 -pix_fmt rgb24 -i - -frames:v 1 -threads 1 -q:v 3 stage-%d-%03d.jpg",camera,t);
   FILE*f=popen(cmd,"w");assert(f&&fwrite(rgb.data(),1,rgb.size(),f)==rgb.size()&&pclose(f)==0);}
  else assert(fwrite(rgb.data(),1,rgb.size(),pipe)==rgb.size());written++;
 }
 assert(task.state().stage==Stage::Done&&!w.rejected&&!task.rejected);}
 if(pipe)assert(pclose(pipe)==0&&written==384);
 printf("frames=%d TEEF_TEXMAT samples=%llu Luminar floor rays=%llu occluded=%llu\n",written,(unsigned long long)v.samples,(unsigned long long)v.shadow,(unsigned long long)v.hits);
}
