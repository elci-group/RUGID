#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <vector>
namespace rugid::wakefield {
constexpr double gravity=9.80665, waterDensity=1000., dry=1e-9;
inline bool finite(double x){return std::isfinite(x);}
struct Cell {double h=0,mx=0,mz=0,b=0,g=0,gu=0,gv=0;}; // h m, mx/mz depth-integrated momentum m²/s; b static bed m; g kg/m²; gu/gv gas planar momentum kg/(m s)
struct Object {uint64_t id=0;double x=0,z=0,vx=0,vz=0,radius=1,displacementDepth=0,drag=0,gasDrag=0;}; // drag rates s^-1; displacement effective bathymetry displacement m
struct Reaction {uint64_t id=0;double impulseX=0,impulseZ=0,waterImpulseX=0,waterImpulseZ=0,gasImpulseX=0,gasImpulseZ=0;}; // N s added to object, not automatically applied
struct Sample {bool valid=false;double depth=0,height=0,slopeX=0,slopeZ=0,velocityX=0,velocityZ=0,gasDensity=0,gasVelocityX=0,gasVelocityZ=0,displacement=0;};
struct Counters {uint64_t tick=0,substeps=0;double injectedWaterM3=0,injectedGasKg=0;};
class Grid {
 public:
 const unsigned nx,nz;const double dx,originX,originZ;
 std::vector<Reaction> reactions;Counters counters{};
 Grid(unsigned x,unsigned z,double spacing,double ox=0,double oz=0):nx(x),nz(z),dx(spacing),originX(ox),originZ(oz){
  if(nx<2||nz<2||nx>256||nz>256||!finite(dx)||dx<.05||dx>20||!finite(ox)||!finite(oz))throw std::invalid_argument("Wakefield bounds");
  auto n=size_t(nx)*nz;cells.resize(n);work.resize(n);next.resize(n);displaced.resize(n);bedWork.resize(n);
  objects.reserve(maxObjects); reactions.reserve(maxObjects); pending.reserve(maxObjects);
 }
 Cell& at(unsigned x,unsigned z){if(x>=nx||z>=nz)throw std::out_of_range("Wakefield cell");return cells[index(x,z)];}
 const Cell& at(unsigned x,unsigned z)const{if(x>=nx||z>=nz)throw std::out_of_range("Wakefield cell");return cells[index(x,z)];}
 void clearObjects(){objects.clear();}
 bool addObject(Object o){
  if(objects.size()>=maxObjects||!validObject(o))return false;
  auto i=std::lower_bound(objects.begin(),objects.end(),o.id,[](auto a,uint64_t id){return a.id<id;});if(i!=objects.end()&&i->id==o.id)return false;objects.insert(i,o);return true;
 }
 size_t ownedBytes()const{return (cells.capacity()+work.capacity()+next.capacity())*sizeof(Cell)+(displaced.capacity()+bedWork.capacity())*sizeof(double)+objects.capacity()*sizeof(Object)+(reactions.capacity()+pending.capacity())*sizeof(Reaction);}
 double waterVolume()const{double v=0;for(auto a:cells)v+=a.h;return v*dx*dx;}
 double gasMass()const{double v=0;for(auto a:cells)v+=a.g;return v*dx*dx;}
 bool addRain(double x,double z,double volumeM3,double radius){return inject(x,z,volumeM3,radius,true);}
 bool addGas(double x,double z,double mass,double radius){return inject(x,z,mass,radius,false);}
 bool step(double dt){
  if(!finite(dt)||dt<=0||dt>.1)return false;
  for(auto c:cells)if(!valid(c))return false;
  work=cells;std::fill(bedWork.begin(),bedWork.end(),0);pending.clear();
  for(auto o:objects){pending.push_back({o.id});if(o.displacementDepth>0)visit(o.x,o.z,o.radius,[&](size_t i,double k){bedWork[i]=std::max(bedWork[i],o.displacementDepth*k);});}
  double left=dt;unsigned n=0;
  while(left>1e-13){
   if(n>=128)return false;
   // Bound all object target velocities too, because exchange occurs before flux.
   double vmax=0,omax=0;for(auto o:objects)omax=std::max(omax,std::abs(o.vx)+std::abs(o.vz));
   for(auto a:work){double ux=a.h>dry?a.mx/a.h:0,uz=a.h>dry?a.mz/a.h:0,gx=a.g>dry?a.gu/a.g:0,gz=a.g>dry?a.gv/a.g:0;
    vmax=std::max({vmax,std::abs(ux)+std::abs(uz)+2*std::sqrt(gravity*a.h),std::abs(gx)+std::abs(gz),omax+2*std::sqrt(gravity*a.h)});}
   if(!finite(vmax))return false;
   double s=std::min(left,.32*dx/std::max(vmax,1e-12));if(!finite(s)||s<1e-12)return false;
   for(unsigned j=0;j<objects.size();j++){auto o=objects[j];auto&r=pending[j];visit(o.x,o.z,o.radius,[&](size_t i,double k){auto &a=work[i];
    if(a.h>dry){double al=-std::expm1(-o.drag*k*s),du=(a.h*o.vx-a.mx)*al,dv=(a.h*o.vz-a.mz)*al;a.mx+=du;a.mz+=dv;r.waterImpulseX-=du*waterDensity*dx*dx;r.waterImpulseZ-=dv*waterDensity*dx*dx;}
    if(a.g>dry){double al=-std::expm1(-o.gasDrag*k*s),du=(a.g*o.vx-a.gu)*al,dv=(a.g*o.vz-a.gv)*al;a.gu+=du;a.gv+=dv;r.gasImpulseX-=du*dx*dx;r.gasImpulseZ-=dv*dx*dx;}
   });}
   next=work;double f=s/dx;
   // Each face visited once. Equal/opposite mass flux with mirrored wall state.
   for(unsigned z=0;z<nz;z++)for(unsigned x=0;x<=nx;x++){
    if(x==0)wall(index(0,z),true,false,f);else if(x==nx)wall(index(nx-1,z),true,true,f);else face(index(x-1,z),index(x,z),true,f);}
   for(unsigned x=0;x<nx;x++)for(unsigned z=0;z<=nz;z++){
    if(z==0)wall(index(x,0),false,false,f);else if(z==nz)wall(index(x,nz-1),false,true,f);else face(index(x,z-1),index(x,z),false,f);}
   for(auto&a:next){
    if(a.h<0&&a.h>-1e-12)a.h=0;
    if(a.g<0&&a.g>-1e-12)a.g=0;
    if(a.h<=dry){a.mx=a.mz=0;}if(a.g<=dry){a.gu=a.gv=0;}
    if(!valid(a))return false;
   }
   work.swap(next);left-=s;++n;
  }
  // Commit once all sub-steps admitted. Failure retains prior canonical state, tick, and reactions.
  cells.swap(work);displaced.swap(bedWork);for(auto&r:pending){r.impulseX=r.waterImpulseX+r.gasImpulseX;r.impulseZ=r.waterImpulseZ+r.gasImpulseZ;}
  reactions.swap(pending);++counters.tick;counters.substeps+=n;return true;
 }
 Sample sample(double x,double z)const{
  Sample out;if(!finite(x)||!finite(z)||x<originX||z<originZ||x>=originX+nx*dx||z>=originZ+nz*dx)return out;
  auto value=[&](double xp,double zp,int field){double fx=std::clamp((xp-originX)/dx-.5,0.,double(nx-1)),fz=std::clamp((zp-originZ)/dx-.5,0.,double(nz-1));unsigned i=unsigned(fx),j=unsigned(fz);unsigned k=std::min(i+1,nx-1),l=std::min(j+1,nz-1);double a=fx-i,b=fz-j;
   auto item=[&](unsigned p,unsigned q){size_t n=index(p,q);const auto&u=cells[n];switch(field){case 0:return u.h;case 1:return u.h+u.b+displaced[n];case 2:return u.mx;case 3:return u.mz;case 4:return u.g;case 5:return u.gu;case 6:return u.gv;default:return displaced[n];}};
   return (1-b)*((1-a)*item(i,j)+a*item(k,j))+b*((1-a)*item(i,l)+a*item(k,l));};
  out.valid=true;out.depth=value(x,z,0);out.height=value(x,z,1);out.slopeX=(value(x+.5*dx,z,1)-value(x-.5*dx,z,1))/dx;out.slopeZ=(value(x,z+.5*dx,1)-value(x,z-.5*dx,1))/dx;
  if(out.depth>dry){out.velocityX=value(x,z,2)/out.depth;out.velocityZ=value(x,z,3)/out.depth;}out.gasDensity=value(x,z,4);if(out.gasDensity>dry){out.gasVelocityX=value(x,z,5)/out.gasDensity;out.gasVelocityZ=value(x,z,6)/out.gasDensity;}
  out.displacement=value(x,z,7);return out;
 }
 // Canonical little-endian binary checkpoint. Cells and current displacement,
 // revision counters, object submissions and last reactions all survive reload.
 // FNV-1a integrity checksum detects corrupted content; not an authenticity signature.
 std::vector<uint8_t> checkpoint()const{
  std::vector<uint8_t> out;out.reserve(100+cells.size()*64+maxObjects*128);
  auto put=[&](uint64_t x){for(int k=0;k<8;k++)out.push_back(uint8_t(x>>(8*k)));};
  auto number=[&](double d){uint64_t v;static_assert(sizeof(double)==8);std::memcpy(&v,&d,8);put(v);};
  put(0x3156465744494752ull);put(nx);put(nz);number(dx);number(originX);number(originZ);put(counters.tick);put(counters.substeps);number(counters.injectedWaterM3);number(counters.injectedGasKg);put(objects.size());put(reactions.size());
  for(size_t i=0;i<cells.size();i++){auto a=cells[i];for(double d:{a.h,a.mx,a.mz,a.b,a.g,a.gu,a.gv,displaced[i]})number(d);}
  for(auto o:objects){put(o.id);for(double d:{o.x,o.z,o.vx,o.vz,o.radius,o.displacementDepth,o.drag,o.gasDrag})number(d);}
  for(auto r:reactions){put(r.id);for(double d:{r.impulseX,r.impulseZ,r.waterImpulseX,r.waterImpulseZ,r.gasImpulseX,r.gasImpulseZ})number(d);}
  uint64_t h=1469598103934665603ull;for(auto b:out)h=(h^b)*1099511628211ull;put(h);return out;
 }
 bool restore(const std::vector<uint8_t>&x){
  if(x.size()<104||x.size()>104+cells.size()*64+maxObjects*128)return false;
  uint64_t hash=1469598103934665603ull;for(size_t i=0;i<x.size()-8;i++)hash=(hash^x[i])*1099511628211ull;
  size_t i=0;auto get=[&](){uint64_t j=0;for(int k=0;k<8;k++)j|=uint64_t(x[i++])<<(8*k);return j;};
  auto number=[&](){uint64_t v=get();double d;std::memcpy(&d,&v,8);return d;};
  if(get()!=0x3156465744494752ull||get()!=nx||get()!=nz||number()!=dx||number()!=originX||number()!=originZ)return false;
  Counters c;c.tick=get();c.substeps=get();c.injectedWaterM3=number();c.injectedGasKg=number();auto no=get(),nr=get();
  if(no>maxObjects||nr>maxObjects||x.size()!=104+cells.size()*64+no*72+nr*56||c.tick>c.substeps||!finite(c.injectedWaterM3)||!finite(c.injectedGasKg)||c.injectedWaterM3<0||c.injectedGasKg<0)return false;
  for(size_t k=0;k<cells.size();k++){Cell a{number(),number(),number(),number(),number(),number(),number()};double d=number();if(!valid(a)||!finite(d)||d<0||d>5)return false;work[k]=a;bedWork[k]=d;}
  std::vector<Object> newObjects;newObjects.reserve(maxObjects);std::vector<Reaction> newReactions;newReactions.reserve(maxObjects);
  for(unsigned k=0;k<no;k++){Object o{get(),number(),number(),number(),number(),number(),number(),number(),number()};if(!validObject(o)||(k&&newObjects.back().id>=o.id))return false;newObjects.push_back(o);}
  for(unsigned k=0;k<nr;k++){Reaction r{get(),number(),number(),number(),number(),number(),number()};if(!r.id||(k&&newReactions.back().id>=r.id))return false;for(auto a:{r.impulseX,r.impulseZ,r.waterImpulseX,r.waterImpulseZ,r.gasImpulseX,r.gasImpulseZ})if(!finite(a))return false;if(r.impulseX!=r.waterImpulseX+r.gasImpulseX||r.impulseZ!=r.waterImpulseZ+r.gasImpulseZ)return false;newReactions.push_back(r);}
  if(get()!=hash||i!=x.size())return false;
  cells.swap(work);displaced.swap(bedWork);objects.swap(newObjects);reactions.swap(newReactions);counters=c;return true;
 }

