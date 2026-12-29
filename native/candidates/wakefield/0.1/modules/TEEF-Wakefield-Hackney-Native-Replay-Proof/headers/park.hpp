#pragma once
#include <cstdlib>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <vector>
#include <algorithm>
#include <string>
#include <queue>
#include <utility>
#include <atomic>
using std::max;using std::min;
constexpr float pi=3.141592654f,dt=1.f/120;
constexpr int MW=2048,MH=2816,NN=MW*MH;
inline float sq(float v){return v*v;}
inline float clamp(float v,float a=0,float b=1){return max(a,min(b,v));}
inline float mix(float a,float b,float f){return a+(b-a)*f;}
inline float wrap(float a){return a-floorf(.5f+a/(2*pi))*2*pi;}
inline float rng(unsigned n){n=n*747796405u+2891336453u;n=((n>>((n>>28)+4))^n)*277803737u;return ((n>>22)^n)/4294967296.f;}
struct V{
 float x,y,z;
 V operator+(V b)const{return{x+b.x,y+b.y,z+b.z};}
 V operator-(V b)const{return{x-b.x,y-b.y,z-b.z};}
 V operator*(float s)const{return{x*s,y*s,z*s};}
 V operator/(float s)const{return *this*(1/s);}
 float dot(V q)const{return x*q.x+y*q.y+z*q.z;}
 V side()const{return {-z,0,x};}
 float length()const{return sqrtf(dot(*this));}
 float span()const{return sqrtf(x*x+z*z);}
 V normal()const{return *this/max(.00001f,length());}
};
inline V cross(V a,V b){return {a.y*b.z-b.y*a.z,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline V dir(float a){return{cosf(a),0,sinf(a)};}
constexpr V Y{0,1,0};
inline int cell(float x,float z){return min(MH-1,max(0,int(z)))*MW+min(MW-1,max(0,int(x)));}
inline int cell(V v){return cell(v.x,v.z);}
struct File{
 FILE* f;
 File(const char*name){
#ifdef POLLO_PS4
  std::string path="/app0/assets/misc/";
#else
  std::string path="assets/";
#endif
  f=fopen((path+name).c_str(),"rb");if(!f){printf("asset missing %s\n",name);exit(8);}
 }
 void get(void*p,size_t n){if(fread(p,1,n,f)!=n){puts("short asset");exit(9);}}
 template<class T>T read(){T a;get(&a,sizeof(T));return a;}
 template<class T>void array(std::vector<T>&v,int n){v.resize(n);get(v.data(),n*sizeof(T));}
 ~File(){fclose(f);}
};
struct Building{int type;unsigned id;float tall,floor;std::vector<V> edge;V mid{};float radius=0;};
struct Prop{int k;float x,z,angle,h;V pos()const{return{x,0,z};}};
struct Body{V p{},v{};float roll=0,pitch=0,heat=0,charge=1,travel=0,slip=0,acc=0,hit=0,nf=0,nr=0,steer=0,yawSpeed=0,fork=0,shock=0,driveIn=0,massKg=116,frontGrip=0,rearGrip=0;};
static_assert(sizeof(Body)==96&&sizeof(Prop)==20,"Binary layout");

#include "tuning.hpp"
#include "riding-profile.hpp"
#include "track.hpp"
extern "C" void solve(Body*,float,int,V,float,float,float,float,float,float,float,float,float,float,const Dynamics*);
extern "C" void solve_balanced(Body*,float,int,V,float,float,float,float,float,float,float,float,float,float,const Dynamics*,float);
extern "C" float bike_input(Body*,const Dynamics*,float,int,float,float,float,float,int,int);
extern "C" float teef_rugid_pair_toi(V,V,float,float,V*);
extern "C" float teef_rugid_pair_response(V,V,float,float,V*);
extern "C" int contact(Body*,V,V,V,float);
#include "water.hpp"
struct Park{
 std::function<float(V)> wakeDemoFloor;
 CourseMesh colliders;
 void construct();
 std::vector<short> height;
 std::vector<uint8_t> solid,surface,light,high;
 std::vector<Prop> props,jumps,pedestrians;
 std::vector<Building> buildings;
 std::vector<int> bins[(MW/32)*(MH/32)];
 float base(float x,float z)const{
   x=clamp(x,0,MW-1.01f);z=clamp(z,0,MH-1.01f);
   int k=int(x)+MW*int(z);float u=x-int(x),v=z-int(z);
   return .01f*mix(mix(height[k],height[k+1],u),mix(height[k+MW],height[k+MW+1],u),v);
 }
 int mat(float x,float z)const{
   int xx=int(clamp(x*2,0,MW*2-1)),zz=int(clamp(z*2,0,MH*2-1));
   return (surface[zz*MW+(xx>>1)]>>((xx&1)*4))&15;
 }
 RideWater waterAt(V q)const{return rideWater(mat(q.x,q.z),q.x,q.z);}
 bool dryRecovery(V q)const{
   if(!clear(q,1.32f))return false;
   for(int x=-3;x<=3;x++)for(int z=-3;z<=3;z++)
      if(waterAt(q+V{x*.5f,0,z*.5f})!=RideWater::Dry)return false;
   return true;
 }
 // Sample neighbouring half-metre material centres to reconstruct diagonal joins.
 int visualMat(float x,float z)const{
   int x2=int(x*2),z2=int(z*2);
   if(x2<2||x2>=2*MW-2||z2<2||z2>=2*MH-2)return mat(x,z);
   auto sample=[&](int i,int j){return (surface[j*MW+(i>>1)]>>((i&1)*4))&15;};
   int c=sample(x2,z2);float u=x*2-x2-.5f,v=z*2-z2-.5f;
   if(fabsf(u)+fabsf(v)<=.5f||c==7||c==8||c==9)return c;
   int xx=x2+(u>0?1:-1),zz=z2+(v>0?1:-1);
   int next=sample(xx,z2);
   if(c==next||next!=sample(x2,zz))return c;
   return sample(xx,zz)==next?next:c;
 }
 float floor(V p)const{
   if(wakeDemoFloor)return wakeDemoFloor(p);
   float b=base(p.x,p.z);
   int m=mat(p.x,p.z);
   if(m==8)b+=.055f;
   if(m==9)b+=.032f*(int((p.x+p.z)*2)&1);
   for(auto& j:jumps){
    V d=p-j.pos();if(fabsf(d.x)>5||fabsf(d.z)>5)continue;
    V f=dir(j.angle);float a=d.dot(f);
    if(fabsf(d.dot(f.side()))<2.36f&&fabsf(a)<3.25f)b+=j.h*sq((a+3.25f)/6.5f);
   }
   return b;
 }
 V ground(V a)const{a.y=base(a.x,a.z);return a;}
 bool walk(int x,int z)const{return x>=3&&z>=3&&x<MW-3&&z<MH-3&&solid[x+z*MW]==0;}
 bool clear(V a,float r=.4f)const{
   for(int z=int(a.z-r);z<=int(a.z+r);z++)for(int x=int(a.x-r);x<=int(a.x+r);x++)if(!walk(x,z))return false;
   return true;
 }
 V safe(V origin,float r=1.1f)const{
   if(clear(origin,r))return ground(origin);
   for(int i=1;i<115;i++)for(int j=0;j<32;j++){
     V p=origin+dir(j*pi/16)*float(i);
     if(clear(p,r))return ground(p);
   }
   return ground({1394,0,2038});
 }
 bool visible(V a,V b,bool drive=false)const{
   V d=b-a;int n=int(d.span()*(drive?1.55f:.85f))+1;
   for(int i=1;i<n;i++){V p=a+d*(i/float(n));int k=cell(p);
    if(drive?!clear(p,.54f):(height[k]*.01f+high[k]>p.y))return false;
   }
   return true;
 }
 void load(){
   File file("park.dat");if(file.read<int>()!=MW||file.read<int>()!=MH)exit(10);
   int n=file.read<int>(),m=file.read<int>();
   file.array(height,NN);file.array(solid,NN);file.array(surface,2*NN);high.resize(NN);
   File("light.bin").array(light,2*NN);
   for(int i=0;i<NN;i++){
    if(solid[i])high[i]=9;
    if(!solid[i]&&mat(i%MW+.5f,i/MW+.5f)==6)solid[i]=2;
   }
   buildings.resize(n);
   for(auto &b:buildings){
     b.type=file.read<int>();b.id=file.read<unsigned>();b.tall=file.read<float>();int l=file.read<int>();
     for(int i=0;i<l;i++){V p={file.read<float>(),0,file.read<float>()};b.mid=b.mid+p;b.edge.push_back(p);}
     b.mid=b.mid/float(l);b.floor=base(b.mid.x,b.mid.z);
     for(auto& p:b.edge){b.radius=max(b.radius,(b.mid-p).span());b.floor=min(b.floor,base(p.x,p.z));}
     if(b.type==1){b.mid={1073,0,2051};b.radius=155;}
     if(b.type==4)b.mid={1325,0,2088};
     for(int z=max(0,int(b.mid.z-b.radius));z<=min(MH-1,int(b.mid.z+b.radius));z++)
      for(int x=max(0,int(b.mid.x-b.radius));x<=min(MW-1,int(b.mid.x+b.radius));x++)
       if(solid[x+z*MW]==1)high[x+z*MW]=uint8_t(min(130.f,b.tall));
   }
   file.array(props,m);
   for(int i=0;i<m;i++){
    auto&o=props[i];if(o.k==7){pedestrians.push_back(o);continue;}bins[int(o.x/32)+(MW/32)*int(o.z/32)].push_back(i);
    if(o.k==5){jumps.push_back(o);continue;}
    if(o.k==6)continue;
    int steps=o.k==4?8:o.k==2?5:0;
    for(int k=-steps;k<=steps;k++){
      int idx=cell(o.pos()+dir(o.angle)*(k*.2f));
      if(solid[idx]==0){solid[idx]=3;high[idx]=o.k<2?4:1;}
    }
   }
   construct();
 }
};
#include "construction.hpp"
#include "corner_balance.hpp"
#include "fight_input.hpp"
struct Controls{
 float turn=0,gas=0,brake=0,power=0,pan=0,slide=0,lean=0;
 bool start=false,back=false,pause=false,retry=false,grab=false,map=false,skin=false,warp=false,trial=false,garage=false,right=false,showRider=false, bikeUse=false;
 FightInput fight;
};
struct Bike:Body{
 Setup tune;
 teef_riding::Vehicle vehicle=teef_riding::Vehicle::Stock;
 CornerBalance corner;
 float clock=0;
 int struck=-1,part=-1;
 float hand=1,reach=0,yaw=0,look=0,crouch=0,brace=0,air=0,land=0,shift=0,spin=0,tilt=0,balance=0,throttle=0,recovery=0;
 // Visual rolling channels are outside the Rust Body ABI and all gameplay state.
 // Angles are relative to each wheel's local plane. Airborne coast inherits the
 // last measured ground angular velocity, not inferred from air displacement.
 float wheelPhase[2]{},wheelOmega[2]{};
 void resetWheelRoll(){wheelPhase[0]=wheelPhase[1]=wheelOmega[0]=wheelOmega[1]=0.f;}
 void updateWheelRoll(const Bike& prior);
 bool grounded=true;
 V facing()const{return dir(yaw);}
 void place(Park&w,V where,float angle){Setup old=tune;auto chosen=vehicle;*this=Bike();tune=old;vehicle=chosen;p=w.safe(where);p.y=w.floor(p);yaw=angle;}
 void collide(const Park&,const Bike&,bool);
 void step(Park&w,Controls in,bool cop=false,bool hop=false,bool bench=false,int benchSurface=0,bool classOnBench=false){
   Bike prior=*this;clock+=dt;struck=part=-1;
   reach=max(0.f,reach-dt);
   float speed=v.span(),longV=v.dot(facing());
   int m=bench?benchSurface:w.mat(p.x,p.z);
   Dynamics dyn=tune.dynamics(m,speed);
   const bool gameClass=!cop&&(!bench||classOnBench);
   // Preserve the physics bench's legacy tuning diagnostic. Runtime classes
   // use a fictional game-drive envelope while retaining contact dynamics.
   if(gameClass&&vehicle==teef_riding::Vehicle::City){
      dyn.feed*=.52f;
   }else if(gameClass&&vehicle==teef_riding::Vehicle::Modified&&tune.v[MOTOR]==spec[MOTOR].stock&&tune.v[OVERDRIVE]==spec[OVERDRIVE].stock){
      dyn.ratio*=.58f;dyn.feed*=1.65f;
   }
   yaw=wrap(yaw+bike_input(this,&dyn,dt,cop,in.turn,tune.squeeze(in.gas),speed,in.slide,grounded,longV<-.3f));
   in.gas=driveIn;
   V f=facing();
   if(hop&&grounded&&speed>1.3f&&recovery<=0){v.y=max(v.y,0.f)+3.2f;recovery=.84f;}
   recovery=max(0.f,recovery-dt);
   float g=bench?0:w.floor(p),a=bench?0:w.floor(p+f*(dyn.wheelbase*.5f)),b=bench?0:w.floor(p-f*(dyn.wheelbase*.5f));
   float vy=v.y;
   // Tyres can straddle a verge, wet paving or a ramp lip.
   auto patch=[&](float sign){V q=p+f*(sign*dyn.wheelbase*.5f);return bench?benchSurface:w.mat(q.x,q.z);};
   int mf=patch(1),mr=patch(-1);
   auto friction=[](int id){return id==2?.72f:id==9?.63f:(id==5||id==1||id==4||id==8)?.89f:1.04f;};
   auto loss=[](int id){return id==2?.063f:id==9?.089f:.016f;};
   dyn.front=(mf==m?dyn.front:tune.dynamics(mf,speed).front)*friction(mf);
   dyn.rear=(mr==m?dyn.rear:tune.dynamics(mr,speed).rear)*friction(mr);
   float rough=.5f*(loss(mf)+loss(mr));
   // Drag is applied inside the tyre/terrain solve; no above-water hard speed snap.
   if(!bench&&!cop&&grounded){
      int immersed=int(w.waterAt(p+f*(dyn.wheelbase*.5f))==RideWater::Shallow)
                  +int(w.waterAt(p-f*(dyn.wheelbase*.5f))==RideWater::Shallow);
      if(mf==6)dyn.front*=.68f;
      if(mr==6)dyn.rear*=.68f;
      rough+=.5f*immersed*(.115f+.0021f*speed*speed);
      if(immersed){
         in.gas*=1.f-.16f*immersed;
         in.power=0;
      }
   }
   corner.update(in.lean,steer,longV,!cop&&grounded&&!(hop&&v.y>0),dt);
   solve_balanced(this,dt,cop,f,steer,in.gas,in.brake,in.power,in.slide,g,a,b,1.f,rough,&dyn,corner.efficiency);
   if(gameClass){
      const float limit=teef_riding::cap(vehicle),post=v.span();
      if(post>limit){
         const float factor=limit/post;
         v.x*=factor;v.z*=factor;
         // Correct this predicted step before collision sweeps, retaining vertical motion.
         p.x=prior.p.x+v.x*dt;p.z=prior.p.z+v.z*dt;
         travel=prior.travel+clamp(longV,-limit,limit)*dt;
      }
   }
   grounded=p.y-(bench?0:w.floor(p))<dyn.travel*.59f;
   if(grounded&&!wasGround&&air>.085f){land=clamp(fabsf(vy)*.136f*sqrtf(dyn.spring*dyn.bump*.16f/dyn.travel)*(1-dyn.cushion));brace=max(brace,land*.72f);}
   wasGround=grounded;air=grounded?0:air+dt;land=max(0.f,land-dt*3.2f);
   brace=max(hit,max(land,max(0.f,brace-dt*2.4f)));
   throttle=in.gas;
   crouch+=dt*7.6f*(clamp(.16f+speed*.019f+in.power*.29f+in.slide*.14f-in.brake*.41f)-crouch);
   look+=dt*6*(clamp(steer*.44f+in.pan*1.09f+(in.back?1.4f:0),-1.4f,1.4f)-look);
   shift+=dt*8*((steer*.06f+roll*.075f+slip*.068f*(steer<0?-1:1))-shift);
   balance+=dt*10*(clamp(1-speed*.55f+in.slide*.66f*slip)*int(grounded)-balance);
   if(!bench)collide(w,prior,cop);
   spin=travel/.345f;tilt+=dt*9*(clamp((a-b)/dyn.wheelbase,-.38f,.38f)-tilt);
   updateWheelRoll(prior);
 }
 bool wasGround=true;
};
#include "pose.hpp"
#include "impacts.hpp"
