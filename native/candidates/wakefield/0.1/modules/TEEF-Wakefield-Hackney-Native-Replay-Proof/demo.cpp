#include "render-wake.hpp"
#include "east_terrain.hpp"
#include "building_detail.hpp"
#include "regional-road-light.hpp"
#include "bike_transition.hpp"
#include "human-render.hpp"
#include <fstream>
#include <cassert>
#include <chrono>
#include <numeric>
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
double now(){using namespace std::chrono;return duration<double>(steady_clock::now().time_since_epoch()).count();}
struct Vertex{float x,y,z,u,v;};struct Triangle{unsigned char role,r,g,b;Vertex pts[3];};static_assert(sizeof(Triangle)==64);
struct RV{V p;int group;};struct RF{uint16_t a,b,c,m;};
struct Road {
 std::vector<Triangle> asphalt;
 bool sample(float x,float z,float&y)const{
   for(auto&t:asphalt){auto a=t.pts[0],b=t.pts[1],c=t.pts[2];
    if(x<min(a.x,min(b.x,c.x))-.0001||x>max(a.x,max(b.x,c.x))+.0001||z<min(a.z,min(b.z,c.z))-.0001||z>max(a.z,max(b.z,c.z))+.0001)continue;
    float d=(b.z-c.z)*(a.x-c.x)+(c.x-b.x)*(a.z-c.z);if(fabsf(d)<1e-7f)continue;
    float u=((b.z-c.z)*(x-c.x)+(c.x-b.x)*(z-c.z))/d,v=((c.z-a.z)*(x-c.x)+(a.x-c.x)*(z-c.z))/d;
    if(min(u,min(v,1-u-v))>=-.0001f){y=u*a.y+v*b.y+(1-u-v)*c.y;return true;}
   }return false;
 }
 float floor(V p)const{float y;assert(sample(p.x,p.z,y));return y;}
};
static V origin{-1618.75f,13.f,1232.5f};
static void bikeDraw(Frame& f,const Bike& b,const Park& w,const std::vector<RV>&verts,const std::vector<RF>&faces) {
 std::vector<V> tv(verts.size()),norm(verts.size());for(size_t i=0;i<verts.size();++i)tv[i]=origin+posed(b,verts[i].p,verts[i].group,b.clock,false,true);
 for(auto x:faces){V v=cross(tv[x.b]-tv[x.a],tv[x.c]-tv[x.a]);for(auto j:{x.a,x.b,x.c})norm[j]=norm[j]+v;}
 const V palette[]={{24,25,26},{29,31,37},{89,99,115},{164,170,177},{124,154,166},{185,210,220},{213,218,223},{62,69,75},{53,61,78},{36,39,48},{28,44,64},{42,47,55},{250,18,10},{229,237,239}};
 for(auto x:faces){assert(x.m<14);auto point=[&](unsigned i){
   V n=norm[i].normal(),look=(f.eye-tv[i]).normal();if(n.dot(look)<0)n=n*-1.f;
   float lit=clamp(n.dot(V{-.43f,.84f,.32f}));
   V tint=palette[x.m]*(.64f+.31f*lit)+V{16,20,26}*(1-clamp(n.dot(look)));
   if(x.m==12)tint={249,30,13};
   V q=verts[i].p;return Point{f.camera(tv[i]),q.x*1.82f+q.z*.84f,q.y*1.8f,tint};
 }; unsigned role=x.m==0?68:x.m==3||x.m==6?75:x.m==12?76:75;
 f.tri(point(x.a),point(x.b),point(x.c),Frame::DIESEL_FIRST+role-66,.03f);}
 const auto q=teef_bike_transition::ridingPose(w,b);teef_char::BodyPose p{};
 p.root=q.root+origin;p.pelvis=q.pelvis+origin;p.chest=q.chest+origin;p.neck=q.neck+origin;p.right=q.right;p.up=q.up;p.forward=q.forward;p.exposure=.9f;p.handClose=.70f;p.ridingHands=true;p.gripAxis=q.gripAxis;p.gripForward=q.gripForward;p.gripUp=q.gripUp;p.gripRadius=q.gripRadius;p.gripHalfSpan=q.gripHalfSpan;
 for(int i=0;i<2;i++){p.grip[i]=q.grip[i]+origin;p.gripWeight[i]=q.contact[i];p.planted[i]=q.planted[i];for(int j=0;j<3;j++){p.arms[i][j]=q.arms[i][j]+origin;p.legs[i][j]=q.legs[i][j]+origin;}}
 teef_human::draw(f,p,0,true);
}
struct RainDrop{float x,y,z;};
struct Rain{
 std::vector<RainDrop> drops;uint32_t rng=1439; uint64_t hits=0; double m3=0;
 float u(){rng=1664525*rng+1013904223;return (rng>>8)*(1.f/16777216.f);}
 void respawn(RainDrop&d,bool init){d.x=-43.f+u()*26.f;d.z=-1.5f+u()*8.f;d.y=4.5f+(init?u()*-4.f:u()*2.f);}
 Rain(){drops.resize(640);for(auto&d:drops)respawn(d,true);}
 void advance(double delta,const Road&road,rugid::wakefield::Grid&g,rugid::wakefield::Grid&ref) {
   constexpr double rainfall=0.060/3600.; // 60 mm/h, each drop is an illustrative rainfall parcel
   constexpr double parcel= rainfall*(26*8)*5.5/(640*7.1);
   for(auto&d:drops){d.x+=.55f*delta;d.z+=.18f*delta;d.y-=7.1f*delta; float floor=0; bool onRoad=road.sample(d.x,d.z,floor);
     if(d.y<floor){if(onRoad&&d.x>=g.originX+.28&&d.x<g.originX+g.nx*g.dx-.28&&d.z>=g.originZ+.28&&d.z<g.originZ+g.nz*g.dx-.28){
       assert(g.addRain(d.x,d.z,parcel,.27)&&ref.addRain(d.x,d.z,parcel,.27));m3+=parcel;hits++;
     }respawn(d,false);}
   }
 }
 void draw(Frame&f)const{for(auto&d:drops){V p=origin+V{d.x,d.y,d.z};if(!f.visible(p,.22f,35.f))continue;
   float depth=(p-f.eye).dot(f.forward);if(depth<.3f)continue;
   V q=p+V{-.010f,.17f,-.003f};float r=clamp(depth/f.focus*.68f,.002f,.012f);
   f.pole(p,q,r,{112,130,143});}}
};
static void nativeStep(Bike&b,const Road&road,const rugid::wakefield::Grid*wet){
  Bike prior=b;float speed=b.v.span(),longV=b.v.dot(b.facing());Dynamics dyn=b.tune.dynamics(0,speed);
  float gas=clamp((2.6f-speed)*.60f+.065f,0.f,.35f),brake=clamp((speed-2.8f)*.35f,0.f,.25f);
  float turn=clamp((1.50f-b.p.z)*.30f-b.yaw*.65f,-.18f,.18f);b.yaw=wrap(b.yaw+bike_input(&b,&dyn,dt,false,turn,b.tune.squeeze(gas),speed,0,b.grounded,longV<-.3f));V f=b.facing();
  float g=road.floor(b.p),a=road.floor(b.p+f*(dyn.wheelbase*.5f)),z=road.floor(b.p-f*(dyn.wheelbase*.5f));
  // Wheel water reaction is additional conserved momentum exchange below; do not invent second wet-carrier drag.
  b.corner.update(0,b.steer,longV,b.grounded,dt);solve_balanced(&b,dt,false,f,b.steer,b.driveIn,brake,0,0,g,a,z,1.f,.016f,&dyn,b.corner.efficiency);
  b.grounded=b.p.y-road.floor(b.p)<dyn.travel*.59f;b.clock+=dt;b.crouch+=dt*7.6f*(clamp(.16f+speed*.019f-brake*.41f)-b.crouch);b.tilt+=dt*9*(clamp((a-z)/dyn.wheelbase,-.38f,.38f)-b.tilt);b.updateWheelRoll(prior);
}
int main(int argc,char**argv){
 assert(argc==2);int mode=atoi(argv[1]);bool capture=mode==0, dry=mode==1, ctrl=mode==2, matched=mode==3;
 std::ifstream in("junction.tri",std::ios::binary);char magic[8];uint32_t n;in.read(magic,8);assert(!memcmp(magic,"WLTRI01\0",8));in.read((char*)&n,4);assert(n==51069);
 std::vector<Triangle> t(n);in.read((char*)t.data(),sizeof(Triangle)*n);assert(in.good()&&in.peek()==EOF);Road road;for(auto&x:t)if(x.role==67)road.asphalt.push_back(x);assert(road.asphalt.size()==258);
 auto p=std::make_unique<Park>();p->wakeDemoFloor=[&](V q){return road.floor(q);};
 auto f=std::make_unique<Frame>(*p,Frame::DistrictProbeTag{});f->resolution(0);
 {std::ifstream photo("graffiti-rgb.bin",std::ios::binary);f->graffPhoto.resize(512u*256u*3u);photo.read(reinterpret_cast<char*>(f->graffPhoto.data()),f->graffPhoto.size());assert(photo.good()&&photo.peek()==EOF);}
 f->useLuminar=true;assert(f->texmatActive()&&teef_human::load());for(unsigned i=66;i<78;i++)for(unsigned m=0;m<7;m++)assert(f->texmatBank.tile(i,m));
 std::ifstream bike("bike-only.dat",std::ios::binary);uint32_t nv,nf;bike.read((char*)&nv,4);bike.read((char*)&nf,4);assert(nv==4882&&nf==8403);std::vector<RV>bv(nv);std::vector<RF>bf(nf);bike.read((char*)bv.data(),nv*sizeof(RV));bike.read((char*)bf.data(),nf*sizeof(RF));assert(bike.good()&&bike.peek()==EOF);
 f->eye=origin+V{-44.06f,1.782f,1.471f};f->forward=V{1,0,0};f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=f->width*.61f;f->t=18;f->wet=0;f->fogRamp=0;
 teef_east::Atlas atlas;atlas.load("assets/east.atlas");teef_east::TerrainLayer terrain("assets/route-terrain.tld");assert(atlas.ready&&terrain.ready);
 const auto&net=teef_east::RoadLights::network(atlas,terrain);const auto&light=teef_east::RoadLights::acquire(atlas,terrain,int(floorf(f->eye.x/32))*32+16,int(floorf(f->eye.z/32))*32+16);
 std::vector<std::pair<float,size_t>> close;for(auto id:light.fixtures)close.push_back({(net.lamps[id].source-f->eye).span(),id});std::sort(close.begin(),close.end());assert(close.size()>=4);
 for(int i=0;i<4;i++){const auto &l=net.lamps[close[i].second];f->regionalLights.push_back(l);f->brixtonField.lamps.push_back({l.source,{1.f,.85f,.66f},l.radius,1.0f,true});}
 const auto&saved=teef_blend::Bundle::landmarks(false);assert(saved.assets.size()==192);unsigned context=0;
 for(unsigned id:{3900001551u,3900001676u,3900001677u}){auto*asset=saved.find(id);assert(asset);for(auto& face:asset->f){Triangle tr{};auto a=asset->anchor+asset->v[face.a]-origin,b=asset->anchor+asset->v[face.b]-origin,c=asset->anchor+asset->v[face.c]-origin,Vn=cross(b-a,c-a).normal();auto centre=(a+b+c)*(1.f/3);
  if(centre.z>28.f&&id==3900001677u)continue;unsigned role=face.glass?76:face.surface==26?66:face.surface==31?67:face.surface==33?68:face.surface==27?70:face.surface==29?71:face.surface==30?75:face.surface==32?75:face.surface==35?69:72;
  if(id==3900001676u && (centre.z < -79.f))continue;
  tr.role=role;tr.r=(uint8_t)clamp(face.paint.x,0.f,255.f);tr.g=(uint8_t)clamp(face.paint.y,0.f,255.f);tr.b=(uint8_t)clamp(face.paint.z,0.f,255.f);
  V vs[]={a,b,c};if(cross(b-a,c-a).span()<1e-8f)continue;for(int i=0;i<3;i++){auto q=vs[i];float u=fabsf(Vn.x)>fabsf(Vn.z)?q.z:q.x,v=fabsf(Vn.y)>.7f?q.z:q.y;tr.pts[i]={q.x,q.y,q.z,u,v};}t.push_back(tr);context++;}}
 assert(context==18724);
 for(auto &tr:t){auto v=[&](int i){auto&o=tr.pts[i];return origin+V{o.x,o.y,o.z};};if(tr.role!=76)f->brixtonField.add(v(0),v(1),v(2));}
 f->brixtonField.bake();assert(f->brixtonField.rays&&f->brixtonField.blocked);f->routeDusk=true;
 f->brixtonMode=true;f->brixtonTransport=true;f->routeLightMap=light.map.data();f->routeGround=light.ground.data();f->routeLightCX=light.cx;f->routeLightCZ=light.cz;
 using rugid::wakefield::Grid;Grid grid(96,13,.25,-43,.2),ref(96,13,.25,-43,.2);
 size_t np=0;for(unsigned j=0;j<grid.nz;j++)for(unsigned i=0;i<grid.nx;i++){float x=grid.originX+(i+.5)*grid.dx,z=grid.originZ+(j+.5)*grid.dx;float y=0;assert(road.sample(x,z,y));auto &c=grid.at(i,j);c.b=y; // exact source asphalt elevation
  // antecedent rain film; not a surveyed local flood depth. Closed bounded patch.
  c.h=.007+.009*exp(-pow((x+33)/5.0,2)-pow((z-1.5)/.8,2));ref.at(i,j)=c;np++;}
 const double initial=grid.waterVolume();Rain rain;Bike b;b.p={-40,0,1.5f};b.p.y=road.floor(b.p);b.v={2.0,0,0};Bike base=b;
 V sun={35,60,25};std::vector<U> bg(f->width*f->height);for(int y=0;y<f->height;y++){float k=clamp(float(y)/(.62f*f->height));V col=lerp(V{53,70,106},V{183,177,170},powf(k,1.2f));std::fill(bg.begin()+size_t(y)*f->width,bg.begin()+size_t(y+1)*f->width,pack(col));}
 FILE* raw=fdopen(dup(1),"wb");dup2(2,1);assert(raw);FILE* csv=fopen("metrics.csv","w");assert(csv);
 fprintf(csv,"tick,time,x,y,z,speed,grounded,water_m3,ref_m3,rain_m3,wet_cells,max_depth_m,wake_diff_m,velocity_diff_mps,water_impulse_ns,water_render_samples,moving_render_samples,texmat_samples,world_triangles,submitted_triangles\n");
 double totalImpulse=0,peakWake=0,maxMassErr=0;int frames=0;double start=now();
 auto render=[&](bool wet,bool rainOn,const Grid&water,const Bike&pose){
   f->eye=origin+pose.p-pose.facing()*3.7f+Y*1.73f+pose.facing().side()*.32f;V target=origin+pose.p+pose.facing()*3.0f+Y*1.03f;
   f->forward=(target-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->t=18+pose.clock;
   f->image=bg;f->depth.assign(bg.size(),0.f);f->tris.clear();for(auto&bin:f->bins)bin.clear();f->texmatShaded.fill(0);for(auto&a:f->wheelSamples)a.fill(0);f->brixtonLit.fill(0);f->routeStreetLit.fill(0);f->waterPixels.fill(0);f->wakeMovingPixels.fill(0);f->wakeGrid=wet?&water:nullptr;f->wakeOrigin=origin;
   for(auto&x:t){auto v=[&](int i){return V{x.pts[i].x,x.pts[i].y,x.pts[i].z};};V a=v(0),b=v(1),c=v(2);V normal=cross(b-a,c-a).normal();V tint=V{float(x.r),float(x.g),float(x.b)}*(.79f+.21f*fabsf(normal.dot((sun-(a+b+c)*(1.f/3)).normal())));
    auto q=[&](int i){return Point{f->camera(origin+v(i)),x.pts[i].u,x.pts[i].v,tint};};f->tri(q(0),q(1),q(2),Frame::DIESEL_FIRST+x.role-66,.03f);}
   bikeDraw(*f,pose,*p,bv,bf);if(rainOn)rain.draw(*f);f->raster();assert(f->texmatPixels()>1000);
   for(auto px:f->image){unsigned char rgba[3]={(unsigned char)px,(unsigned char)(px>>8),(unsigned char)(px>>16)};fwrite(rgba,1,3,raw);}frames++;
 };
 const int ticks=600;int interval=8; // native fixed 120Hz, 15fps captures, 5 seconds
 for(int k=0;k<ticks;k++){
   nativeStep(b,road,&grid);nativeStep(base,road,nullptr);
   rain.advance(dt,road,grid,ref);grid.clearObjects();ref.clearObjects();
   for(int part=1;part<=2;part++){auto q=bikeWheelFrame(b,part);assert(grid.addObject({uint64_t(part),q.centre.x,q.centre.z,b.v.x,b.v.z,.42,.012,14.,0}));}
   assert(grid.step(dt)&&ref.step(dt));
   double ix=0,iz=0;for(auto r:grid.reactions){ix+=r.impulseX;iz+=r.impulseZ;}double impulse=std::hypot(ix,iz);totalImpulse+=impulse; // one time reaction to the actual native bike Body
   assert(std::isfinite(impulse)&&b.massKg>0&&impulse<100);b.v.x+=ix/b.massKg;b.v.z+=iz/b.massKg;
   size_t wet=0;double depth=0,diff=0,veldiff=0;
   for(unsigned j=0;j<grid.nz;j++)for(unsigned i=0;i<grid.nx;i++){
    auto a=grid.at(i,j),c=ref.at(i,j);wet+=a.h>.00012;depth=max(depth,a.h);diff=max(diff,std::abs(a.h-c.h));if(a.h>1e-7&&c.h>1e-7)veldiff=max(veldiff,std::hypot(a.mx/a.h-c.mx/c.h,a.mz/a.h-c.mz/c.h));}
   peakWake=max(peakWake,diff);maxMassErr=max(maxMassErr,std::abs(grid.waterVolume()-(initial+rain.m3)));
   bool emit=(k%interval==interval-1);if(emit&&(capture||dry||ctrl)){render(!dry,!dry,ctrl?ref:grid,b);}
   if(matched&&k==303) {
     for(int state=0;state<4;state++){render(state!=0,state>=2,state==3?ref:grid,b);fprintf(stderr,"AB state=%d tick=%d wet=%llu moving=%llu texmat=%llu tris=%zu\n",state,k+1,(unsigned long long)std::accumulate(f->waterPixels.begin(),f->waterPixels.end(),0ull),(unsigned long long)std::accumulate(f->wakeMovingPixels.begin(),f->wakeMovingPixels.end(),0ull),(unsigned long long)f->texmatPixels(),f->tris.size());}
    }
   if(emit)fprintf(csv,"%d,%.6f,%.6f,%.6f,%.6f,%.6f,%d,%.10f,%.10f,%.10f,%zu,%.8f,%.8f,%.8f,%.8f,%llu,%llu,%llu,%zu,%zu\n",k+1,(k+1)*dt,b.p.x,b.p.y,b.p.z,b.v.span(),b.grounded,grid.waterVolume(),ref.waterVolume(),rain.m3,wet,depth,diff,veldiff,impulse,(unsigned long long)std::accumulate(f->waterPixels.begin(),f->waterPixels.end(),0ull),(unsigned long long)std::accumulate(f->wakeMovingPixels.begin(),f->wakeMovingPixels.end(),0ull),(unsigned long long)f->texmatPixels(),t.size(),f->tris.size());
 }
 fclose(csv);assert(!fclose(raw));
 fprintf(stderr,"Native frames=%d dimensions=%dx%d fixed_ticks=%d original_triangles=%u context=%u asphalt_cells=%zu initial=%.9f rain=%.9f hits=%llu gridBytes=%zu peakDepthDelta=%.9f massErr=%.12g impulseNs=%.9f wetDrySeparation=%.6f renderElapsed=%.3f\n",frames,f->width,f->height,ticks,n,context,np,initial,rain.m3,(unsigned long long)rain.hits,grid.ownedBytes(),peakWake,maxMassErr,totalImpulse,(base.p-b.p).span(),now()-start);
 assert(frames==(matched?4:75)&&peakWake>.0001&&maxMassErr<1e-7&&totalImpulse>0);return 0;
}
