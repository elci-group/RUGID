#pragma once
// Bounded point-source radial optical depth. V and teef_luminar::Projection
// provided by actual native renderer. This is a centre-splat opacity proxy,
// not a spectral Monte-Carlo solver.
struct LocalCubeField {
 static constexpr unsigned N=64,D=96,F=6,Q=4096;
 static constexpr float floorY=-.05f,inner=.18f;
 struct C{unsigned face;float u,v;};
 struct Tap{unsigned face,x,y;};
 V source{};float radius=0,range=0,dr=0;
 std::vector<uint16_t> prefix;
 std::array<double,N*N> omega{};
 std::array<float,65536> lut{};
 uint64_t leaves=0,wood=0,depositQ=0,storedQ=0,saturation=0,seamTaps=0,above=0,outside=0;
 bool ready=false;
 static bool finite(V p){return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z);}
 static C coord(V p){
  const float x=std::abs(p.x),y=std::abs(p.y),z=std::abs(p.z);
  if(x>=y&&x>=z)return p.x>=0?C{0,p.z/x,p.y/x}:C{1,-p.z/x,p.y/x};
  if(y>=z)return p.y>=0?C{2,p.x/y,p.z/y}:C{3,p.x/y,-p.z/y};
  return p.z>=0?C{4,-p.x/z,p.y/z}:C{5,p.x/z,p.y/z};
 }
 static V ray(unsigned f,float u,float v){
  switch(f){case 0:return{1,v,u};case 1:return{-1,v,-u};case 2:return{u,1,v};case 3:return{u,-1,-v};case 4:return{-u,v,1};default:return{u,v,-1};}
 }
 static Tap tap(C c,int x,int y){
  if(x>=0&&y>=0&&x<int(N)&&y<int(N))return{c.face,unsigned(x),unsigned(y)};
  C a=coord(ray(c.face,2*(x+.5f)/N-1,2*(y+.5f)/N-1));
  auto bin=[](float k){return unsigned(std::clamp(int((k+1)*N*.5f),0,int(N)-1));};
  return{a.face,bin(a.u),bin(a.v)};
 }
 static size_t at(Tap t,unsigned z){return ((size_t(t.face)*N+t.y)*N+t.x)*D+z;}
 static double cellOmega(unsigned x,unsigned y){
  auto a=[](double u,double v){return std::atan2(u*v,std::sqrt(1+u*u+v*v));};
  double u0=2.*x/N-1,u1=2.*(x+1)/N-1,v0=2.*y/N-1,v1=2.*(y+1)/N-1;
  return a(u1,v1)-a(u0,v1)-a(u1,v0)+a(u0,v0);
 }
 void init(V s,float r){
  if(!finite(s)||!std::isfinite(r)||r<=0||r>24||s.y<=.5f||s.y>18)throw std::range_error("local emitter domain");
  source=s;radius=r;range=std::hypot(r,s.y-floorY)+.05f;dr=range/D;ready=false;
  prefix.assign(size_t(F)*N*N*D,0);
  for(unsigned y=0;y<N;y++)for(unsigned x=0;x<N;x++)omega[y*N+x]=cellOmega(x,y);
  for(unsigned j=0;j<lut.size();j++)lut[j]=std::exp(-float(j)/Q);
  leaves=wood=depositQ=storedQ=saturation=seamTaps=above=outside=0;
 }
 bool emitted(V p) const {V q=p-source;return q.y<0&&q.x*q.x+q.z*q.z<radius*radius;}
 bool domain(V p) const {return finite(p)&&p.y>=floorY&&(p-source).length()<=range;}
 void guard(V p,float extent) const {
  if(!finite(p)||!std::isfinite(extent)||extent<0)throw std::range_error("invalid caster");
  if((p-source).length()<inner+extent)throw std::range_error("caster intersects local source guard");
 }
 void splat(V p,float projectedArea,float extinction,bool leaf){
  if(!finite(p)||!std::isfinite(projectedArea)||!std::isfinite(extinction)||projectedArea<0||extinction<0)throw std::range_error("invalid optical splat");
  if(p.y>=source.y){above++;return;}
  if(!emitted(p)){outside++;return;}
  if(!domain(p))throw std::range_error("caster outside local depth domain");
  V q=p-source;float d=q.length();if(d<inner)throw std::range_error("local caster at source");
  if(leaf)leaves++;else wood++;
  C c=coord(q);float x=(c.u+1)*N*.5f-.5f,y=(c.v+1)*N*.5f-.5f;
  int ix=int(std::floor(x)),iy=int(std::floor(y));float fx=x-ix,fy=y-iy;
  unsigned z=std::min(D-1,unsigned(d/dr));
  for(unsigned k=0;k<4;k++){
   auto a=tap(c,ix+(k&1),iy+(k>>1));seamTaps+=a.face!=c.face;
   double w=((k&1)?fx:1-fx)*((k&2)?fy:1-fy);
   double tau=double(projectedArea)*extinction*w*Q/(omega[a.y*N+a.x]*double(d)*d);
   if(!std::isfinite(tau)||tau>1e12)throw std::range_error("local tau domain");
   uint64_t dep=uint64_t(std::llround(tau));depositQ+=dep;
   auto& v=prefix[at(a,z)];uint64_t sum=uint64_t(v)+dep;unsigned store=unsigned(std::min<uint64_t>(65535,sum));
   storedQ+=store-v;saturation+=sum>65535;v=uint16_t(store);
  }
 }
 void finish(){
  for(size_t col=0;col<size_t(F)*N*N;col++)for(unsigned z=1;z<D;z++){
   auto& v=prefix[col*D+z];unsigned sum=unsigned(v)+prefix[col*D+z-1];saturation+=sum>65535;v=uint16_t(std::min(65535u,sum));
  }ready=true;
 }
 float query(V p) const {
  // Unsupported/non-emitting ray is explicitly dark, not silently unoccluded.
  if(!ready||!emitted(p)||!domain(p))return 0;
  V q=p-source;float d=q.length();if(d<inner)return 0;
  int z=int(d/dr)-1;if(z<0)return 1;z=std::min(z,int(D)-1);
  C c=coord(q);float x=(c.u+1)*N*.5f-.5f,y=(c.v+1)*N*.5f-.5f;
  int ix=int(std::floor(x)),iy=int(std::floor(y));float fx=x-ix,fy=y-iy;float out=0;
  for(unsigned k=0;k<4;k++){
   auto a=tap(c,ix+(k&1),iy+(k>>1));float w=((k&1)?fx:1-fx)*((k&2)?fy:1-fy);
   out+=w*lut[prefix[at(a,unsigned(z))]];
  }return std::clamp(out,0.f,1.f);
 }
 uint64_t bytes()const{return prefix.capacity()*sizeof(uint16_t)+sizeof(*this);}
 uint64_t hash()const{
  uint64_t h=1469598103934665603ull;for(uint16_t v:prefix){h^=v&255;h*=1099511628211ull;h^=v>>8;h*=1099511628211ull;}return h;
 }
};
