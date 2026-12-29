#pragma once
// Astral DE441 observer-table interpolation. C++17, no external runtime dependencies.
// UTC POSIX, geodetic longitude east positive, WGS84 ellipsoidal height.
// ENU unit vectors east/north/up, airless apparent (no atmospheric refraction).
#include <array>
#include <vector>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <algorithm>
#include <limits>
#include <string>
#include <iterator>
namespace astral {
constexpr double pi=3.1415926535897932384626433832795;
constexpr double radians=pi/180.0;
constexpr double AUkm=149597870.700;
struct Vec3 { double x=0,y=0,z=0; Vec3 operator+(Vec3 b) const noexcept{return{x+b.x,y+b.y,z+b.z};} Vec3 operator-(Vec3 b) const noexcept{return{x-b.x,y-b.y,z-b.z};} Vec3 operator*(double d)const noexcept{return{x*d,y*d,z*d};} };
inline double dot(Vec3 a,Vec3 b)noexcept{return a.x*b.x+a.y*b.y+a.z*b.z;}
inline double length(Vec3 a)noexcept{return std::sqrt(dot(a,a));}
inline Vec3 unit(Vec3 a)noexcept{double l=length(a);return l>0?a*(1/l):Vec3{};}
inline bool finite(Vec3 v)noexcept{return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}
inline double clamp01(double v)noexcept{return std::max(0.,std::min(1.,v));}
struct Body{Vec3 enu; double distanceKm=0,angularRadiusRad=0;};
struct Observation{bool valid=false; Body sun,moon; double lunarIlluminatedFraction=0;};
struct Sample{Vec3 sunKm,moonKm;double moonIllum=0;};
namespace detail {
inline uint32_t u32(const uint8_t*p) noexcept{return uint32_t(p[0])|uint32_t(p[1])<<8|uint32_t(p[2])<<16|uint32_t(p[3])<<24;}
inline uint64_t u64(const uint8_t*p) noexcept{return uint64_t(u32(p))|uint64_t(u32(p+4))<<32;}
inline double f64(const uint8_t*p) noexcept{uint64_t u=u64(p);double d;std::memcpy(&d,&u,8);return d;}
inline uint64_t fnv1a(const uint8_t*p,std::size_t n) noexcept{uint64_t h=14695981039346656037ULL;for(std::size_t i=0;i<n;++i){h^=p[i];h*=1099511628211ULL;}return h;}
inline double cubic(double p0,double p1,double p2,double p3,double f)noexcept{
 // Catmull-Rom central finite-difference slopes over an exactly uniform UTC time grid.
 return p1+.5*f*((p2-p0)+f*((2*p0-5*p1+4*p2-p3)+f*(3*p1-3*p2+p3-p0)));
}
inline Vec3 cubic(Vec3 a,Vec3 b,Vec3 c,Vec3 d,double f)noexcept{return{cubic(a.x,b.x,c.x,d.x,f),cubic(a.y,b.y,c.y,d.y,f),cubic(a.z,b.z,c.z,d.z,f)};}
}
class Ephemeris{
 double start_=0,step_=0;std::vector<Sample> samples_;
public:
 bool ready()const noexcept{return samples_.size()>=4;}
 double startUtc()const noexcept{return ready()?start_:0;}
 double endUtc()const noexcept{return ready()?start_+step_*double(samples_.size()-1):0;}
 std::size_t count()const noexcept{return samples_.size();}
 std::size_t residentBytes()const noexcept{return sizeof(*this)+samples_.capacity()*sizeof(Sample);}
 // Transactional loader: malformed file leaves previous valid table untouched.
 // file envelope: ASDE4411, u32 version=1, u32 n, f64 startUTC, f64 stepSec, u64 FNV-1a(payload)
 // 7 f64s per row: Sun xyz km, Moon xyz km, lunar geocentric illuminated fraction.
 bool fromBytes(const uint8_t*p,std::size_t n){
  if(!p||n<40||std::memcmp(p,"ASDE4411",8)!=0||detail::u32(p+8)!=1)return false;
  auto cnt=detail::u32(p+12);
  if(cnt<4||cnt>200000u||n!=40+std::size_t(cnt)*56||detail::fnv1a(p+40,n-40)!=detail::u64(p+32))return false;
  double start=detail::f64(p+16),step=detail::f64(p+24);
  if(!std::isfinite(start)||!std::isfinite(step)||step<60||step>86400||!std::isfinite(start+step*(cnt-1))||std::abs(start)>1e11)return false;
  std::vector<Sample> s;s.reserve(cnt);
  for(uint32_t i=0;i<cnt;++i){
   auto q=p+40+i*56;Sample v{{detail::f64(q),detail::f64(q+8),detail::f64(q+16)},{detail::f64(q+24),detail::f64(q+32),detail::f64(q+40)},detail::f64(q+48)};
   double sd=length(v.sunKm),md=length(v.moonKm);
   if(!finite(v.sunKm)||!finite(v.moonKm)||!std::isfinite(v.moonIllum)||v.moonIllum<0||v.moonIllum>1||sd<1.4e8||sd>1.6e8||md<330000||md>440000)return false;
   s.push_back(v);
  }
  start_=start;step_=step;samples_.swap(s);return true;
 }
 bool load(const std::string& path){
  std::ifstream f(path,std::ios::binary|std::ios::ate);if(!f)return false;
  auto n=f.tellg();if(n<40||n>11200040)return false;std::vector<uint8_t> b(static_cast<std::size_t>(n));
  f.seekg(0);if(!f.read(reinterpret_cast<char*>(b.data()),n))return false;return fromBytes(b.data(),b.size());
 }
 bool interpolate(double t,Sample& result) const noexcept {
  if(!ready()||!std::isfinite(t)||t<startUtc()||t>endUtc())return false;
  double u=(t-start_)/step_;auto end=samples_.size()-1;
  std::size_t k=std::min(end-1,static_cast<std::size_t>(u));double f=u-k;
  // Endpoint ghost controls by quadratic extension provide one-sided second-order slopes.
  Sample a=k?samples_[k-1]:Sample{samples_[0].sunKm*3-samples_[1].sunKm*3+samples_[2].sunKm,samples_[0].moonKm*3-samples_[1].moonKm*3+samples_[2].moonKm,3*samples_[0].moonIllum-3*samples_[1].moonIllum+samples_[2].moonIllum};
  Sample b=samples_[k],c=samples_[k+1];
  Sample d=k+2<=end?samples_[k+2]:Sample{samples_[end].sunKm*3-samples_[end-1].sunKm*3+samples_[end-2].sunKm,samples_[end].moonKm*3-samples_[end-1].moonKm*3+samples_[end-2].moonKm,3*samples_[end].moonIllum-3*samples_[end-1].moonIllum+samples_[end-2].moonIllum};
  result={detail::cubic(a.sunKm,b.sunKm,c.sunKm,d.sunKm,f),detail::cubic(a.moonKm,b.moonKm,c.moonKm,d.moonKm,f),clamp01(detail::cubic(a.moonIllum,b.moonIllum,c.moonIllum,d.moonIllum,f))};
  return true;
 }
};
// IAU-compatible mean sidereal polynomial, 4 dominant nutation terms for
// equation of equinoxes; UTC approximates UT1 (explicit optional caller-provided seconds).
// Earth orientation and polar motion are approximate, not IERS precision.
inline double greenwichApparentSiderealRad(double utc,double dut1Seconds=0)noexcept{
 double D=(utc+dut1Seconds)/86400.0+2440587.5-2451545.0,T=D/36525.0;
 double gmst=280.46061837+360.98564736629*D+0.000387933*T*T-T*T*T/38710000.0;
 double omega=(125.04-1934.136*T)*radians,L=(280.47+36000.77*T)*radians,Lm=(218.3165+481267.8813*T)*radians;
 double dp=(-17.20*std::sin(omega)-1.32*std::sin(2*L)-.23*std::sin(2*Lm)+.21*std::sin(2*omega))/3600.;
 double eps=(23.439291-.0130042*T)*radians;
 double g=std::fmod(gmst+dp*std::cos(eps),360.);return (g<0?g+360:g)*radians;
}
inline Observation observe(const Ephemeris& eph,double unixUtcSeconds,double latitudeDeg,double longitudeDeg,double elevationM=0,double dut1Seconds=0)noexcept{
 Observation o;Sample s;
 if(!std::isfinite(latitudeDeg)||std::abs(latitudeDeg)>90||!std::isfinite(longitudeDeg)||std::abs(longitudeDeg)>180||!std::isfinite(elevationM)||elevationM<-500||elevationM>100000||!std::isfinite(dut1Seconds)||std::abs(dut1Seconds)>1||!eph.interpolate(unixUtcSeconds,s))return o;
 const double phi=latitudeDeg*radians,lst=greenwichApparentSiderealRad(unixUtcSeconds,dut1Seconds)+longitudeDeg*radians;
 double cp=std::cos(phi),sp=std::sin(phi),ct=std::cos(lst),st=std::sin(lst);
 Vec3 east{-st,ct,0},north{-sp*ct,-sp*st,cp},up{cp*ct,cp*st,sp};
 // WGS84 ellipsoidal geodetic observer position in apparent-equatorial-of-date axes.
 constexpr double a=6378.137,e2=0.0066943799901413165;
 double N=a/std::sqrt(1-e2*sp*sp),h=elevationM*.001;
 Vec3 r{(N+h)*cp*ct,(N+h)*cp*st,(N*(1-e2)+h)*sp};
 // First-order diurnal aberration due to Earth spin in equatorial frame.
 Vec3 beta{-r.y*7.2921150e-5/299792.458,r.x*7.2921150e-5/299792.458,0};
 auto body=[&](Vec3 geocentric,double radius){
  Vec3 top=geocentric-r;double d=length(top);Vec3 u=top*(1/d);
  u=unit(u+beta-u*dot(u,beta));
  return Body{{dot(u,east),dot(u,north),dot(u,up)},d,std::asin(std::min(1.,radius/d))};
 };
 o.sun=body(s.sunKm,695700.);o.moon=body(s.moonKm,1737.4);
 // Use directly interpolated JPL geocentric fraction, plus the geometric change
 // from Earth centre to actual observer viewed from the Moon (phase parallax).
 Vec3 ms=unit(s.sunKm-s.moonKm),mg=unit(s.moonKm*(-1)),mt=unit(r-s.moonKm);
 o.lunarIlluminatedFraction=clamp01(s.moonIllum+0.5*dot(ms,mt-mg));o.valid=true;return o;
}
} // namespace astral
