#pragma once
#include <algorithm>
#include <array>
#include <vector>
#include <map>
#include <cstdint>
#include <cmath>
#include <cstring>
#include <limits>
#include <stdexcept>
namespace teef_roadlife {
struct Vec{double x=0,y=0,z=0;Vec operator+(Vec b)const{return{x+b.x,y+b.y,z+b.z};}Vec operator-(Vec b)const{return{x-b.x,y-b.y,z-b.z};}Vec operator*(double k)const{return{x*k,y*k,z*k};}Vec operator/(double k)const{return *this*(1/k);}double dot(Vec b)const{return x*b.x+y*b.y+z*b.z;}double length()const{return sqrt(dot(*this));}};
inline Vec unit(Vec v){double l=v.length();return l>1e-10?v/l:Vec{1,0,0};}
inline bool finite(Vec v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}
inline double clamp(double x,double a,double b){return std::max(a,std::min(b,x));}
inline uint64_t hash(uint64_t z){z+=0x9e3779b97f4a7c15ull;z=(z^(z>>30))*0xbf58476d1ce4e5b9ull;z=(z^(z>>27))*0x94d049bb133111ebull;return z^(z>>31);}
inline double random01(uint64_t z){return (hash(z)>>11)*0x1p-53;}
constexpr double DT=1./120.;constexpr uint64_t Minute=7200,Day=1440*Minute;
enum class Species:uint8_t {Pigeon,Fox,Squirrel};
enum class Life:uint8_t {Living,Settling,Resting,Cleared};
enum class Authority:uint8_t {Physical,Aggregate};
enum class Evidence:uint8_t {Held,StagedFox};
enum class Seen:uint8_t {None,Witness,Discovered};
struct SpeciesContract{
 const char*id;double massProxy,radiusProxy,coarseExposure,dayActivity,nightActivity;Evidence visual;
};
// Game parameters, NOT real-life collision/mortality thresholds or measured masses.
// Exposure is a dimensionless stochastic tuning coefficient, NOT a measured London rate.
constexpr SpeciesContract Contract[3]={
 {"ELBIO-T060",1.,.15,.000012,1.,.10,Evidence::Held},
 {"ELBIO-T061",6.,.24,.000020,.30,1.,Evidence::StagedFox},
 {"ELBIO-T062",1.3,.14,.000008,.85,.08,Evidence::Held}
};
inline const SpeciesContract& species(Species s){return Contract[unsigned(s)];}
struct Animal{
 uint64_t id=0,birth=0,event=0,impactTick=0,clearTick=0,lastTick=0,lastContactTick=~uint64_t(0);
 uint32_t cell=0;Species kind=Species::Pigeon;Life life=Life::Living;
 Vec p{},v{},compressionAxis{0,1,0};double yaw=0,roll=0,rollSpeed=0,compression=0,compressSpeed=0,settledEnergy=0;
};
struct Traffic{uint64_t id=0;uint32_t cell=0;Vec before{},after{},velocity{},half{1.,.55,2.};double yaw=0,mass=1000.;bool bodyOutcomeQualified=false;};
struct Cell{uint32_t id=0;Vec roadCenter{};double trafficPerHour=0,habitat[3]{1,1,1},exposure=1.,cleanupFactor=1.;Authority mode=Authority::Aggregate;};
struct Contact{bool hit=false;double toi=1.,penetration=0;Vec normal{},vehicleCenter{},animalCenter{};};
inline Vec local(Vec v,double a){double c=cos(a),s=sin(a);return{c*v.x-s*v.z,v.y,s*v.x+c*v.z};}
inline Vec world(Vec v,double a){return local(v,-a);}
inline Vec closest(Vec v,Vec e){return{clamp(v.x,-e.x,e.x),clamp(v.y,-e.y,e.y),clamp(v.z,-e.z,e.z)};}
// Exact within this constant-orientation, linearly swept sphere / OBB proxy:
// distance-to-box is a continuous piecewise quadratic; split at slab crossings.
inline Contact sweep(Vec animalBefore,Vec animalAfter,double radius,const Traffic&t){
 Contact q; if(!finite(animalBefore)||!finite(animalAfter)||!finite(t.before)||!finite(t.after)||!std::isfinite(t.yaw)||radius<=0||!finite(t.half)||t.half.x<=0||t.half.y<=0||t.half.z<=0)return q;
 Vec p=local(animalBefore-t.before,t.yaw),d=local((animalAfter-animalBefore)-(t.after-t.before),t.yaw);
 double pv[]={p.x,p.y,p.z},dv[]={d.x,d.y,d.z},e[]={t.half.x,t.half.y,t.half.z};std::vector<double> cuts{0,1};
 for(int k=0;k<3;k++)if(fabs(dv[k])>1e-12)for(double sign:{-1.,1.}){double x=(sign*e[k]-pv[k])/dv[k];if(x>0&&x<1)cuts.push_back(x);}
 std::sort(cuts.begin(),cuts.end());
 auto sqdist=[&](double s){Vec x=p+d*s;Vec a=x-closest(x,t.half);return a.dot(a);};
 double r2=radius*radius,at=2.;
 for(size_t k=0;k+1<cuts.size();k++){
  double l=cuts[k],h=cuts[k+1],m=(l+h)*.5;if(sqdist(l)<=r2+1e-11){at=l;break;}
  double A=0,B=0,C=-r2;
  for(int j=0;j<3;j++){double x=pv[j]+dv[j]*m;if(x>=-e[j]&&x<=e[j])continue;double alpha=pv[j]-(x>0?e[j]:-e[j]);A+=dv[j]*dv[j];B+=2*alpha*dv[j];C+=alpha*alpha;}
  if(A>1e-18){double disc=B*B-4*A*C;if(disc>=-1e-12){double z=(-B-sqrt(std::max(0.,disc)))/(2*A);if(z>=l-1e-9&&z<=h+1e-9){at=clamp(z,l,h);break;}}}
 }
 if(at>1&&sqdist(1)<=r2+1e-11)at=1;
 if(at>1)return q;Vec b=p+d*at,n=b-closest(b,t.half);
 if(n.length()<1e-9){double gaps[]={e[0]-fabs(b.x),e[1]-fabs(b.y),e[2]-fabs(b.z)};int k=std::min_element(gaps,gaps+3)-gaps;double v[]={b.x,b.y,b.z};n=k==0?Vec{v[k]>=0?1.:-1.,0,0}:k==1?Vec{0,v[k]>=0?1.:-1.,0}:Vec{0,0,v[k]>=0?1.:-1.};}
 q.hit=true;q.toi=at;q.normal=world(unit(n),t.yaw);q.penetration=std::max(0.,radius-sqrt(sqdist(1)));q.vehicleCenter=t.before+(t.after-t.before)*at;q.animalCenter=animalBefore+(animalAfter-animalBefore)*at;return q;
}
struct Event{uint64_t id=0,animal=0,vehicle=0,tick=0;uint32_t cell=0;Species kind=Species::Pigeon;Authority source=Authority::Physical;Vec position{},normal{},impulseOnVehicle{};double energyBefore=0,energyAfter=0;};
struct Reaction{bool accepted=false;Vec vehicleVelocity{},animalVelocity{};uint64_t event=0;};
struct Visibility {bool visibleNow=false,continuous=false;uint64_t visibleSince=0;};
struct QueryResult{uint64_t animal=0,event=0;Life state=Life::Living;Seen observed=Seen::None;Evidence visual=Evidence::Held;};
inline double kinetic(double m,Vec v){return .5*m*v.dot(v);}
inline Vec bodyDeform(Vec rest,Vec localAxis,double compressed,Vec centre){
 // Continuous smooth compact shape displacement. Clamp bounded deformation;
 // no tearing, tissue exposition, exact biological force law, or topology changes.
 Vec d=rest-centre;double w=exp(-d.dot(d)/.12),ax=d.dot(localAxis);return rest-localAxis*(ax*clamp(compressed,0.,.07)*w);
}
struct ModelBank{
 bool foxSourcePinned=false;uint64_t foxFingerprint=0;
 bool usable(Species s)const{return s==Species::Fox&&foxSourcePinned;}
};
class World{
 public:uint64_t seed=1,now=0,lastMinute=std::numeric_limits<uint64_t>::max();
 std::map<uint64_t,Animal> animals;std::map<uint32_t,Cell> cells;std::vector<Event> events;
 ModelBank assets{}; // read-only render qualifications, deliberately excluded from canonical state
 bool setLivingPose(uint64_t id,Vec pos,Vec velocity,uint64_t tick){auto i=animals.find(id);if(tick!=now||i==animals.end()||i->second.life!=Life::Living||cells.at(i->second.cell).mode!=Authority::Physical||!finite(pos)||!finite(velocity))return false;i->second.p=pos;i->second.v=velocity;i->second.lastTick=now;return true;}
 bool add(Animal a){if(!a.id||animals.count(a.id)||a.life!=Life::Living||a.event||unsigned(a.kind)>2||!finite(a.p)||!finite(a.v)||!cells.count(a.cell))return false;return animals.emplace(a.id,a).second;}
 bool add(Cell c){if(!c.id||cells.count(c.id)||!finite(c.roadCenter)||!std::isfinite(c.trafficPerHour)||c.trafficPerHour<0||c.trafficPerHour>20000||!std::isfinite(c.exposure)||c.exposure<0||c.exposure>4||!std::isfinite(c.cleanupFactor)||c.cleanupFactor<.25||c.cleanupFactor>4)return false;for(double a:c.habitat)if(!std::isfinite(a)||a<0||a>4)return false;return cells.emplace(c.id,c).second;}
 Reaction collide(uint64_t animalId,const Traffic&t,Authority source){
  Reaction result;auto it=animals.find(animalId);if(it==animals.end())return result;Animal&a=it->second;
  auto cell=cells.find(a.cell);if(cell==cells.end()||cell->second.mode!=source||a.cell!=t.cell||a.life!=Life::Living||a.event||a.lastContactTick==now||!t.id||!finite(t.velocity)||!std::isfinite(t.mass)||t.mass<=0||((t.after-t.before)/DT-t.velocity).length()>.01)return result;
  auto&s=species(a.kind);auto q=sweep(a.p,a.p+a.v*DT,s.radiusProxy,t);if(!q.hit)return result;
  Vec relative=a.v-t.velocity;double vn=relative.dot(q.normal);if(vn>=-1e-6)return result;
  double inv=1/s.massProxy+1/t.mass;double j=-vn*1.05/inv;Vec tangent=relative-q.normal*vn;double speed=tangent.length();double jt=std::min(j*.24,speed/inv);
  Vec J=q.normal*j-(speed>1e-10?tangent*(jt/speed):Vec{});
  Vec va=a.v+J/s.massProxy,vv=t.velocity-J/t.mass;
  double k0=kinetic(s.massProxy,a.v)+kinetic(t.mass,t.velocity),k1=kinetic(s.massProxy,va)+kinetic(t.mass,vv);
  if(!finite(va)||!finite(vv)||k1>k0+1e-7*std::max(1.,k0))return result;
  // Reversible ordinary contact receives the same paired motion result but does
  // not create a discovered body. A separate game outcome policy must qualify that state.
  if(!t.bodyOutcomeQualified){a.lastContactTick=now;a.v=va;return {true,vv,va,0};}
  uint64_t eid=hash(seed^hash(animalId)^hash(now)^hash(t.id));if(!eid)eid=1;
  for(auto&e:events)if(e.id==eid)return result;
  // Single canonical game-state transition. No claim of actual biological fatality.
  Event e{eid,a.id,t.id,now,a.cell,a.kind,source,q.animalCenter,q.normal,J*-1,k0,k1};events.push_back(e);
  a.life=Life::Settling;a.event=eid;a.lastContactTick=now;a.impactTick=a.lastTick=now;a.p=q.animalCenter;a.v=va;
  a.compressionAxis=q.normal;a.compression=0;a.compressSpeed=clamp(J.length()*.016,0.,.65);a.roll=0;a.rollSpeed=clamp(q.normal.x*.7,-.7,.7);a.settledEnergy=k0-k1;
  // Abstract environmental persistence, deterministic individual jitter. Not wildlife disposal advice or calibrated decay.
  double hours=(4+20*random01(eid^0xbeef))/cell->second.cleanupFactor;a.clearTick=now+uint64_t(hours*3600*120);
  result={true,vv,va,eid};return result;
 }
 bool advance(uint64_t end){
  if(end<now||end>100ull*365*Day)return false;
  for(auto&kv:animals){auto&a=kv.second;if(a.life==Life::Living)continue;if(a.life==Life::Cleared)continue;
   uint64_t until=std::min(end,a.clearTick);
   while(a.life==Life::Settling&&a.lastTick<until){
    // Fixed 120Hz critically damped deformation and bounded passive ground settling.
    a.compressSpeed+=(-48*a.compression-11*a.compressSpeed)*DT;a.compression=clamp(a.compression+a.compressSpeed*DT,0.,.07);
    a.rollSpeed+=(-10*(a.roll-a.compressionAxis.x*.85)-5*a.rollSpeed)*DT;a.roll=clamp(a.roll+a.rollSpeed*DT,-1.15,1.15);
    a.v.y-=9.81*DT;Vec q=a.p+a.v*DT;auto ground=cells.at(a.cell).roadCenter.y+species(a.kind).radiusProxy*.50;
    if(q.y<ground){q.y=ground;if(a.v.y<0)a.v.y=-a.v.y*.10;a.v.x*=.90;a.v.z*=.90;}
    a.v=a.v*.992;a.p=q;a.lastTick++;
    if((a.lastTick-a.impactTick>3*120&&a.v.length()<.035&&fabs(a.compressSpeed)<.02&&fabs(a.rollSpeed)<.02)||a.lastTick-a.impactTick>=12*120){a.life=Life::Resting;a.v={};a.compressSpeed=0;a.rollSpeed=0;a.compression=std::min(.025,a.compression);a.lastTick=until;}
   }
   if(a.life==Life::Resting)a.lastTick=until;if(end>=a.clearTick){a.life=Life::Cleared;a.lastTick=a.clearTick;}
  }now=end;return true;
 }
 // Aggregate minute generator has an explicit mutually exclusive traffic authority. Camera NEVER feeds this.
 // Uses stable existing living IDs, not newly-created disconnected carcasses.
 bool minute(uint64_t m){
  if(m>100ull*365*1440||m*Minute<now||(lastMinute!=std::numeric_limits<uint64_t>::max()&&m!=lastMinute+1))return false;
  if(!advance(m*Minute))return false;lastMinute=m;unsigned hour=(m/60)%24;bool daylight=hour>=7&&hour<19;
  for(auto&kv:animals){auto&a=kv.second;if(a.life!=Life::Living)continue;auto&c=cells.at(a.cell);if(c.mode!=Authority::Aggregate)continue;
   auto&s=species(a.kind);double activity=daylight?s.dayActivity:s.nightActivity;
   double probability=1-exp(-s.coarseExposure*c.trafficPerHour/60*activity*c.habitat[unsigned(a.kind)]*c.exposure);
   uint64_t k=hash(seed^hash(m)^hash(a.id)^hash(c.id));if(random01(k)>=probability)continue;
   // Statistical encounter representative, not actual traffic telemetry. Same sweep/impulse/ledger
   // path as live contacts. Does not appear as a controlled vehicle in-game.
   Vec before=a.p;double sign=random01(k^1)>.5?1.:-1.;double side=(random01(k^2)-.5)*.06;Vec pos{c.roadCenter.x+side,c.roadCenter.y+s.radiusProxy,c.roadCenter.z+side};a.p=pos;Vec origVel=a.v;a.v={};
   Traffic t;t.id=hash(k^3);if(!t.id)t.id=1;t.cell=c.id;t.half={.80,.50,1.50};t.mass=1000;t.yaw=0;t.bodyOutcomeQualified=true;
   t.before=pos+Vec{0,.25,-sign*(t.half.z+s.radiusProxy+.03)};t.after=t.before+Vec{0,0,sign*.20};t.velocity=(t.after-t.before)/DT;
   auto q=collide(a.id,t,Authority::Aggregate);if(!q.accepted){a.p=before;a.v=origVel;}
  }return true;
 }
 // True observation is a pure view; it neither creates nor ages state.
 QueryResult observe(uint64_t animalId,Visibility view)const{
  QueryResult r;auto it=animals.find(animalId);if(it==animals.end())return r;auto&a=it->second;
  r.animal=a.id;r.event=a.event;r.state=a.life;r.visual=assets.usable(a.kind)?Evidence::StagedFox:Evidence::Held;
  if(view.visibleNow&&a.event&&a.life!=Life::Cleared)r.observed=view.continuous&&view.visibleSince<=a.impactTick&&now-a.impactTick<=120?Seen::Witness:Seen::Discovered;return r;
 }
};
}
