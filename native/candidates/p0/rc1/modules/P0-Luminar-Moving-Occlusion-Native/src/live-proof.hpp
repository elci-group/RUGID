#pragma once
#include <fstream>
#include <iostream>
namespace live_proof {
inline uint64_t hash(const Frame&f){uint64_t h=1469598103934665603ull;for(U v:f.image)h=(h^v)*1099511628211ull;return h;}
inline void save(Frame&f,const char* path){
 std::string cmd=std::string("convert ppm:- -quality 91 '")+path+"'";
 FILE*out=popen(cmd.c_str(),"w");assert(out);fprintf(out,"P6\n%d %d\n255\n",f.width,f.height);
 std::vector<unsigned char> line(f.width*3);for(int y=0;y<f.height;++y){for(int x=0;x<f.width;++x){U v=f.image[size_t(y)*f.width+x];line[3*x]=v&255;line[3*x+1]=(v>>8)&255;line[3*x+2]=(v>>16)&255;}assert(fwrite(line.data(),1,line.size(),out)==line.size());}assert(pclose(out)==0);
}
inline int check(const char*folder){
 // Actual analytic contacts including crossing, tangential, parallel and disjoint.
 using namespace teef_luminar;
 assert(segmentDistance2({0,0,0},{2,0,0},{1,-1,0},{1,1,0})<1e-8f);
 assert(fabsf(segmentDistance2({0,0,0},{2,0,0},{0,1,0},{2,1,0})-1)<1e-6f);
 assert(fabsf(segmentDistance2({0,0,0},{2,0,0},{3,0,0},{4,0,0})-1)<1e-6f);
 LiveOccluders exact;exact.add(1,{1,-1,0},{1,1,0},.1f);unsigned checks=0;
 assert(exact.blocks({0,0,0},{2,0,0},0,checks));assert(!exact.blocks({0,0,0},{2,0,0},1,checks));assert(!exact.blocks({0,.1f,1},{2,.1f,1},0,checks));assert(checks==1);
 if(!teef_human::load())return 42;Park w;w.load();Game g(w);Frame f(w,true);f.resolution(1);f.useLuminar=true;f.useLuminarMoving=true;f.useLuminarTransport=false;f.useCharacterShadows=false;
 g.reset(0);g.time=2.f;g.ambient.size=0;g.marks.clear();g.mode=FREE;
 // Pinned staged actor placement on real packed E20 terrain; no asset substitution.
 // Select an open actual road or path from game spawns only, where static ray and
 // known projected moving beam hit exist. Explicit fixture, not player gameplay.
 bool found=false;V centre{},offset{};float yaw=0;
 for(int k=0;k<8&&!found;++k){g.reset(k);g.time=2.f;g.ambient.size=0;g.marks.clear();g.mode=FREE;
  for(int j=0;j<16&&!found;++j){float heading=j*pi/8;g.r.place(w,zones[k].p+dir(heading)*22.f,heading);if((g.r.p-zones[k].p).span()<14.f)continue;V d=g.r.facing();V p=w.ground(g.r.p+d*3.2f);V q=w.ground(p+d.side()*2.8f);
   V receiver=w.ground(g.r.p+d*7.0f)+Y*.15f;
   V source=posed(g.r,{0,.95f,.66f},0,g.time,false,false);
   V cam=w.ground(g.r.p+d*1.2f+d.side()*5.7f)+Y*3.4f;
   bool corridor=true;for(int k=1;k<8;k++)if(!w.clear(g.r.p+d*float(k),.30f))corridor=false;
   if(corridor&&w.clear(p,.35f)&&w.clear(q,.35f)&&w.clear(receiver,.2f)&&!shadow(w,receiver,source)&&!shadow(w,p+Y*.9f,cam)&&fabsf(p.y-g.r.p.y)<.15f&&fabsf(q.y-p.y)<.12f){
    centre=p;offset=q;yaw=g.r.yaw;found=true;
   }
  }
 }
 assert(found);g.r.yaw=yaw;f.surveyCam=true;f.surveyEye=w.ground(g.r.p+g.r.facing()*1.2f+g.r.facing().side()*5.7f)+Y*3.4f;f.surveyTarget=g.r.p+g.r.facing()*5.f+Y*.5f;g.marks={{centre,g.r.yaw+pi*.5f,-10.f,0.f}};
 std::cout<<"fixture rider="<<g.r.p.x<<","<<g.r.p.y<<","<<g.r.p.z<<" centre="<<centre.x<<","<<centre.y<<","<<centre.z<<" offset="<<offset.x<<","<<offset.y<<","<<offset.z<<" yaw="<<yaw<<"\n";
 std::vector<U> old;uint64_t baseline=0;
 for(int position=0;position<2;++position){
  g.marks[0].home=position?offset:centre;
  for(int mode=0;mode<3;++mode){
   f.useLuminarLiveOcclusion=mode!=0;f.draw(g);const auto h=hash(f);auto m=f.luminarMovingStats;size_t changed=0;int maxDiff=0;
   if(!mode){old=f.image;baseline=h;}else for(size_t k=0;k<f.image.size();++k){if(old[k]!=f.image[k])++changed;for(int c=0;c<24;c+=8)maxDiff=max(maxDiff,std::abs(int((old[k]>>c)&255)-int((f.image[k]>>c)&255)));}
   std::cout<<"position="<<position<<" mode="<<mode<<" moving_tests="<<m.tested<<" static_or_live_blocked="<<m.blocked<<" live_blocked="<<m.liveBlocked<<" capsule_tests="<<m.liveTests<<" visible="<<m.visible<<" actors="<<m.liveActors<<" overflow="<<m.liveOverflow<<" budgetExhausted="<<m.budgetExhausted<<" changed_pixels="<<changed<<" max_rgb_channel_delta="<<maxDiff<<" tris="<<f.tris.size()<<" frame_fnv="<<std::hex<<h<<std::dec<<"\n";
   if(mode==0)assert(m.liveBlocked==0);if(position==0&&mode)assert(m.liveBlocked>0&&changed>0&&h!=baseline);
   static uint64_t repeat=0;if(mode==1)repeat=h;if(mode==2)assert(repeat==h);
   if(mode<2){std::string path=std::string(folder)+"/native-"+std::to_string(position)+"-"+std::to_string(mode)+".jpg";save(f,path.c_str());}
  }
 }
 return 0;
}
}
