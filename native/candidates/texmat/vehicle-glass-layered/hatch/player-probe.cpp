#include <cassert>
#include "render.hpp"
#include "race.hpp"
#include "car2.hpp"
#include <chrono>
#include <memory>
double now(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
void ppm(Frame&f,const char*name){FILE*out=fopen(name,"wb");if(!out)exit(4);fprintf(out,"P6\n%d %d\n255\n",f.width,f.height);for(auto q:f.image){auto p=pix(q);unsigned char col[3]={(uint8_t)p.x,(uint8_t)p.y,(uint8_t)p.z};fwrite(col,1,3,out);}fclose(out);}
int main(int argc,char**argv){
 if(argc<5)return 1;
 CarModel m;if(!m.load(argv[1]))return 2;
 auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});f->resolution(1);f->useCharacterShadows=false;
 if(!f->loadMiniAtlas(argv[2]))return 3;f->haze={177,195,211};f->wet=0;f->fogRamp=.00025f;
 race::Course course;course.p={{0,0,0},{100,0,0},{200,0,0},{300,0,0},{300,0,100},{200,0,100},{100,0,100},{0,0,100}};
 for(size_t k=0;k<course.p.size();k++){course.s.push_back(course.length);course.length+=(course.p[(k+1)%course.p.size()]-course.p[k]).span();}
 struct Ground{double h;int role;bool valid;};auto flat=[](V){return Ground{0.,31,true};};
 race::Vehicle v;v.setup(course,0);assert(v.configureMiniManual(race::MiniManualSpec::meshSha256)&&v.initialise(flat));
 // Verify all actual source wheel vertices at rest against the authoritative
 // candidate hubs, then during real physical movement. No geometry alterations.
 race::Vehicle rest=v;for(int k=0;k<960;k++)assert(v.advance({0.,k<720?.55:0.,k>=720?.10:0.},course,flat));
 assert(v.ticks==960&&v.ice.ticks==960&&v.speed()>0);
 double minY[4]={1e9,1e9,1e9,1e9},maxRadius[4]{},err=0.;size_t checks=0;
 for(auto&t:m.f)if(t.group>=1&&t.group<=4){int i=t.group-1;V ar=rest.hub(i)+Y*float(rest.Y0+rest.state.q[3+i]+rest.wheelRadius());V br=v.hub(i)+Y*float(v.Y0+v.state.q[3+i]+v.wheelRadius());
   for(auto&p:t.v){V a=m.point(rest,t,p),b=m.point(v,t,p);minY[i]=std::min(minY[i],double(a.y-rest.state.q[3+i]));maxRadius[i]=std::max(maxRadius[i],double(hypot(a.x-ar.x,a.y-ar.y)));err=std::max(err,std::abs(double((a-ar).length()-(b-br).length())));checks++;}}
 for(int q=0;q<4;q++){assert(fabs(minY[q])<.0005&&fabs(maxRadius[q]-v.wheelRadius())<.001);printf("wheel=%d ground_gap=%.9f max_r=%.9f\n",q,minY[q],maxRadius[q]);}
 assert(checks==13560&&err<.0005);printf("ticks=%d speed=%.9f gear=%d rpm=%.9f actual_wheel_corners=%zu max_radial_delta=%.9f energy=%.9f\n",v.ticks,v.speed(),v.transmission.gear,v.ice.rpm(),checks,err,v.ice.lastResidual);
 auto look=v.pos()+Y*.77f;V eye[6]={v.pos()+V{5.4f,2.65f,4.1f},v.pos()+V{-5.4f,2.65f,-4.1f},v.pos()+V{0.f,1.9f,7.0f},v.pos()+V{4.6f,3.25f,5.8f},v.pos()+V{3.7f,1.18f,2.8f},v.pos()+V{3.35f,2.65f,1.75f}};
 int view=atoi(argv[3]);if(view<0||view>1)return 8;f->eye=eye[view];f->forward=(look-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=f->width*1.04f;
 auto render=[&](bool enabled){f->useLuminar=true;f->vehicleGlassEnabled=enabled;f->opaqueVehicleWindows=!enabled;f->tris.clear();for(auto&b:f->bins)b.clear();f->texmatShaded.fill(0);f->hatchGlassSamples.fill(0);f->miniAtlasSamples.fill(0);std::fill(f->depth.begin(),f->depth.end(),0.f);
  for(int y=0;y<f->height;y++){float q=clamp(float(y)/f->height);V col=lerp(V{211,222,232},V{141,160,178},q);std::fill(f->image.begin()+size_t(y)*f->width,f->image.begin()+size_t(y+1)*f->width,pack(col));}
  V p=v.pos();float z=-.012f;
  f->face(p+V{-60,z,-60},p+V{60,z,-60},p+V{60,z,60},p+V{-60,z,60},{128,138,147},Frame::DIESEL_FIRST+76-66,600,600,.03f);
  // Wheel contact shadow from footprint only; no poster or image overlay.
  f->face(p+V{-2.18f,.008f,-.98f},p+V{2.18f,.008f,-.98f},p+V{2.18f,.008f,.98f},p+V{-2.18f,.008f,.98f},{.65f,0,0},Frame::SHADOW);
  m.groundShadow(*f,v);m.draw(*f,v);f->raster();
 };
 render(false);auto off=f->image;auto offDepth=f->depth;ppm(*f,(std::string(argv[4])+"/player-old.ppm").c_str());
 render(true);auto mask=f->vehicleGlassMask;auto depth=f->depth;
 size_t changed=0,nonglass=0,ngDepth=0;for(size_t i=0;i<off.size();i++){if(mask[i])changed+=off[i]!=f->image[i];else{nonglass+=off[i]!=f->image[i];ngDepth+=offDepth[i]!=f->depth[i];}}
 auto on=f->image;uint64_t samples=f->texmatPixels(),glass=f->hatchGlassPixels();size_t wnd=0,lens=0;for(auto&t:f->tris){wnd+=Frame::layeredVehicleID(t.tex);lens+=t.tex==Frame::HATCH_LAMP_GLASS;}assert(wnd&&lens);
 ppm(*f,(std::string(argv[4])+"/player-new.ppm").c_str());
 auto hits=f->glassCount(f->vehicleGlassRaysHit),pixels=f->glassCount(f->vehicleGlassPixels),overflow=f->glassCount(f->vehicleGlassOverflow);
 render(true);assert(on==f->image&&depth==f->depth&&mask==f->vehicleGlassMask);render(false);assert(off==f->image&&offDepth==f->depth);
 printf("player_source_faces=%zu submitted=%zu native_window_faces=%zu untouched_lamp_lenses=%zu glass_texmat_samples=%llu glass_pixels=%llu changed=%zu unchanged_other_pixels=%zu unchanged_other_depth=%zu reflection_depth_hits=%llu overflow=%llu matched_repeat_exact=1 legacy_repeat_exact=1\n",m.f.size(),m.submitted,wnd,lens,(unsigned long long)glass,(unsigned long long)pixels,changed,nonglass,ngDepth,(unsigned long long)hits,(unsigned long long)overflow);
 assert(changed&&samples&&glass&&pixels&&nonglass==0&&ngDepth==0&&overflow==0);return 0;
}
