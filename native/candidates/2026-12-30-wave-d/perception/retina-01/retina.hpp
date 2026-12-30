#pragma once
// RUGID Retina experimental ordinary scene perception. Deterministic sampled
// observations, not general optical reality or a model of biological vision.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <thread>
#include <vector>
#include <map>
#include <set>
#include <string>
#include <sstream>
#include <iomanip>
namespace retina {
using Bytes=std::vector<uint8_t>;
constexpr double pi=3.14159265358979323846,deg=pi/180.;
constexpr double maxRange=24.,nearClip=.015;
constexpr size_t maxBoxes=2048,maxPacket=16*1024*1024,maxLayers=4;
struct Vec{double x=0,y=0,z=0;Vec operator+(Vec v)const{return{x+v.x,y+v.y,z+v.z};}Vec operator-(Vec v)const{return{x-v.x,y-v.y,z-v.z};}Vec operator*(double n)const{return{x*n,y*n,z*n};}Vec operator/(double n)const{return (*this)*(1./n);}double dot(Vec v)const{return x*v.x+y*v.y+z*v.z;}double norm()const{return sqrt(dot(*this));}Vec unit()const{double n=norm();if(!(n>1e-10&&std::isfinite(n)))throw std::invalid_argument("zero/nonfinite direction");return (*this)/n;}};
inline Vec cross(Vec a,Vec b){return{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline bool finite(Vec v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}
struct Eye{Vec p,f,r,u;Eye(Vec P,Vec F,Vec U={0,1,0}):p(P),f(F.unit()){if(!finite(p)||!finite(U)||fabs(p.x)>100000||fabs(p.y)>100000||fabs(p.z)>100000)throw std::invalid_argument("eye");r=cross(U,f).unit();u=cross(f,r).unit();}
 Vec ray(double ax,double ay)const{return (f+r*tan(ax*deg)+u*tan(ay*deg)).unit();}
};
struct Color{uint8_t r=0,g=0,b=0;};
struct Box{uint32_t token;Vec lo,hi;Color color;double transmit=0; // integrated slab transmittance, not index of refraction
};
struct Scene{
 std::vector<Box> boxes;
 void add(Box b){if(boxes.size()>=maxBoxes||b.token==0||!finite(b.lo)||!finite(b.hi)||b.lo.x>=b.hi.x||b.lo.y>=b.hi.y||b.lo.z>=b.hi.z||!(b.transmit>=0&&b.transmit<=1))throw std::invalid_argument("box");
  if(std::any_of(boxes.begin(),boxes.end(),[&](auto x){return x.token==b.token;}))throw std::invalid_argument("duplicate surface token");boxes.push_back(b);}
};
struct Hit{double t=1e100;Vec normal{};uint32_t token=0;size_t index=0;};
inline double coord(Vec a,int k){return k==0?a.x:k==1?a.y:a.z;}
inline Vec axis(int k,double s){return{k==0?s:0.,k==1?s:0.,k==2?s:0.};}
inline bool intersect(const Box&b,Vec o,Vec d,double maxT,Hit&h){
 double a=-1e100,c=1e100;Vec n0{},n1{};
 for(int k=0;k<3;k++){double p=coord(o,k),v=coord(d,k),lo=coord(b.lo,k),hi=coord(b.hi,k);
  if(fabs(v)<1e-12){if(p<lo||p>hi)return false;continue;}
  double t=(lo-p)/v,u=(hi-p)/v;Vec n=axis(k,-1),m=axis(k,1);
  if(t>u){std::swap(t,u);std::swap(n,m);}if(t>a){a=t;n0=n;}if(u<c){c=u;n1=m;}if(a>c)return false;
 }
 double t=a>=nearClip?a:c;Vec n=a>=nearClip?n0:n1;
 if(t<nearClip||t>maxT)return false;
 h.t=t;h.normal=n;h.token=b.token;return true;
}
inline bool before(Hit a,Hit b){return a.t<b.t-1e-9||(fabs(a.t-b.t)<=1e-9&&a.token<b.token);}
struct Direction{int16_t x=0,y=0;uint8_t zone=0;};
inline const std::vector<Direction>&lattice(){
 static const auto v=[](){std::map<std::pair<int,int>,uint8_t> q;
  // Angles in integer degrees; square foveal window, graded mid/periphery.
  for(int y=-36;y<=36;y+=9)for(int x=-52;x<=52;x+=13)q[{y,x}]=2;
  for(int y=-30;y<=30;y+=6)for(int x=-30;x<=30;x+=6)if(!q.count({y,x})||q[{y,x}]>1)q[{y,x}]=1;
  for(int y=-12;y<=12;y+=2)for(int x=-12;x<=12;x+=2)q[{y,x}]=0;
  // Coarse duplicate samples inside denser windows are removed (unless
  // already on the designated fine lattice).
  std::vector<Direction> r;for(auto [p,z]:q){int y=p.first,x=p.second;if(z==2&&abs(x)<=30&&abs(y)<=30)continue;if(z==1&&abs(x)<=12&&abs(y)<=12)continue;r.push_back({int16_t(x),int16_t(y),z});}return r;}();
 return v;
}
enum Flag:uint8_t{FirstHit=1,ObservedOpaque=2,Transmitted=4,RangeEmpty=8,LayerBudget=16};
struct Sample{Direction dir;uint8_t flags=0;uint32_t first=0,observed=0,firstMM=0,observedMM=0;Color rgb{};uint8_t confidence=0;};
inline uint32_t mm(double x){return uint32_t(std::max(0.,std::round(x*1000.)));}
inline uint8_t byte(double x){return uint8_t(std::clamp(std::round(x),0.,255.));}
inline Sample senseRay(const Scene&s,const Eye&e,Direction q){
 Sample r;r.dir=q;Vec d=e.ray(q.x,q.y);std::vector<Hit> hits;hits.reserve(s.boxes.size());
 for(size_t i=0;i<s.boxes.size();i++){Hit h;if(intersect(s.boxes[i],e.p,d,maxRange,h)){h.index=i;hits.push_back(h);}}
 std::sort(hits.begin(),hits.end(),[](Hit a,Hit b){if(a.t!=b.t)return a.t<b.t;return a.token<b.token;});
 double transmission=1.,cr=0,cg=0,cb=0;unsigned count=0;
 auto add=[&](Color c,double weight,double light){cr+=c.r*weight*light;cg+=c.g*weight*light;cb+=c.b*weight*light;};
 const Vec key=Vec{-.45,.8,-.35}.unit();
 for(auto h:hits){
  if(count>=maxLayers||transmission<.08){r.flags|=LayerBudget;break;}
  const auto&b=s.boxes[h.index];double light=.58+.42*std::max(0.,h.normal.dot(key));double weight=transmission*(1-b.transmit);
  if(!count){r.first=b.token;r.firstMM=mm(h.t);r.flags|=FirstHit;}
  add(b.color,weight,light);count++;
  if(b.transmit==0){r.observed=b.token;r.observedMM=mm(h.t);r.flags|=ObservedOpaque;
   r.confidence=byte(255.*transmission*(q.zone==0?1.:q.zone==1?.68:.40));transmission=0;break;}
  r.flags|=Transmitted;transmission*=b.transmit;
  if(count==maxLayers||transmission<.08){r.flags|=LayerBudget;break;}
 }
 if(transmission>0&&!(r.flags&LayerBudget)){add({45,57,68},transmission,1.);r.flags|=RangeEmpty;}
 // If ray budget/attenuation cannot resolve a rear surface, do not disclose
 // a token or depth; residual flux is unknown, not a transparent lookup.
 r.rgb={byte(cr),byte(cg),byte(cb)};
 return r;
}
struct Frame{uint32_t tick=0;Eye eye;std::vector<Sample>samples;Frame(uint32_t t,Eye e):tick(t),eye(e){}};
inline Frame observe(const Scene&s,Eye eye,uint32_t tick,unsigned workers=1){
 if(s.boxes.size()>maxBoxes)throw std::invalid_argument("scene capacity");Frame out(tick,eye);auto&q=lattice();out.samples.resize(q.size());
 unsigned nw=std::clamp(workers,1u,8u);
 auto run=[&](unsigned j){for(size_t i=j;i<q.size();i+=nw)out.samples[i]=senseRay(s,eye,q[i]);};
 if(nw==1)run(0);else{std::vector<std::thread> ts;for(unsigned j=1;j<nw;j++)ts.emplace_back(run,j);run(0);for(auto&t:ts)t.join();}
 return out;
}
// Queries classify a caller-supplied spatial region, never a hidden object
// discovered by inspecting the world. Occluded means nearer opaque evidence;
// absence/unsampled region stays unknown. Geometry below observation threshold
// is not inferred from unrelated hidden entities.
enum class Status{Visible,Unknown,Occluded,OutOfView};
inline const char*name(Status s){switch(s){case Status::Visible:return "visible";case Status::Unknown:return "unknown";case Status::Occluded:return "occluded";default:return "out_of_view";}}
struct Query{Status status=Status::Unknown;uint8_t confidence=0;uint32_t evidence=0;double angle=0;};
inline Query queryRegion(const Frame&f,Vec point,double radiusDegrees=1.6,double depthTolerance=.12){
 Vec delta=point-f.eye.p;double dist=delta.norm();if(!(dist>nearClip&&std::isfinite(dist)&&radiusDegrees>0&&radiusDegrees<=10&&depthTolerance>=0&&depthTolerance<=2))return {};
 double z=delta.dot(f.eye.f);if(z<=0||fabs(atan2(delta.dot(f.eye.r),z)/deg)>52||fabs(atan2(delta.dot(f.eye.u),z)/deg)>36)return {Status::OutOfView,0,0,0};
 Vec d=delta/dist;const Sample*best=nullptr;double angle=radiusDegrees;
 for(auto&r:f.samples){Vec a=f.eye.ray(r.dir.x,r.dir.y);double v=acos(std::clamp(d.dot(a),-1.,1.))/deg;if(v<=angle){best=&r;angle=v;}}
 if(!best||dist>maxRange||!(best->flags&ObservedOpaque))return {};
 double depth=best->observedMM/1000.;uint8_t c=byte(double(best->confidence)*(1-.35*angle/radiusDegrees));
 if(depth<dist-depthTolerance)return {Status::Occluded,c,best->observed,angle};
 if(fabs(depth-dist)<=depthTolerance)return {Status::Visible,c,best->observed,angle};
 return {};
}
struct Observation{uint32_t token=0;unsigned count=0,central=0,filtered=0;Vec point{};Color rgb{};double confidence=0,range=0;};
inline std::vector<Observation> contextualize(const Frame&f){
 struct Acc{Observation o;double r=0,g=0,b=0;};std::map<uint32_t,Acc>a;
 for(auto&s:f.samples){if(!(s.flags&ObservedOpaque)||!s.observed||!s.confidence)continue;
  auto&x=a[s.observed];x.o.token=s.observed;x.o.count++;x.o.central+=s.dir.zone==0;x.o.filtered+=(s.flags&Transmitted)!=0;
  double range=s.observedMM/1000.;x.o.point=x.o.point+f.eye.p+f.eye.ray(s.dir.x,s.dir.y)*range;x.o.range+=range;
  x.o.confidence+=s.confidence/255.;x.r+=s.rgb.r;x.g+=s.rgb.g;x.b+=s.rgb.b;
 }
 std::vector<Observation> out;for(auto&[id,x]:a){auto o=x.o;double n=o.count;o.point=o.point/n;o.range/=n;o.confidence=o.confidence/n*std::min(1.,n/3.);o.rgb={byte(x.r/n),byte(x.g/n),byte(x.b/n)};out.push_back(o);}return out;
}
inline std::string infPacket(const Frame&f){std::ostringstream o;o<<std::fixed<<std::setprecision(5);
 o<<"{\"version\":\"retina/0.1\",\"tick\":"<<f.tick<<",\"sampled_rays\":"<<f.samples.size()<<",\"eye\":["<<f.eye.p.x<<","<<f.eye.p.y<<","<<f.eye.p.z<<"],\"observations\":[";
 bool first=true;for(auto p:contextualize(f)){if(!first)o<<',';first=false;o<<"{\"surface\":"<<p.token<<",\"samples\":"<<p.count<<",\"foveal\":"<<p.central<<",\"transmitted\":"<<p.filtered<<",\"rgb\":["<<int(p.rgb.r)<<","<<int(p.rgb.g)<<","<<int(p.rgb.b)<<"],\"observed_point_m\":["<<p.point.x<<","<<p.point.y<<","<<p.point.z<<"],\"mean_range_m\":"<<p.range<<",\"confidence\":"<<p.confidence<<"}";}
 o<<"],\"unresolved_regions\":\"unknown_without_sample_evidence\",\"coverage\":\"bounded_angular_samples\"}";return o.str();}
inline void put(Bytes&o,uint64_t v,unsigned n){for(unsigned i=0;i<n;i++)o.push_back(uint8_t(v>>(8*i)));}
inline uint64_t get(const Bytes&o,size_t&at,unsigned n){if(n>8||at>o.size()||n>o.size()-at)throw std::invalid_argument("truncated");uint64_t a=0;for(unsigned i=0;i<n;i++)a|=uint64_t(o[at++])<<(8*i);return a;}
inline uint64_t digest(const Bytes&b){uint64_t h=14695981039346656037ULL;for(uint8_t v:b){h^=v;h*=1099511628211ULL;}return h;}
inline Bytes canonical(const Frame&f){Bytes o={'R','E','T','1'};put(o,f.tick,4);put(o,f.samples.size(),2);
 static_assert(sizeof(double)==8&&std::numeric_limits<double>::is_iec559,"canonical binary64");
 for(auto v:{f.eye.p,f.eye.f,f.eye.r,f.eye.u})for(double x:{v.x,v.y,v.z}){uint64_t bits;std::memcpy(&bits,&x,8);put(o,bits,8);}
 for(auto&s:f.samples){put(o,uint16_t(s.dir.x),2);put(o,uint16_t(s.dir.y),2);put(o,s.dir.zone,1);put(o,s.flags,1);put(o,s.first,4);put(o,s.observed,4);put(o,s.firstMM,4);put(o,s.observedMM,4);o.insert(o.end(),{s.rgb.r,s.rgb.g,s.rgb.b,s.confidence});}
 return o;}
inline Frame decodeCanonical(const Bytes&b){
 if(b.size()<106||b[0]!='R'||b[1]!='E'||b[2]!='T'||b[3]!='1')throw std::invalid_argument("perception header");
 size_t at=4;auto tick=get(b,at,4),count=get(b,at,2);
 if(count!=lattice().size()||b.size()!=106+26*count)throw std::invalid_argument("perception record count");
 auto v=[&](){Vec a;for(double*x:{&a.x,&a.y,&a.z}){auto bits=get(b,at,8);std::memcpy(x,&bits,8);}if(!finite(a))throw std::invalid_argument("eye finite");return a;};
 Vec pos=v(),f=v(),r=v(),u=v();Eye e(pos,f,u);
 if(fabs(f.norm()-1)>1e-10||fabs(r.norm()-1)>1e-10||fabs(u.norm()-1)>1e-10||fabs(f.dot(r))>1e-10||fabs(r.dot(u))>1e-10||fabs(f.dot(u))>1e-10||cross(u,f).dot(r)<1-1e-10)throw std::invalid_argument("eye basis");
 e.f=f;e.r=r;e.u=u;Frame out(uint32_t(tick),e);out.samples.reserve(count);
 for(size_t i=0;i<count;i++){
  Sample s;auto signed16=[&](){int32_t a=get(b,at,2);return int16_t(a<32768?a:a-65536);};
  s.dir.x=signed16();s.dir.y=signed16();s.dir.zone=get(b,at,1);s.flags=get(b,at,1);s.first=get(b,at,4);s.observed=get(b,at,4);s.firstMM=get(b,at,4);s.observedMM=get(b,at,4);s.rgb={uint8_t(get(b,at,1)),uint8_t(get(b,at,1)),uint8_t(get(b,at,1))};s.confidence=get(b,at,1);
  auto d=lattice()[i];if(s.dir.x!=d.x||s.dir.y!=d.y||s.dir.zone!=d.zone||s.flags&~31)throw std::invalid_argument("sample direction/flags");
  bool hit=s.flags&FirstHit,opaque=s.flags&ObservedOpaque;
  if(hit!=bool(s.first)||opaque!=bool(s.observed)||(!hit&&s.firstMM)||(!opaque&&(s.observedMM||s.confidence))||(opaque&&(!hit||!s.confidence||s.observedMM<s.firstMM))||(hit&&(s.firstMM<15||s.firstMM>mm(maxRange)))||s.observedMM>mm(maxRange)||(opaque&&(s.flags&(LayerBudget|RangeEmpty))))throw std::invalid_argument("sample consistency");
  if((!hit&&s.flags!=RangeEmpty)||(opaque&&!(s.flags&Transmitted)&&(s.first!=s.observed||s.firstMM!=s.observedMM))||((s.flags&RangeEmpty)&&(s.flags&LayerBudget))||(hit&&!opaque&&!(s.flags&Transmitted)))throw std::invalid_argument("visibility consistency");
  out.samples.push_back(s);
 }
 if(at!=b.size())throw std::invalid_argument("perception tail");return out;
}
inline Bytes imageRGB(uint32_t w,uint32_t h,const Bytes&rgb){if(!w||!h||uint64_t(w)*h>maxPacket/3||uint64_t(w)*h*3!=rgb.size()||rgb.size()+12>maxPacket)throw std::invalid_argument("image dimensions");Bytes p={'R','G','B','1'};put(p,w,4);put(p,h,4);p.insert(p.end(),rgb.begin(),rgb.end());return p;}
inline Bytes imagePixels(const Bytes&p,uint32_t w,uint32_t h){if(p.size()<12||p[0]!='R'||p[1]!='G'||p[2]!='B'||p[3]!='1')throw std::invalid_argument("image");size_t n=4;if(get(p,n,4)!=w||get(p,n,4)!=h||!w||!h||uint64_t(w)*h>maxPacket/3||uint64_t(w)*h*3!=p.size()-12)throw std::invalid_argument("image geometry");return Bytes(p.begin()+12,p.end());}
// Direct RGB8 input follows the same angular sample layout for a declared
// rectilinear camera. It does not invent depth, occlusion geometry or identity
// from the photograph. Raw canonical image remains a separate exact payload.
struct PixelSample{Direction dir;uint32_t x=0,y=0;Color rgb;};
inline std::vector<PixelSample> sampleImage(const Bytes&image,uint32_t width,uint32_t height){
 auto rgb=imagePixels(image,width,height);std::vector<PixelSample> out;out.reserve(lattice().size());
 for(auto dir:lattice()){
  double x=.5*(1+tan(dir.x*deg)/tan(52*deg)),y=.5*(1-tan(dir.y*deg)/tan(36*deg));
  uint32_t ix=uint32_t(std::clamp(std::round(x*(width-1)),0.,double(width-1))),iy=uint32_t(std::clamp(std::round(y*(height-1)),0.,double(height-1)));
  size_t p=3*(size_t(iy)*width+ix);out.push_back({dir,ix,iy,{rgb[p],rgb[p+1],rgb[p+2]}});
 }return out;
}
// Canonical byte-preserving transport. Replay reconstructs exactly the
// recorded sample packet/RGB image, not unsampled world geometry. Bounded
// non-cryptographic checks for accidental corruption and wrong prior frame.
inline Bytes delta(const Bytes&base,const Bytes&next){
 if(base.size()>maxPacket||next.size()>maxPacket)throw std::invalid_argument("large payload");
 Bytes d={'R','D','T','1'};put(d,base.size(),4);put(d,next.size(),4);put(d,digest(base),8);put(d,digest(next),8);
 Bytes diff;uint32_t count=0;
 if(base.size()==next.size()){
  for(size_t i=0;i<next.size();){if(base[i]==next[i]){i++;continue;}size_t a=i;while(i<next.size()&&base[i]!=next[i])i++;put(diff,a,4);put(diff,i-a,4);diff.insert(diff.end(),next.begin()+a,next.begin()+i);count++;if(diff.size()>next.size())break;}
 }
 if(base.size()!=next.size()||diff.size()+4>=next.size()){put(d,1,1);d.insert(d.end(),next.begin(),next.end());}
 else{put(d,0,1);put(d,count,4);d.insert(d.end(),diff.begin(),diff.end());}
 return d;
}
inline Bytes applyDelta(const Bytes&base,const Bytes&d){
 if(d.size()<29||d.size()>maxPacket+64||d[0]!='R'||d[1]!='D'||d[2]!='T'||d[3]!='1')throw std::invalid_argument("delta header");
 size_t at=4;auto prev=get(d,at,4),next=get(d,at,4),bh=get(d,at,8),nh=get(d,at,8);if(prev!=base.size()||next>maxPacket||bh!=digest(base))throw std::invalid_argument("wrong base");
 auto mode=get(d,at,1);Bytes out;
 if(mode==1){if(d.size()-at!=next)throw std::invalid_argument("full size");out.assign(d.begin()+at,d.end());at=d.size();}
 else if(mode==0){if(prev!=next)throw std::invalid_argument("patch size");out=base;auto count=get(d,at,4);size_t floor=0;if(count>(d.size()-at)/9)throw std::invalid_argument("patch count");
  for(size_t j=0;j<count;j++){auto start=get(d,at,4),len=get(d,at,4);if(!len||start<floor||start>out.size()||len>out.size()-start||len>d.size()-at)throw std::invalid_argument("patch range");
   std::copy(d.begin()+at,d.begin()+at+len,out.begin()+start);at+=len;floor=start+len;}}
 else throw std::invalid_argument("delta mode");
 if(at!=d.size()||digest(out)!=nh)throw std::invalid_argument("delta integrity");return out;
}
}
