#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <vector>
#include <stdexcept>
namespace teef_door {
constexpr double eps=1e-9, dt=1./120.;
struct Vec {
 double x=0,y=0,z=0;
 Vec operator+(Vec b) const{return{x+b.x,y+b.y,z+b.z};}
 Vec operator-(Vec b) const{return{x-b.x,y-b.y,z-b.z};}
 Vec operator*(double s) const{return{x*s,y*s,z*s};}
 Vec operator/(double s) const{return *this*(1/s);}
 double dot(Vec b) const{return x*b.x+y*b.y+z*b.z;}
 Vec cross(Vec b) const{return{y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x};}
 double norm() const{return sqrt(dot(*this));}
 bool valid() const{return std::isfinite(x)&&std::isfinite(y)&&std::isfinite(z)&&norm()<1e6;}
};
constexpr double pi=3.14159265358979323846;
inline double sat(double x){return std::clamp(x,0.,1.);}
inline bool finite(double x){return std::isfinite(x);}
inline bool unit(Vec v){return v.valid()&&std::abs(v.norm()-1)<1e-7;}
inline Vec rot(Vec v,Vec ax,double q){double c=cos(q),s=sin(q);return v*c+ax.cross(v)*s+ax*(ax.dot(v)*(1-c));}
enum class Kind:uint8_t{Swing,Slide,PlugSlide};
enum class Zone:uint8_t{Skin,HingeOrGuide,Latch};
struct Box { Vec c{},h{}; std::array<Vec,3> axis{{{1,0,0},{0,1,0},{0,0,1}}}; };
inline bool goodBox(const Box& b){
 if(!b.c.valid()||!b.h.valid()||b.h.x<=0||b.h.y<=0||b.h.z<=0)return false;
 for(auto v:b.axis)if(!unit(v))return false;
 return std::abs(b.axis[0].dot(b.axis[1]))<1e-7&&std::abs(b.axis[0].dot(b.axis[2]))<1e-7&&std::abs(b.axis[1].dot(b.axis[2]))<1e-7&&b.axis[0].cross(b.axis[1]).dot(b.axis[2])>.999999;
}
struct Obstacle {uint64_t id=0;Box box;}; // Static relative to vehicle within this step; stable nonzero ID.
struct Detent {double q=0,hold=0,width=0.;}; // generalized force N or torque Nm, q unit width
struct Spec {
 uint64_t id=0; Kind kind=Kind::Swing;
 Vec pivot{},axis{0,1,0},plugAxis{0,0,1},centerOfMass{};
 double maxQ=1.20,mass=28,inertia=10,actuation=95,
       staticResistance=9, dynamicResistance=7,damping=4, maxVelocity=2, // generalized N,Nm etc
       plugOffset=0,plugDistance=.1, latchWindow=.012,latchSpeed=.5,
       dentYieldJ=25, hingeYieldJ=145,latchYieldJ=80;
 std::vector<Detent> detents;
 std::vector<Box> leaves;
 bool valid() const{
  if(!id||uint8_t(kind)>2||!pivot.valid()||!centerOfMass.valid()||!unit(axis)||!unit(plugAxis)||leaves.empty()||leaves.size()>16||detents.size()>8)return false;
  const double a[]={maxQ,mass,inertia,actuation,staticResistance,dynamicResistance,damping,maxVelocity,plugOffset,plugDistance,latchWindow,latchSpeed,dentYieldJ,hingeYieldJ,latchYieldJ};
  for(double x:a)if(!finite(x)||x<0||x>1e7)return false;
  if(maxQ<=0||maxQ>(kind==Kind::Swing?pi:5.)||mass<=0||inertia<=0||actuation<=0||maxVelocity<=0||maxVelocity>20||staticResistance<dynamicResistance||latchWindow<=0||latchWindow>=maxQ||latchSpeed<=0||dentYieldJ<=0||hingeYieldJ<=0||latchYieldJ<=0)return false;
  if(plugDistance<=0||(kind==Kind::PlugSlide&&(plugOffset<=0||plugDistance>=maxQ||std::abs(axis.dot(plugAxis))>1e-7)))return false;
  if(kind!=Kind::PlugSlide&&plugOffset!=0)return false;
  for(auto d:detents)if(!finite(d.q)||!finite(d.hold)||!finite(d.width)||d.q<=0||d.q>=maxQ||d.hold<=0||d.width<=0)return false;
  for(auto b:leaves)if(!goodBox(b))return false;
  return true;
 }
 double effectiveMass() const{return kind==Kind::Swing?inertia:mass;}
};
inline double smooth(double t){t=sat(t);return t*t*(3-2*t);}
inline Vec plug(const Spec&s,double q){return s.kind==Kind::PlugSlide?s.plugAxis*(s.plugOffset*sat(q/s.plugDistance)):Vec{};}
inline Vec pose(const Spec&s,double q,Vec p){return s.kind==Kind::Swing?s.pivot+rot(p-s.pivot,s.axis,q):p+s.axis*(s.kind==Kind::PlugSlide?std::max(0.,q-s.plugDistance):q)+plug(s,q);}
inline Vec orient(const Spec&s,double q,Vec n){return s.kind==Kind::Swing?rot(n,s.axis,q):n;}
inline Vec jacobian(const Spec&s,double q,Vec p){if(s.kind==Kind::Swing)return s.axis.cross(rot(p-s.pivot,s.axis,q));return s.kind==Kind::PlugSlide&&q<s.plugDistance?s.plugAxis*(s.plugOffset/s.plugDistance):s.axis;}
inline Box poseBox(const Spec&s,double q,const Box& b){Box r=b;r.c=pose(s,q,b.c);for(auto&v:r.axis)v=orient(s,q,v);return r;}
inline double radius(const Box&b,Vec ax){return b.h.x*std::abs(ax.dot(b.axis[0]))+b.h.y*std::abs(ax.dot(b.axis[1]))+b.h.z*std::abs(ax.dot(b.axis[2]));}
// Maximum separating plane gap in metres (positive = certified separated; <=0 = touching/overlapping).
inline double gap(const Box&a,const Box&b){
 double best=-1e100;Vec d=b.c-a.c;
 auto probe=[&](Vec v){double l=v.norm();if(l<1e-8)return;v=v/l;best=std::max(best,std::abs(v.dot(d))-radius(a,v)-radius(b,v));};
 for(auto v:a.axis)probe(v);
 for(auto v:b.axis)probe(v);
 for(auto u:a.axis)for(auto v:b.axis)probe(u.cross(v));
 return best;
}
inline double speedBound(const Spec&s,const Box&b){
 return s.kind==Kind::Swing?(b.c-s.pivot).norm()+b.h.norm():std::max(1.,s.kind==Kind::PlugSlide?s.plugOffset/s.plugDistance:0.);
}
struct Sweep{double q;uint64_t blocker=0;unsigned queries=0;};
// Conservative advancement: at each pose a fixed separating plane certifies a
// non-intersection interval by the maximum vertex-displacement bound. Never
// tunnel through a static obstacle, even at an endpoint-clear trajectory.
inline Sweep sweep(const Spec&s,double q0,double q1,const std::vector<Obstacle>& obs){
 Sweep out{q0}; double d=q1-q0;
 if(d==0||obs.empty()){out.q=q1;return out;}
 double dir=d>0?1.:-1.,remaining=std::abs(d);constexpr double safety=1e-10;
 auto stop=[&](uint64_t id){out.blocker=id;out.q=q0+dir*std::max(0.,std::abs(out.q-q0)-1e-4);return out;};
 for(unsigned it=0;it<256&&remaining>eps;++it){
  double amount=remaining;uint64_t nearest=0;
  for(auto&l:s.leaves)for(auto&o:obs){
   double g=gap(poseBox(s,out.q,l),o.box);++out.queries;
   // Initial overlap: fail closed and let the caller resolve chassis/obstacle first.
   if(g<=safety)return stop(o.id);
   double step=.8*g/std::max(speedBound(s,l),eps);
   if(step<amount){amount=step;nearest=o.id;}
  }
  if(amount<1e-7)return stop(nearest);
  if(amount>=remaining){out.q=q1;out.blocker=0;return out;}
  out.q+=dir*amount;remaining=std::max(0.,remaining-amount);out.blocker=nearest;
 }
 // Important: a small unadvanced remainder is still not assumed clear.
 if(remaining<=eps&&out.q==q1){out.blocker=0;return out;}
 return stop(out.blocker);
}
struct Impact{Zone zone=Zone::Skin;double joules=0,impulseNs=0;Vec localPoint{},direction{0,0,1};}; // localPoint is in CLOSED mesh coordinates, direction current vehicle-local.
struct State {
 uint64_t id=0,tick=0,contacts=0;double q=0,v=0,dent=0,paint=0,guide=0,latchDamage=0;Vec dentPoint{},dentDir{};bool latched=true,jammed=false;
 bool valid(const Spec&s)const{
  return id==s.id&&finite(q)&&q>=0&&q<=s.maxQ&&finite(v)&&std::abs(v)<=s.maxVelocity+eps&&
   finite(dent)&&dent>=0&&dent<=.12&&finite(paint)&&paint>=0&&paint<=1&&finite(guide)&&guide>=0&&guide<=1&&finite(latchDamage)&&latchDamage>=0&&latchDamage<=1&&dentPoint.valid()&&dentDir.valid()&&
   std::abs(dentDir.norm()-(dent>0?1.:0.))<1e-7&&(!latched||(q==0&&v==0&&latchDamage<.85))&&jammed==(guide>=.85);
 }
};
inline State initial(const Spec&s){if(!s.valid())throw std::invalid_argument("invalid door");State st;st.id=s.id;return st;}
struct Input{double open=0;bool handle=false;Vec effectiveAcceleration{0,-9.80665,0};std::vector<Impact> impacts;}; // open [-1,1], acceleration = gravity minus chassis acceleration (local frame).
struct Output{uint64_t blocker=0;unsigned queries=0;double impactLossJ=0,frictionLossJ=0,actuationWorkJ=0,externalWorkJ=0,guideEnergyScale=1,generalizedReactionImpulse=0;};
inline bool impactValid(const Impact&i){return uint8_t(i.zone)<=2&&finite(i.joules)&&i.joules>=0&&i.joules<1e7&&finite(i.impulseNs)&&i.impulseNs>=0&&i.impulseNs<1e5&&i.localPoint.valid()&&unit(i.direction);}
inline void damage(const Spec&s,State&st,const Impact&i){
 double exceed=std::max(0.,i.joules-s.dentYieldJ);
 if(exceed>0){
  double add=std::min(.12,exceed*.00010);
  // Most severe observed contact defines the local visible depression.
  if(add>=st.dent){st.dentPoint=i.localPoint;st.dentDir=orient(s,-st.q,i.direction);}
  st.dent=std::max(st.dent,add);st.paint=sat(st.paint+exceed/(s.dentYieldJ*12));
 }
 if(i.zone==Zone::HingeOrGuide)st.guide=sat(st.guide+std::max(0.,i.joules-s.hingeYieldJ)/(s.hingeYieldJ*1.5));
 if(i.zone==Zone::Latch)st.latchDamage=sat(st.latchDamage+std::max(0.,i.joules-s.latchYieldJ)/(s.latchYieldJ*1.5));
 if(st.guide>=.85)st.jammed=true;
 if(st.latchDamage>=.85)st.latched=false;
}
inline Vec dentVertex(const State&st,Vec closedLocal,double radiusM=.24){
 // Only call on an exposed deformable panel; never on glass, handles, beams or interior skins.
 if(st.dent<=0||radiusM<=0)return closedLocal;
 double u=(closedLocal-st.dentPoint).norm()/radiusM;
 double t=std::max(0.,1-u*u);return closedLocal+st.dentDir*(st.dent*t*t);
}
inline double hold(const Spec&s,const State&st){
 double b=s.staticResistance*(1+2*st.guide);
 for(auto d:s.detents)if(std::abs(st.q-d.q)<d.width)b+=d.hold*(1-std::abs(st.q-d.q)/d.width);
 return b;
}
inline bool tick(const Spec&s,State&cur,const Input&i,const std::vector<Obstacle>&obs,Output&out){
 if(!s.valid()||!cur.valid(s)||cur.tick==UINT64_MAX||cur.contacts>UINT64_MAX-1||!finite(i.open)||std::abs(i.open)>1||!i.effectiveAcceleration.valid()||i.effectiveAcceleration.norm()>150.||i.impacts.size()>64||obs.size()>1024)return false;
 for(auto x:i.impacts)if(!impactValid(x))return false;
 uint64_t last=0;for(auto o:obs){if(o.id<=last||!goodBox(o.box))return false;last=o.id;}
 State st=cur;Output result{};
 double m=s.effectiveMass();
 for(auto x:i.impacts){
  damage(s,st,x);
  if(!st.latched&&!st.jammed){
   double impulse=jacobian(s,st.q,x.localPoint).dot(x.direction)*x.impulseNs;
   // An incoming solver event cannot inject more kinetic energy than supplied.
   double bound=sqrt(st.v*st.v+2*x.joules/m);
   st.v=std::clamp(st.v+impulse/m,-std::min(bound,s.maxVelocity),std::min(bound,s.maxVelocity));
  }
 }
 if(st.jammed){st.v=0;}
 else {
  if(i.handle&&i.open>0&&st.latched)st.latched=false;
  if(!st.latched){
   double act=i.open*s.actuation*(1-.65*st.guide);
   double external=s.mass*jacobian(s,st.q,s.centerOfMass).dot(i.effectiveAcceleration);
   double force=act+external;
   if(std::abs(st.v)<1e-9&&std::abs(force)<=hold(s,st))st.v=0;
   else {
    // Implicit viscous damping, Coulomb friction clamped to zero, no numerical reversal.
    double free=(st.v+dt*force/m)/(1+dt*s.damping/m);
    double friction=dt*s.dynamicResistance*(1+2*st.guide)/m/(1+dt*s.damping/m);
    st.v=std::copysign(std::max(0.,std::abs(free)-friction),free);
    st.v=std::clamp(st.v,-s.maxVelocity,s.maxVelocity);
    result.frictionLossJ=std::max(0.,.5*m*(free*free-st.v*st.v));
   }
   double goal=std::clamp(st.q+st.v*dt,0.,s.maxQ); double q0=st.q;
   auto sw=sweep(s,st.q,goal,obs);st.q=sw.q;result.blocker=sw.blocker;result.queries=sw.queries;
   result.actuationWorkJ=act*(st.q-q0);result.externalWorkJ=external*(st.q-q0);
   if(st.q!=goal||sw.blocker){
    // The contact solver owns impacts on external obstacles; only leaf self kinetic
    // loss is applied here. Generalized collision impulse never counted twice.
    result.impactLossJ=.5*m*st.v*st.v;result.generalizedReactionImpulse=-m*st.v;st.v=0;++st.contacts;
    if(result.impactLossJ>s.dentYieldJ){
      auto dirV=jacobian(s,st.q,s.centerOfMass)*(goal>=q0?-1.:1.);
      if(dirV.norm()>eps)damage(s,st,{Zone::Skin,result.impactLossJ,0,s.centerOfMass,dirV/dirV.norm()});
    }
   }else if(st.q==0||st.q==s.maxQ){
    result.impactLossJ=.5*m*st.v*st.v;result.generalizedReactionImpulse=-m*st.v;
    if(st.q==0&&q0<=s.latchWindow&&st.v<=0&&std::abs(st.v)<=s.latchSpeed&&st.latchDamage<.85){st.latched=true;st.v=0;}
    else if(st.q==0&&st.v<0&&result.impactLossJ>s.latchYieldJ){damage(s,st,{Zone::Latch,result.impactLossJ,0,s.centerOfMass,{0,0,1}});st.v=0;}
    else if((st.q==0&&st.v<0)||(st.q==s.maxQ&&st.v>0))st.v=0;
   }
  }else st.v=0;
 }
 ++st.tick;result.guideEnergyScale=1-.65*st.guide;
 if(!st.valid(s))return false;
 cur=st;out=result;return true;
}
} // namespace teef_door