 private:
 static constexpr unsigned maxObjects=128;
 std::vector<Cell>cells,work,next;std::vector<double>displaced,bedWork;std::vector<Object>objects;std::vector<Reaction>pending;
 size_t index(unsigned x,unsigned z)const{return size_t(z)*nx+x;}
 bool validObject(Object o)const{
  for(double v:{o.x,o.z,o.vx,o.vz,o.radius,o.displacementDepth,o.drag,o.gasDrag})if(!finite(v))return false;
  return o.id&&o.radius>=dx*.25&&o.radius<=64&&o.displacementDepth>=0&&o.displacementDepth<=5&&o.drag>=0&&o.drag<=60&&o.gasDrag>=0&&o.gasDrag<=60&&std::hypot(o.vx,o.vz)<=100;
 }
 static bool valid(Cell a){for(double x:{a.h,a.mx,a.mz,a.b,a.g,a.gu,a.gv})if(!finite(x))return false;return a.h>=0&&a.h<=100&&std::abs(a.b)<=1000&&a.g>=0&&a.g<=1e6&&std::abs(a.mx)<=1e6&&std::abs(a.mz)<=1e6&&std::abs(a.gu)<=1e8&&std::abs(a.gv)<=1e8;}
 template<class Fn>void visit(double x,double z,double rad,Fn f)const{
  if(x+rad<originX||z+rad<originZ||x-rad>=originX+nx*dx||z-rad>=originZ+nz*dx)return;
  unsigned x0=unsigned(std::clamp(std::floor((x-rad-originX)/dx),0.,double(nx-1))),x1=unsigned(std::clamp(std::floor((x+rad-originX)/dx),0.,double(nx-1)));
  unsigned z0=unsigned(std::clamp(std::floor((z-rad-originZ)/dx),0.,double(nz-1))),z1=unsigned(std::clamp(std::floor((z+rad-originZ)/dx),0.,double(nz-1)));
  for(unsigned j=z0;j<=z1;j++)for(unsigned i=x0;i<=x1;i++){double a=(originX+(i+.5)*dx-x)/rad,b=(originZ+(j+.5)*dx-z)/rad,v=1-a*a-b*b;if(v>0)f(index(i,j),v*v);}
 }
 bool inject(double x,double z,double amount,double rad,bool liquid){
  if(!finite(x)||!finite(z)||!finite(amount)||!finite(rad)||amount<0||rad<dx*.25||rad>64||amount>1e6)return false;
  double sum=0;visit(x,z,rad,[&](size_t,double w){sum+=w;});if(sum<=0)return false;
  bool ok=true;visit(x,z,rad,[&](size_t i,double w){double delta=amount*w/(sum*dx*dx);if(!valid(cells[i])||(liquid?cells[i].h+delta>100:cells[i].g+delta>1e6))ok=false;});if(!ok)return false;
  visit(x,z,rad,[&](size_t i,double w){double delta=amount*w/(sum*dx*dx);if(liquid)cells[i].h+=delta;else cells[i].g+=delta;});if(liquid)counters.injectedWaterM3+=amount;else counters.injectedGasKg+=amount;return true;
 }
 struct U{double h,mx,mz;};
 static U waterFlux(U l,U r,bool x){
  auto v=[](U a,bool x){return a.h>dry?(x?a.mx:a.mz)/a.h:0.;};double ul=v(l,x),ur=v(r,x);double pL=.5*gravity*l.h*l.h,pR=.5*gravity*r.h*r.h;double c=std::max(std::abs(ul)+std::sqrt(gravity*l.h),std::abs(ur)+std::sqrt(gravity*r.h));
  return {.5*(l.h*ul+r.h*ur-c*(r.h-l.h)),.5*(l.mx*ul+r.mx*ur+(x?pL+pR:0)-c*(r.mx-l.mx)),.5*(l.mz*ul+r.mz*ur+(x?0:pL+pR)-c*(r.mz-l.mz))};
 }
 static U hydro(Cell a,double b,double top){double h=std::max(0.,a.h+b-top),scale=a.h>dry?h/a.h:0.;return {h,a.mx*scale,a.mz*scale};}
 void face(size_t l,size_t r,bool x,double f){
  Cell a=work[l],b=work[r];double bl=a.b+bedWork[l],br=b.b+bedWork[r],top=std::max(bl,br);U A=hydro(a,bl,top),B=hydro(b,br,top),F=waterFlux(A,B,x);
  double pl=.5*gravity*(a.h*a.h-A.h*A.h),pr=.5*gravity*(b.h*b.h-B.h*B.h);
  auto &L=next[l],&R=next[r];L.h-=f*F.h;R.h+=f*F.h;L.mx-=f*(F.mx+(x?pl:0));R.mx+=f*(F.mx+(x?pr:0));L.mz-=f*(F.mz+(x?0:pl));R.mz+=f*(F.mz+(x?0:pr));
  // Conservative donor-cell areal gas transport. Upwind flux uses each outgoing
  // characteristic; opposing streams mix at bounded cell resolution. No gas pressure solve.
  double va=a.g>dry?(x?a.gu:a.gv)/a.g:0, vb=b.g>dry?(x?b.gu:b.gv)/b.g:0;
  double ap=std::max(0.,va),bm=std::min(0.,vb),gg=ap*a.g+bm*b.g,gx=ap*a.gu+bm*b.gu,gz=ap*a.gv+bm*b.gv;
  L.g-=f*gg;R.g+=f*gg;L.gu-=f*gx;R.gu+=f*gx;L.gv-=f*gz;R.gv+=f*gz;
 }
 void wall(size_t i,bool x,bool plus,double f){Cell a=work[i];U A{a.h,a.mx,a.mz},B=A;if(x)B.mx=-B.mx;else B.mz=-B.mz;U F=plus?waterFlux(A,B,x):waterFlux(B,A,x);auto &L=next[i];double s=plus?-f:f;L.h+=s*F.h;L.mx+=s*F.mx;L.mz+=s*F.mz;
  // closed gas no-through flux; remove normal wall-directed momentum in the boundary contact cell (wall impulse).
  if(x&&((plus&&a.gu>0)||(!plus&&a.gu<0)))L.gu-=a.gu*std::min(1.,f*std::abs(a.gu/std::max(dry,a.g)));
  if(!x&&((plus&&a.gv>0)||(!plus&&a.gv<0)))L.gv-=a.gv*std::min(1.,f*std::abs(a.gv/std::max(dry,a.g)));
 }
};
}
