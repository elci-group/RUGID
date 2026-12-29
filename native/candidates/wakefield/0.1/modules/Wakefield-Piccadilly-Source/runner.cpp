#include "render-piccadilly.hpp"
#include "crowd.hpp"
#include <cassert>
#include <fstream>
#include "rain-sim.hpp"
#ifdef WITH_PEOPLE
#include "draw.hpp"
#endif
#ifdef WITH_CARS
#include "fleetdraw.hpp"
#endif
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
struct Vert{float x,y,z,u,v;};struct T{unsigned char role,r,g,b;Vert p[3];};static_assert(sizeof(T)==64);
int main(int argc,char**argv){
 int frames=argc>1?atoi(argv[1]):1;std::ifstream in("scene.tri",std::ios::binary);char h[8];uint32_t n;in.read(h,8);in.read((char*)&n,4);assert(!memcmp(h,"WLTRI01",7)&&n==90520);std::vector<T> ts(n);in.read((char*)ts.data(),sizeof(T)*n);assert(in.good());
 auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});bool uhd=getenv("UHD")!=nullptr;f->resolution(uhd?4:1);if(uhd)assert(f->width==3840&&f->height==2160&&frames==1);f->useLuminar=true;assert(f->texmatActive());
 #ifdef WITH_CARS
 std::unordered_map<unsigned,teef_lamps::State> signals;FleetDraw fleet;assert(fleet.load(getenv("MINI_TRI"),getenv("MINI_ATLAS"),"/tmp/teef-vehicle-lights-1307/mini.mask"));
 #endif
 piccadilly::City city;for(int i=0;i<791;i++)city.step();
 V eye={4.f,2.15f,33.f},look={0,9,-18};if(getenv("STATUE_VIEW")){eye={25.f,5.f,-7.f};look={12.f,5.3f,9.f};}f->eye=eye;f->forward=(look-eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=f->width*.73f;f->t=18;f->wet=0;f->fogRamp=0;f->routeDusk=false;
 auto pos=[](const Vert&v){return V{v.x,v.y,v.z};};
 RainSim rain,noActors;const double initial=rain.mass();float accum=0.f;FILE* movie=nullptr;if(frames>1)movie=popen("ffmpeg -nostdin -hide_banner -loglevel error -f rawvideo -pix_fmt rgb24 -s 1280x720 -r 12 -i - -an -c:v libx264 -threads 2 -preset veryfast -crf 21 -pix_fmt yuv420p -movflags +faststart -y Wakefield-Piccadilly.mp4","w");
 std::vector<unsigned char> pixels(f->width*f->height*3);size_t validated=0;
 for(int a=0;a<frames;a++){char cmd[220];sprintf(cmd,"convert ad%02d.jpg -depth 8 RGB:-",(a*2+(getenv("AD_OFFSET")?atoi(getenv("AD_OFFSET")):0))%48);if(getenv("LED_MASTER")){assert(frames==1);adW=5490;adH=2160;adPixels.resize(adW*adH*3);sprintf(cmd,"convert LED-master-5490x2160.png -depth 8 RGB:-");}FILE* ad=popen(cmd,"r");assert(fread(adPixels.data(),1,adPixels.size(),ad)==adPixels.size());assert(pclose(ad)==0);
 #ifdef WITH_CARS
 struct ACar{V at;float yaw;teef_lamps::Input ctl;teef_lamps::State st;uint32_t id;float speed;};std::vector<ACar> carsToDraw;
 float sx=0,sz=0;for(auto&t:fleet.triangles)for(auto p:t.p){sx=fmaxf(sx,fabs(p.x));sz=fmaxf(sz,fabs(p.z));}
 struct Foot{V c,a,b;};std::vector<Foot> occupied;unsigned rejects=0;int nc=0;for(auto&car:city.cars){auto p=city.carPos(car);V ground={p.x+7037.75f,.08f,p.z-5456.5f}; if(ground.z < -14||ground.z>24||hypotf(ground.x-12,ground.z-9)<7.95||fabs(ground.x)>34||!f->visible(ground+Y,2.6f,110))continue;
 auto next=car;next.s+=.3f;auto q=city.carPos(next);float yaw=atan2f(q.z-p.z,q.x-p.x);Foot ff={ground,{cosf(yaw),0,sinf(yaw)},{-sinf(yaw),0,cosf(yaw)}};bool coll=false;for(auto&other:occupied){bool apart=false;for(V ax:{ff.a,ff.b,other.a,other.b}){float rad=sx*(fabs(ax.dot(ff.a))+fabs(ax.dot(other.a)))+sz*(fabs(ax.dot(ff.b))+fabs(ax.dot(other.b)))+.32f;if(fabs((ff.c-other.c).dot(ax))>=rad){apart=true;break;}}if(!apart){coll=true;break;}}if(coll){rejects++;continue;}occupied.push_back(ff);
 teef_lamps::Input ctl;ctl.serviceBrake=car.brake?1.f:0.f;
 auto turn=car;turn.s+=8.f;auto future=city.carPos(turn);float fyaw=atan2f(future.z-p.z,future.x-p.x);float turnintent=remainderf(fyaw-yaw,6.2831853f);ctl.signal=turnintent>.14f?teef_lamps::Right:turnintent<-.14f?teef_lamps::Left:teef_lamps::None;
 auto&st=signals[car.id];st.tick(ctl,city.tick*24);carsToDraw.push_back({ground,yaw,ctl,st,car.id,car.v});nc++;}
 #endif
 // Different camera positions each frame, same pose in the matched dry/wet pair.
 V cam{4.f-.015f*a,2.15f+0.001f*a,33.f-.035f*a};f->eye=cam;f->forward=(look-cam).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();
 rain.bodies.clear();
 #ifdef WITH_CARS
 for(auto&v:carsToDraw){V dir{cosf(v.yaw),0,sinf(v.yaw)},side=dir.side();unsigned k=0;for(float dx : {-1.24f,1.24f})for(float dz : {-.71f,.71f})rain.bodies.push_back({v.id*8u+ ++k,v.at+dir*dx+side*dz,dir*v.speed,.48f,.008f,7.f});}
 #endif
 for(auto&p:city.people){auto q=city.pos(p,p.phase);V loc{q.x+7037.75f,0,q.z-5456.50f};
 if(fabsf(loc.x)>24||loc.z< -14||loc.z>28||hypotf(loc.x-12,loc.z-9)<6||!f->visible(loc+Y,1.0f,110))continue;
 auto t=city.pos(p,p.phase+.05f);V v=V{t.x-q.x,0,t.z-q.z}.normal()*(p.waiting?0:p.pace);
 if(rain.bodies.size()<120)rain.bodies.push_back({p.id,loc,v,.34f,.0015f,2.f});}
 for(int k=0;k<(a==0?120:10);k++){rain.step(1.0/120);if(a==0)noActors.step(1.0/120);}
 rain.updateVisual();if(a==0){double maxDelta=0,maxV=0,squared=0,imp=0;int cells=0;for(int z=0;z<WakeVisual::nz;z++)for(int x=0;x<WakeVisual::nx;x++){auto a=rain.grid.at(x,z), b=noActors.grid.at(x,z);double diff=fabs(a.h-b.h);maxDelta=std::max(maxDelta,diff);squared+=diff*diff;cells+=diff>1e-5;double v=a.h>1e-6?hypot(a.mx,a.mz)/a.h:0;maxV=std::max(maxV,v);}for(auto&r:rain.grid.reactions)imp+=hypot(r.waterImpulseX,r.waterImpulseZ);
 fprintf(stderr,"paired_no_actor_same_rain_changed_cells=%d max_depth_delta_mm=%.8f depth_L2=%.8f max_water_velocity_mps=%.6f reaction_impulse_abs_ns=%.8f ",cells,maxDelta*1000,sqrt(squared),maxV,imp);assert(cells>10&&imp>0&&maxDelta>1e-5); }
 assert(fabs(rain.mass()-initial-rain.rainVolume)<.001);
 float maximum=0,wetArea=0;for(auto&q:wakeVisual.samples){maximum=std::max(maximum,q.h);wetArea+=q.h>.001f?WakeVisual::dx*WakeVisual::dx:0;}
 fprintf(stderr,"solver_ticks=%d rain_m3=%0.8f water_m3=%0.8f mass_residual=%0.8f bodies=%zu wet_area_m2=%.2f max_mm=%.3f state_bytes=%zu ",rain.simTicks,rain.rainVolume,rain.mass(),rain.mass()-initial-rain.rainVolume,rain.bodies.size(),wetArea,maximum*1000,rain.grid.ownedBytes());
 f->brixtonField=brixton::Field{};auto&field=f->brixtonField;field.step=3.f;
 for(int j=0;j<8;j++)for(int k=0;k<2;k++){int x0=j*112,y0=k*176;V col{};for(int y=y0;y<y0+176;y+=4)for(int x=x0;x<x0+112;x+=4){int p=3*(adW*(y*adH/352)+(x*adW/896));col=col+V{powf(adPixels[p]/255.f,2.2f),powf(adPixels[p+1]/255.f,2.2f),powf(adPixels[p+2]/255.f,2.2f)};}col=col*(1.f/(28*44));static const V posBank[]={{-19.00480369f,19.70000000f,-23.73118173f},{-19.00480369f,10.92000000f,-23.73118173f},{-13.53118001f,19.70000000f,-22.65975743f},{-13.53118001f,10.92000000f,-22.65975743f},{-8.05755633f,19.70000000f,-21.58833313f},{-8.05755633f,10.92000000f,-21.58833313f},{-2.58393264f,19.70000000f,-20.51690883f},{-2.58393264f,10.92000000f,-20.51690883f},{2.96368604f,19.70000000f,-19.75583117f},{2.96368604f,10.92000000f,-19.75583117f},{8.56580051f,19.70000000f,-19.92455488f},{8.56580051f,10.92000000f,-19.92455488f},{14.05944993f,19.70000000f,-21.03449643f},{14.05944993f,10.92000000f,-21.03449643f},{19.28764393f,19.70000000f,-23.05393737f},{19.28764393f,10.92000000f,-23.05393737f}};static const V normBank[]={{-0.19209759f,0.00000000f,0.98137583f},{-0.19209759f,0.00000000f,0.98137583f},{-0.19209759f,0.00000000f,0.98137583f},{-0.19209759f,0.00000000f,0.98137583f},{-0.19209759f,0.00000000f,0.98137583f},{-0.19209759f,0.00000000f,0.98137583f},{-0.19209759f,0.00000000f,0.98137583f},{-0.19209759f,0.00000000f,0.98137583f},{-0.05448843f,0.00000000f,0.99851440f},{-0.05448843f,0.00000000f,0.99851440f},{0.11448140f,0.00000000f,0.99342539f},{0.11448140f,0.00000000f,0.99342539f},{0.28017972f,0.00000000f,0.95994756f},{0.28017972f,0.00000000f,0.95994756f},{0.43787143f,0.00000000f,0.89903760f},{0.43787143f,0.00000000f,0.89903760f}};field.lamps.push_back({posBank[j*2+k],col,39,64,false,normBank[j*2+k],1});}
 for(auto&tr:ts)if(tr.role!=77)field.add(pos(tr.p[0]),pos(tr.p[1]),pos(tr.p[2]));std::vector<unsigned> prevAmb,prevOff,prevScreen;
 for(int mode : (a==0?std::vector<int>{3,4}:std::vector<int>{4})){
 if(mode==3||(mode==4&&a>0)){
 #ifdef WITH_CARS
 for(auto&v:carsToDraw)for(auto l:fleet.head){auto p=FleetDraw::world(l,v.at,v.yaw);field.lamps.push_back({p,{1.f,.88f,.73f},29.f,34.f,false,{cosf(v.yaw),0,sinf(v.yaw)},2});}
 #endif
 }
 if(mode==3||(mode==4&&a>0)){field.step=2.f;field.cells.clear();field.nodes.clear();field.rays=field.blocked=field.lit=0;field.bake();assert(field.rays>1000&&field.blocked);}
 f->useLuminar=mode!=0;f->brixtonMode=mode!=0;f->brixtonTransport=true;wakeVisual.active=mode==4;wakeVisual.wetPixels.fill(0);wakeVisual.LEDreflection.fill(0);f->brixtonLit.fill(0);f->texmatShaded.fill(0);f->tris.clear();for(auto&b:f->bins)b.clear();for(auto&arr:f->wheelSamples)arr.fill(0);
 f->image.resize(f->width*f->height);for(int y=0;y<f->height;y++){float s=float(y)/f->height;std::fill(f->image.begin()+y*f->width,f->image.begin()+(y+1)*f->width,pack(V{19+43*s,26+31*s,52+28*s}));}f->depth.assign(f->image.size(),0);
 for(auto&tr:ts){V tint={float(tr.r),float(tr.g),float(tr.b)};auto q=[&](int j){auto&v=tr.p[j];return Point{f->camera(pos(v)),v.u,v.v,tint};};f->tri(q(0),q(1),q(2),tr.role==77?129:Frame::DIESEL_FIRST+tr.role-66,.03f);}
 // Optional scene participants: live actor/cars use same colour and depth buffers.
 #ifdef WITH_PEOPLE
 int nh=piccadilly::drawActors(*f,city,{0,0,0},96,true);fprintf(stderr,"human_sources=%d ",nh);
 #endif
 #ifdef WITH_CARS
 for(auto&v:carsToDraw)fleet.draw(*f,v.at,v.yaw,v.ctl,v.st,city.tick*24);fprintf(stderr,"mini_source_instances=%d mesh_footprint_rejected=%u ",nc,rejects);
 #endif
 unsigned drops=mode==4?rain.drawRain(*f):0;f->raster();if(mode==3)prevScreen=f->image;if(mode==0)prevOff=f->image;if(mode==2)prevAmb=f->image;if(mode==1)prevScreen=f->image;
 size_t d=0,d0=0,visible=0,head=0;for(size_t j=0;j<f->image.size();j++){auto C=f->image[j];visible+=f->depth[j]>0;if(a==0&&mode==4)head+=C!=prevScreen[j];if(a==0&&mode==1){d+=C!=prevAmb[j];d0+=C!=prevOff[j];}for(int k=0;k<3;k++)pixels[j*3+k]=(C>>(8*k))&255;}
 fprintf(stderr,"matching_dry_wet_changed=%zu wet_shaded_samples=%llu reflected_board_samples=%llu rain_streak_submissions=%u ",head,(unsigned long long)wakeVisual.count(wakeVisual.wetPixels),(unsigned long long)wakeVisual.count(wakeVisual.LEDreflection),drops);fprintf(stderr,"frame=%d mode=%d field_rays=%llu occluded=%llu native_optical_samples=%llu texmat_samples=%llu submitted=%zu visible_geometry_pixels=%zu direct_only=%zu on_off=%zu\n",a,mode,(unsigned long long)field.rays,(unsigned long long)field.blocked,(unsigned long long)f->brixtonLitPixels(),(unsigned long long)f->texmatPixels(),f->tris.size(),visible,d,d0);
 if((a==0||a==frames-1)&&(!uhd||mode==3)){sprintf(cmd,"convert -size %dx%d -depth 8 RGB:- -quality 92 %sframe%02d-%d.jpg",f->width,f->height,getenv("STATUE_VIEW")?"statue-":uhd?"UHD-":getenv("AD_OFFSET")?"phase-":"",a,mode);auto out=popen(cmd,"w");fwrite(pixels.data(),1,pixels.size(),out);assert(pclose(out)==0);}
 if(mode==4){assert(wakeVisual.count(wakeVisual.wetPixels)>100&&drops>50);if(a==0)assert(head>1000);if(movie)assert(fwrite(pixels.data(),1,pixels.size(),movie)==pixels.size());}}
 accum+=1.f/12.f;while(accum>=.1f){city.step();accum-=.1f;}
 }if(movie)assert(pclose(movie)==0);
}
