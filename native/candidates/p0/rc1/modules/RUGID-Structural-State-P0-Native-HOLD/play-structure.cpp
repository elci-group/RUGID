#include <chrono>
#include <cassert>
#include <unistd.h>
#include "scene.hpp"
#include "actors.hpp"
#include "overlay.hpp"
#include "workshop.hpp"
#include "east_ride.hpp"
#include "crew_district.hpp"
double now(){using namespace std::chrono; return duration<double>(steady_clock::now().time_since_epoch()).count();}
#include <atomic>
struct Sound{
 std::atomic<int> rpm{0},cop{0},bump{0},grit{0},cue{0};
 int score=0,state=FREE,samplesLeft=0,phrase=0;float earcon=0;
 float tone=0,rotor=0,siren=0,sweep=0,wind=0;
 uint32_t noise=123;
 void feed(Game &g){
    if(state!=g.mode){state=g.mode;cue=state;}
    if(score!=g.score){score=g.score;cue=3;}
    rpm=!g.fight.active&&!g.shop.active()&&!g.pause&&!g.map&&g.mode<CAUGHT?int(10*g.r.v.span()):0;
    cop=!g.pause&&!g.map&&g.mode==HOT?int(110/(1+.048f*max(0.f,g.gap))):0;
    bump=!g.shop.active()&&!g.pause&&!g.map&&g.mode<CAUGHT?int(g.r.brace*110):0;grit=int(g.r.slip*100);
 }
 void mix(int16_t *pcm,int frames){
    float v=rpm*.1f,c=cop*.01f,a=bump*.01f,b=grit*.01f;
    int event=cue.exchange(0);if(event){phrase=event;samplesLeft=event==HOT?12600:event==3?8500:28400;}
    for(int i=0;i<frames;i++){
       noise=noise*1664525+1013904223;float n=(noise>>9)/4194304.f-1;
       wind+=.086f*(n-wind);
       auto wave=[](float& phase,float hz){phase+=hz*(2*pi/48000);if(phase>2*pi)phase-=2*pi;return sinf(phase);};
       float w=wave(sweep,1.53f);
       float alarm=wave(siren,w>0?940:658);
       float motor=wave(tone,105+v*24),low=wave(rotor,52+v*1.9f);
       float mono=(wind*490+n*26+motor*54)*v+c*(alarm*1950+low*2350+900*sinf(3*rotor))+a*(11600*wind+4300*n)+b*v*63*n;
       if(samplesLeft>0){
         int step=samplesLeft/5400;
         float freq=phrase==HOT?(step>0?1090.f:1620.f):phrase==CAUGHT?(145+step*31.f):(988.f-step*86);
         mono+=wave(earcon,freq)*clamp(samplesLeft/5600.f)*clamp((samplesLeft%5400)/210.f)*(phrase==3?710.f:2390.f);
         --samplesLeft;
       }
       pcm[i*2]=int16_t(clamp(mono-390*c*alarm,-31990,31990));pcm[i*2+1]=int16_t(clamp(mono+390*c*alarm,-31990,31990));
    }
 }
} sound;
#include "replay.hpp"
struct Controller{
  Nav nav; Bike destination; int stage=0; float lastAdvance=0; int routeIndex=0; float endOfWait=-1; bool attemptedDismount=false;
  const int sites[8]={2,1,3,6,0,4,5,7};
  Controls next(Game&g,int j){
    if(j<garageFrames)return fitForRain(j);
    if(j<garageFrames+rideFrames)return getaway(j-garageFrames);
    Controls c;
    // Controller-only scenic tour, starting from the verified replay's terminal state.
    const auto& zone=zones[sites[routeIndex%8]];
    if((g.r.p-zone.p).span()<=9.f){routeIndex++;nav=Nav{};lastAdvance=g.time;}
    destination.p=g.w->safe(zones[sites[routeIndex%8]].p,1.0f);
    destination.v={};destination.yaw=g.r.yaw;
    c=nav.chase(*g.w,g.r,destination,0);
    // Smooth cap through bends and maintain the same actual simulation and contacts.
    float speed=g.r.v.span();
    const float target=10.f-3.f*fabsf(c.turn);
    if(speed>target+1.f){c.gas=0;c.brake=max(c.brake,.32f);}
    else if(speed>target){c.gas=min(c.gas,.16f);}
    else c.gas=min(c.gas,.72f);
    // Rotate view slightly during street ride without altering player/world state.
    c.pan=.12f*sinf(float(j)*.013f);
    return c;
  }
};
#include "structure-test.hpp"
#include "structure-gallery.hpp"
int main(int argc,char**argv){
  if(argc==2&&std::string(argv[1])=="--structure-gallery")return teef_structure_test::gallery();
  if(int structure=teef_structure_test::dispatch(argc,argv);structure>=0)return structure;
  int frames=argc>1?atoi(argv[1]):9000;bool test=argc>2&&std::string(argv[2])=="test";
  FILE* video=nullptr,*audio=nullptr;
  if(!test){video=fdopen(dup(1),"wb");if(!video)return 3;dup2(2,1);}
  if(!teef_human::load())return 42;
  Park w;w.load();Game g(w);
  Controller ctrl; Controls previous{};
  g.reset(0);
  char savePath[]="/tmp/teef-playthrough-rack-XXXXXX";int fd=mkstemp(savePath);if(fd>=0){close(fd);g.shop.path=savePath;}
  std::unique_ptr<Frame> f;
  FILE* csv=fopen("telemetry.csv","w");if(!csv)return 3;
  fprintf(csv,"controller_sample,sim_time,mode,score,x,y,z,speed_mps,run_m,zone,shop,route_index,turn,gas,brake,drawn\n");
  if(!test){f=std::make_unique<Frame>(w,true);f->resolution(4);f->useLuminar=true;f->useLuminarTransport=false;
    audio=popen("ffmpeg -v error -y -f s16le -ar 48000 -ac 2 -i - -c:a aac -b:a 192k engine.m4a","w");if(!audio)return 3;
    fprintf(stderr,"CAPTURE %dx%d Luminar=%d moving=%d native 120Hz physics, 24Hz raster, engine audio only\n",f->width,f->height,f->useLuminar,f->useLuminarMoving);}
  int submitted=0;
  for(int j=0;j<frames;j++){
    Controls c=ctrl.next(g,j);
    g.button(c,previous);previous=c;
    int drawnThisSample=0;
    for(int k=0;k<4;k++){
      g.tick(c);
      if(!test&&((j*4+k+1)%5==0)){
        f->draw(g);
        if(fwrite(f->image.data(),4,f->image.size(),video)!=f->image.size())return 4;
        submitted++; drawnThisSample++;
      }
    }
    if(!test){int16_t pcm[3200];sound.feed(g);sound.mix(pcm,1600);if(fwrite(pcm,2,3200,audio)!=3200)return 5;}
    if(j==garageFrames-1){if(g.shop.active()||g.r.tune.v[STYLE]!=2||g.r.tune.v[FRONT]!=2||g.r.tune.v[REAR]!=2){fprintf(stderr,"legacy workshop replay mismatch\n");return 11;}}
    if(j==garageFrames+90&&g.mode!=HOT){fprintf(stderr,"legacy pursuit entry mismatch\n");return 12;}
    if(j==garageFrames+rideFrames-1){fprintf(stderr,"Legacy terminal mode=%d score=%d run=%.2f time=%.2f\n",g.mode,g.score,g.run,g.elapsed);if(g.mode!=FREE||g.score!=1||g.cleared!=0)return 13;}
    bool draw=drawnThisSample!=0;
    fprintf(csv,"%d,%.6f,%d,%d,%.4f,%.4f,%.4f,%.4f,%.4f,%d,%d,%d,%.5f,%.5f,%.5f,%d\n",j,g.time,g.mode,g.score,g.r.p.x,g.r.p.y,g.r.p.z,g.r.v.span(),g.run,g.zone,g.shop.active(),ctrl.routeIndex,c.turn,c.gas,c.brake,draw);
    
    if(j%300==0){fflush(csv);fprintf(stderr,"sample %d zone=%d route=%d mode=%d x=%.1f z=%.1f mph=%.1f run=%.1f\n",j,g.zone,ctrl.routeIndex,g.mode,g.r.p.x,g.r.p.z,g.r.v.span()*2.23694,g.run);}
  }
  fclose(csv);if(fd>=0)remove(savePath);
  if(video&&fclose(video))return 4; if(audio&&pclose(audio))return 5; fprintf(stderr,"SUBMITTED %d native frames\n",submitted);
  fprintf(stderr,"complete %d controller samples, %.3f m, zone %d, score %d\n",frames,g.run,g.zone,g.score);
  return 0;
}
