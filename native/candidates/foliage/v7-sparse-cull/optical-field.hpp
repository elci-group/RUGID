#pragma once
#include <vector>
#include <memory>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <algorithm>
// Point-light perspective sparse optical depth field. Prototype, not measured optics.
// Tile storage column-major, 16*16 columns x D, Q12 nonnegative optical depth.
struct OpticalField{
 static constexpr unsigned tile=16,Q=4096;
 static constexpr uint64_t maxBytes=64ull*1024*1024;
 struct Coord {float x,y,z;};
 V sun{},forward{},right{},up{};float ref=1,q=.35f,dz=.55f,x0=0,y0=0,z0=0;
 unsigned W=0,H=0,D=0,TW=0,TH=0;
 std::vector<std::unique_ptr<uint16_t[]>> cells;std::vector<float> lut;
 uint64_t nLeaf=0,nWood=0,overflows=0,saturations=0,occupied=0,depositQ=0,storedQ=0;
 double projectedArea=0,opticalArea=0;
 Coord project(V p)const{V d=p-sun;float z=d.dot(forward);return {d.dot(right)*ref/z,d.dot(up)*ref/z,z};}
 uint64_t tileBytes()const{return uint64_t(tile)*tile*D*sizeof(uint16_t);}
 uint64_t bytes()const{return occupied*tileBytes()+cells.capacity()*sizeof(cells[0])+lut.capacity()*sizeof(float);}
 void init(V S,V low,V hi){
  sun=S;V center=(low+hi)*.5f;forward=(center-sun).normal();right=cross(forward,Y).normal();up=cross(right,forward).normal();ref=(center-sun).length();
  float X=1e30f,Y0=1e30f,Z=1e30f,x=-1e30f,y=-1e30f,z=-1e30f;
  for(int i=0;i<8;i++){V p{(i&1)?hi.x:low.x,(i&2)?hi.y:low.y,(i&4)?hi.z:low.z};auto c=project(p);if(c.z<1||!std::isfinite(c.x)||!std::isfinite(c.y))throw std::range_error("light bounds cross projection plane");X=std::min(X,c.x);Y0=std::min(Y0,c.y);Z=std::min(Z,c.z);x=std::max(x,c.x);y=std::max(y,c.y);z=std::max(z,c.z);}
  q=.35f;dz=.55f;
  for(unsigned attempt=0;;attempt++){
   x0=std::floor(X/q)*q-2*q;y0=std::floor(Y0/q)*q-2*q;z0=std::floor(Z/dz)*dz-2*dz;
   W=unsigned(std::ceil((x-x0)/q))+3;H=unsigned(std::ceil((y-y0)/q))+3;D=unsigned(std::ceil((z-z0)/dz))+3;
   TW=(W+tile-1)/tile;TH=(H+tile-1)/tile;uint64_t count=uint64_t(TW)*TH;
   if(count*tileBytes()+count*sizeof(cells[0])+65536*sizeof(float)<=maxBytes)break;
   if(attempt==16)throw std::length_error("light volume exceeds geometry cap");q*=1.25f;dz*=1.15f;
  }
  cells.clear();cells.resize(size_t(TW)*TH);occupied=0;nLeaf=nWood=overflows=saturations=depositQ=storedQ=0;projectedArea=opticalArea=0;
  if(lut.empty()){lut.resize(65536);for(unsigned k=0;k<65536;k++)lut[k]=std::exp(-float(k)/Q);}
 }
 size_t tileidx(unsigned x,unsigned y)const{return size_t(y/tile)*TW+x/tile;}
 size_t idx(unsigned x,unsigned y,unsigned z)const{return (size_t(y%tile)*tile+x%tile)*D+z;}
 uint16_t get(unsigned x,unsigned y,unsigned z)const{auto const& p=cells[tileidx(x,y)];return p?p[idx(x,y,z)]:0;}
 // Area projected into reference plane. Largest-remainder four-way quantisation preserves total Q12 contribution.
 void splat(V p,float area,float extinction,bool leaf){
  if(leaf)nLeaf++;else nWood++;
  auto c=project(p);float x=(c.x-x0)/q-.5f,y=(c.y-y0)/q-.5f,z=(c.z-z0)/dz;
  int ix=int(std::floor(x)),iy=int(std::floor(y)),iz=int(std::floor(z));
  if(ix<0||iy<0||iz<0||ix+1>=int(W)||iy+1>=int(H)||iz>=int(D)){overflows++;return;}
  double scale=double(ref)/c.z;double A=std::max(0.,double(area)*scale*scale*(p-sun).length()/c.z),tau=A*extinction/(q*q)*Q;
  if(!std::isfinite(tau)||tau>1e9)throw std::range_error("nonfinite optical contribution");
  projectedArea+=A;opticalArea+=A*extinction;
  unsigned total=unsigned(std::llround(tau));depositQ+=total;if(!total)return;
  double fx=x-ix,fy=y-iy,w[4]={(1-fx)*(1-fy),fx*(1-fy),(1-fx)*fy,fx*fy},rem[4];unsigned d[4],base=0;
  for(unsigned j=0;j<4;j++){double v=total*w[j];d[j]=unsigned(std::floor(v));rem[j]=v-d[j];base+=d[j];}
  for(;base<total;base++){unsigned k=unsigned(std::max_element(rem,rem+4)-rem);d[k]++;rem[k]=-1;}
  for(unsigned j=0;j<4;j++)if(d[j]){unsigned X=ix+(j&1),Y0=iy+(j>>1),Z=iz;auto& c=cells[tileidx(X,Y0)];if(!c){if(bytes()+tileBytes()>maxBytes)throw std::length_error("optical arena overflow");c=std::make_unique<uint16_t[]>(size_t(tile)*tile*D);occupied++;}
   auto k=idx(X,Y0,Z);unsigned sum=unsigned(c[k])+d[j],v=std::min(65535u,sum);storedQ+=v-c[k];saturations+=sum>65535;c[k]=uint16_t(v);
  }
 }
 void finish(){for(auto& p:cells)if(p)for(unsigned c=0;c<tile*tile;c++){auto a=p.get()+size_t(c)*D;for(unsigned z=1;z<D;z++){unsigned sum=unsigned(a[z])+a[z-1];saturations+=sum>65535;a[z]=uint16_t(std::min(65535u,sum));}}}
 float query(V p)const{
  if(cells.empty())return 1;V d=p-sun;float depth=d.dot(forward);if(depth<1)return 1;auto c=project(p);
  float x=(c.x-x0)/q-.5f,y=(c.y-y0)/q-.5f,z=(c.z-z0)/dz;
  int X=int(std::floor(x)),Y0=int(std::floor(y)),Z=int(std::floor(z))-1;
  if(X<0||Y0<0||X+1>=int(W)||Y0+1>=int(H)||Z<0)return 1;Z=std::min(Z,int(D)-1);
  float fx=x-X,fy=y-Y0;uint16_t a=get(X,Y0,Z),b=get(X+1,Y0,Z),d0=get(X,Y0+1,Z),e=get(X+1,Y0+1,Z);
  if(a==b&&a==d0&&a==e)return lut[a];return std::clamp(mix(mix(lut[a],lut[b],fx),mix(lut[d0],lut[e],fx),fy),0.f,1.f);
 }
 uint64_t hash()const{uint64_t h=1469598103934665603ull;auto F=[&](uint64_t x){for(unsigned k=0;k<8;k++){h^=(x>>(8*k))&255;h*=1099511628211ull;}};F(W);F(H);F(D);
  for(size_t i=0;i<cells.size();i++)if(cells[i]){F(i);auto p=cells[i].get();for(size_t k=0;k<size_t(tile)*tile*D;k++){h^=p[k]&255;h*=1099511628211ull;h^=p[k]>>8;h*=1099511628211ull;}}return h;}
};
