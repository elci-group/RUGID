#pragma once
// Opt-in native astronomical sky pass. Independent of scene geometry and input state.
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>
#include <vector>
#include <unordered_set>
#ifdef ASTRAL_USE_ERFA
#include "astral-star-erfa.hpp"
#endif
namespace astral_native {
constexpr double Pi=3.1415926535897932384626433832795, Rad=Pi/180., Asec=Rad/3600.;
struct Vec {
 double x=0,y=0,z=0;
 Vec operator+(Vec o)const{return{x+o.x,y+o.y,z+o.z};}Vec operator-(Vec o)const{return{x-o.x,y-o.y,z-o.z};}Vec operator*(double k)const{return{x*k,y*k,z*k};}Vec operator/(double k)const{return *this*(1/k);}
};
inline double dot(Vec a,Vec b){return a.x*b.x+a.y*b.y+a.z*b.z;}inline Vec cross(Vec a,Vec b){return{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}inline double norm(Vec a){return std::sqrt(dot(a,a));}inline Vec unit(Vec a){double n=norm(a);return n>0?a/n:Vec{};}inline bool finite(Vec a){return std::isfinite(a.x)&&std::isfinite(a.y)&&std::isfinite(a.z);}inline double bound(double a,double lo=0,double hi=1){return std::max(lo,std::min(hi,a));}inline double smooth(double a,double lo,double hi){double b=bound((a-lo)/(hi-lo));return b*b*(3-2*b);}inline double wrap(double a){a=std::fmod(a,2*Pi);return a<0?a+2*Pi:a;}
struct Star {uint32_t id=0; double ra=0,dec=0,mag=0,bv=.65,pmra=0,pmdec=0,epoch=1991.25;bool hasBV=false,hasPM=false;};
struct Catalogue {
 std::vector<Star> stars;size_t missingBV=0,missingPM=0;
 static bool num(const std::string&s,double& v){if(s.empty())return false;try{size_t i=0;v=std::stod(s,&i);return i==s.size()&&std::isfinite(v);}catch(...){return false;}}
 bool load(const std::string& path){
  std::ifstream f(path);std::string line;Catalogue tmp;std::unordered_set<uint32_t> seen;
  if(!std::getline(f,line))return false;if(!line.empty()&&line.back()=='\r')line.pop_back();if(line!="id,ra_deg,dec_deg,mag,bv,pmra_masyr,pmdec_masyr,epoch")return false;
  while(std::getline(f,line)){if(line.size()>512||tmp.stars.size()>=50000)return false;if(!line.empty()&&line.back()=='\r')line.pop_back();std::array<std::string,8> k{};size_t n=0,pos=0;
   for(size_t i=0;i<=line.size();++i)if(i==line.size()||line[i]==','){if(n>=8)return false;k[n++]=line.substr(pos,i-pos);pos=i+1;}if(n!=8)return false;
   Star a;double id,rd,dd;if(!num(k[0],id)||id!=std::floor(id)||id<1||id>4294967295.||!num(k[1],rd)||rd<0||rd>=360||!num(k[2],dd)||dd<-90||dd>90||!num(k[3],a.mag)||a.mag<-30||a.mag>30||!num(k[7],a.epoch)||a.epoch<1800||a.epoch>2200)return false;
   a.id=uint32_t(id);a.ra=rd*Rad;a.dec=dd*Rad;if(!seen.insert(a.id).second)return false;
   if(!k[4].empty()){if(!num(k[4],a.bv)||std::abs(a.bv)>20)return false;a.hasBV=true;}else ++tmp.missingBV;
   if(!k[5].empty()&&!k[6].empty()){if(!num(k[5],a.pmra)||!num(k[6],a.pmdec)||std::abs(a.pmra)>1e7||std::abs(a.pmdec)>1e7)return false;a.hasPM=true;}else{if((!k[5].empty()&&!num(k[5],a.pmra))||(!k[6].empty()&&!num(k[6],a.pmdec)))return false;a.pmra=a.pmdec=0;++tmp.missingPM;}
   tmp.stars.push_back(a);
  }
  if(!f.eof()||tmp.stars.empty())return false;*this=std::move(tmp);return true;
 }
};
struct Body {Vec enu{};double angularRadiusRad=0;};
// ENU is expressed in metres for sources, unit vectors for celestial positions. RUGID frame (x,y,z)=(east,up,-north).
struct SkyEmitter {Vec worldENU_m{};double upwardLumens=0,warmRatio=.65;};
struct SkyState {
 bool enabled=false;double unixUtcSeconds=0,latitudeDeg=51.55,longitudeDeg=-.075,observerAltitudeM=0;
 Body sun{},moon{};double lunarIlluminatedFraction=0;
 double aerosolOpticalDepth=.18,nightSkyMultiplier=1,skyglowScale=10;
 double moonGlowScale=18;std::vector<SkyEmitter> emitters;
};
struct Stats {bool applied=false,apparentERFA=false;size_t catalogue=0,aboveHorizon=0,projected=0,drawnStars=0,backgroundPixels=0,starPixelWrites=0,moonPixels=0,sunPixels=0,depthBlocked=0,workspaceBytes=0;double localSkyglowZenith=0,localSkyglowEast=0,localSkyglowWest=0,moonPhaseGeometry=0,moonLitSampleFraction=0;Vec moonENU{},sunENU{};};
inline double julian(double sec){return sec/86400.+2440587.5;}
inline double gmst(double jd){double t=(jd-2451545.)/36525.;return wrap((280.46061837+360.98564736629*(jd-2451545.)+.000387933*t*t-t*t*t/38710000.)*Rad);}
// ICRS axes near J2000, catalogue epoch governs proper motion only. Mean-of-date IAU 1976 precession approximation;
// UT1 approximated by UTC. No nutation, aberration or star parallax; consumer must not describe these as full apparent coordinates.
struct Observer {
 double jd=0,year=0,slat=0,clat=0,sL=0,cL=0,sz=0,cz=0,st=0,ct=0,sZ=0,cZ=0;
 Observer(double sec,double lat,double lon){jd=julian(sec);year=2000+(jd-2451545.)/365.25;double T=(jd-2451545.)/36525.;double z=(2306.2181*T+.30188*T*T+.017998*T*T*T)*Asec,th=(2004.3109*T-.42665*T*T-.041833*T*T*T)*Asec,Z=(2306.2181*T+1.09468*T*T+.018203*T*T*T)*Asec;sz=std::sin(z);cz=std::cos(z);st=std::sin(th);ct=std::cos(th);sZ=std::sin(Z);cZ=std::cos(Z);slat=std::sin(lat*Rad);clat=std::cos(lat*Rad);double L=gmst(jd)+lon*Rad;sL=std::sin(L);cL=std::cos(L);}
 Vec transform(const Star& a)const{
  double sr=std::sin(a.ra),cr=std::cos(a.ra),sd=std::sin(a.dec),cd=std::cos(a.dec);Vec p{cd*cr,cd*sr,sd};double k=(year-a.epoch)*Asec/1000.;
  p=unit(p+Vec{-sr,cr,0}*(a.pmra*k)+Vec{-sd*cr,-sd*sr,cd}*(a.pmdec*k)); // µRA includes cosδ
  double qx=cz*p.x-sz*p.y,qy=sz*p.x+cz*p.y,qz=p.z;
  double bx=ct*qx-st*qz,by=qy,bz=st*qx+ct*qz;double X=cZ*bx-sZ*by,Y=sZ*bx+cZ*by;
  double meridian=cL*X+sL*Y;return unit({-sL*X+cL*Y,clat*bz-slat*meridian,slat*bz+clat*meridian});
 }
};
inline double airMass(double up){double alt=std::asin(bound(up,-1,1))/Rad;return alt>0?1./(std::sin(alt*Rad)+.50572*std::pow(alt+6.07995,-1.6364)):38.;}
// Skyglow: angular light source lobe and physically motivated inverse-square proxy. No photometric claim; upward lumens must be supplied
// by actual scene emitter/reflectance estimates, not substituted with direct surface irradiance. Angular field independent of star positions.
struct Pollution {
 static constexpr size_t N=128;std::array<double,N> cool{},warm{};double coolMean=0,warmMean=0;
 bool build(const SkyState&s,Vec eye){if(s.emitters.size()>4096)return false;for(auto e:s.emitters){if(!finite(e.worldENU_m)||!std::isfinite(e.upwardLumens)||e.upwardLumens<0||e.upwardLumens>1e9||!std::isfinite(e.warmRatio)||e.warmRatio<0||e.warmRatio>1)return false;if(e.upwardLumens==0)continue;Vec d=e.worldENU_m-eye;double dist=std::hypot(d.x,d.y);double weight=s.skyglowScale*e.upwardLumens/(625.+dist*dist+d.z*d.z);double az=dist>1e-5?std::atan2(d.x,d.y):0.;for(size_t j=0;j<N;++j){double off=double(j)*2*Pi/N-az;double k=dist>1e-5?(.10+.90*std::exp(3.5*(std::cos(off)-1))):1.;warm[j]+=weight*e.warmRatio*k;cool[j]+=weight*(1-e.warmRatio)*k;}}for(size_t j=0;j<N;++j){coolMean+=cool[j]/N;warmMean+=warm[j]/N;}return true;}
 std::array<double,2> sample(Vec d)const{double a=wrap(std::atan2(d.x,d.y))*N/(2*Pi);size_t i=size_t(a)%N,j=(i+1)%N;double t=a-std::floor(a);double h=.12+.88*std::exp(-3.4*std::max(0.,d.z));double aniso=std::pow(std::hypot(d.x,d.y),.75);return{h*(aniso*(warm[i]*(1-t)+warm[j]*t)+(1-aniso)*warmMean),h*(aniso*(cool[i]*(1-t)+cool[j]*t)+(1-aniso)*coolMean)};}
};
inline bool valid(const SkyState&s){auto body=[](Body b){return finite(b.enu)&&std::abs(norm(b.enu)-1)<1e-4&&std::isfinite(b.angularRadiusRad)&&b.angularRadiusRad>0&&b.angularRadiusRad<.03;};return std::isfinite(s.unixUtcSeconds)&&s.unixUtcSeconds>946684800.-100*31557600.&&s.unixUtcSeconds<946684800.+100*31557600.&&std::isfinite(s.latitudeDeg)&&std::abs(s.latitudeDeg)<=90&&std::isfinite(s.longitudeDeg)&&std::abs(s.longitudeDeg)<=180&&std::isfinite(s.observerAltitudeM)&&s.observerAltitudeM>=-500&&s.observerAltitudeM<=100000&&body(s.sun)&&body(s.moon)&&std::isfinite(s.lunarIlluminatedFraction)&&s.lunarIlluminatedFraction>=0&&s.lunarIlluminatedFraction<=1&&std::isfinite(s.aerosolOpticalDepth)&&s.aerosolOpticalDepth>=0&&s.aerosolOpticalDepth<=1&&std::isfinite(s.nightSkyMultiplier)&&s.nightSkyMultiplier>=0&&s.nightSkyMultiplier<=20&&std::isfinite(s.skyglowScale)&&s.skyglowScale>=0&&s.skyglowScale<=100&&std::isfinite(s.moonGlowScale)&&s.moonGlowScale>=0&&s.moonGlowScale<=100;}
struct Atmosphere {
 const SkyState& s;Pollution p;double sunAlt,day,twilight,moonBright;
 Atmosphere(const SkyState& q,Vec eye):s(q),sunAlt(std::asin(bound(s.sun.enu.z,-1,1))/Rad),day(smooth(sunAlt,-7,5)),twilight(smooth(sunAlt,-18,-4)),moonBright(s.moonGlowScale*s.lunarIlluminatedFraction*std::pow(std::max(0.,s.moon.enu.z),.45)) {(void)eye;}
 double relative(Vec d)const{auto c=p.sample(d);double moon=moonBright*(.25+.75*std::exp(4*(dot(d,s.moon.enu)-1)));double solar=twilight*twilight*1000+day*45000;return std::max(1.,s.nightSkyMultiplier+c[0]+c[1]+moon+solar);}
 double limit(Vec d)const{return 6.7-1.25*std::log10(relative(d));}
 double extinguish(Vec d)const{return s.aerosolOpticalDepth*1.085736*airMass(d.z);}
 Vec radiance(Vec d)const{
  if(d.z<0){double w=std::exp(6*d.z);return Vec{.004,.0045,.006}*(.35+.65*w)+Vec{.08,.10,.13}*(day*(.4+.6*w));}
  double h=std::exp(-3.2*d.z);auto l=p.sample(d);double toward=bound((1+dot(d,s.sun.enu))/2);double halo=std::pow(toward,14);
  Vec q=Vec{.00055,.00082,.00155}*(s.nightSkyMultiplier*(1+.65*h));
  q=q+Vec{.00095,.00057,.00026}*l[0]+Vec{.00056,.00072,.00105}*l[1];
  q=q+Vec{.00056,.00065,.00082}*(moonBright*(.22+.78*std::exp(4*(dot(d,s.moon.enu)-1))));
  q=q+Vec{.018,.025,.055}*(twilight*(1+.4*h))+Vec{.21,.082,.019}*(twilight*twilight*h*halo)+Vec{.10,.23,.45}*(day*(.55+.45*h))+Vec{.31,.25,.13}*(day*halo);
  return q;
 }
};
inline uint8_t channel(double v){v=bound(v);return uint8_t(std::lround(255*(v<=.0031308?12.92*v:1.055*std::pow(v,1/2.4)-.055)));}
inline const std::array<uint8_t,65536>& encodeTable(){static const auto t=[](){std::array<uint8_t,65536>a{};for(size_t i=0;i<a.size();++i)a[i]=channel(i/65535.);return a;}();return t;}
inline uint8_t quick(double v){return encodeTable()[size_t(bound(v)*65535+.5)];}
inline uint32_t encode(Vec c){return uint32_t(quick(c.x))|uint32_t(quick(c.y))<<8|uint32_t(quick(c.z))<<16|0xff000000u;}
inline Vec decode(uint32_t p){auto D=[](double x){x/=255;return x<=.04045?x/12.92:std::pow((x+.055)/1.055,2.4);};return{D(p&255),D((p>>8)&255),D((p>>16)&255)};}
inline Vec starColor(double bv){ // monotone blackbody B-V approximation, bounded neutral fallback for missing colour
 bv=bound(bv,-.35,2.2);double T=4600*(1/(.92*bv+1.7)+1/(.92*bv+.62));double t=bound((T-3000)/9000);if(T<6500){double f=bound((T-3000)/3500);return {1,.63+.37*f,.35+.65*f};}return {.68+.32*(1-t),.79+.21*(1-t),1};
}
struct Camera {Vec eye{},forward{},right{},up{};double focus=0,cx=0,cy=0;Vec ray(double x,double y)const{return unit(forward+right*((x-cx)/focus)+up*((cy-y)/focus));}bool project(Vec d,double& x,double&y)const{double z=dot(d,forward);if(z<=1e-5)return false;x=cx+focus*dot(d,right)/z;y=cy-focus*dot(d,up)/z;return true;}};
template<class V> inline Vec worldENU(V p){return{double(p.x),-double(p.z),double(p.y)};}
// Template adapter retains native Frame image/depth and GPU lens alpha handoff. Must run after legacy background clear,
// before world raster. OFF returns without reading catalogue or touching framebuffer/depth; invalid input fails closed.
template<class Frame> Stats render(Frame&f,const Catalogue&catalogue,const SkyState&s){
 Stats out{};if(!s.enabled||!valid(s)||catalogue.stars.empty()||catalogue.stars.size()>50000||f.width<=0||f.height<=0||f.width>7680||f.height>4320||!(f.focus>0)||!std::isfinite(f.focus)||f.image.size()!=size_t(f.width)*f.height||f.depth.size()!=f.image.size())return out;
 Camera c{worldENU(f.eye),worldENU(f.forward),worldENU(f.right),worldENU(f.up),double(f.focus),double(f.cx),double(f.cy)};if(!finite(c.eye)||std::abs(norm(c.forward)-1)>1e-3||std::abs(norm(c.right)-1)>1e-3||std::abs(norm(c.up)-1)>1e-3||std::abs(dot(c.forward,c.right))>1e-3||std::abs(dot(c.forward,c.up))>1e-3||std::abs(dot(c.right,c.up))>1e-3)return out;
 Atmosphere a(s,c.eye);if(!a.p.build(s,c.eye))return out;
#ifdef ASTRAL_USE_ERFA
 astral_erfa::Observer apparent(s.unixUtcSeconds,s.latitudeDeg,s.longitudeDeg,s.observerAltitudeM);if(!apparent.valid())return out;out.apparentERFA=true;
#endif
 out.applied=true;out.catalogue=catalogue.stars.size();out.sunENU=s.sun.enu;out.moonENU=s.moon.enu;out.moonPhaseGeometry=.5*(1-dot(s.sun.enu,s.moon.enu));
 auto skyP=[&](Vec d){auto z=a.p.sample(unit(d));return z[0]+z[1];};out.localSkyglowZenith=skyP({0,0,1});out.localSkyglowEast=skyP({1,0,.2});out.localSkyglowWest=skyP({-1,0,.2});
 // Integer bilinear interpolation in 16-bit linear radiance, one angular sample per 16x16 block.
 // No full-screen scratch; the native Frame image and depth are the only full-resolution arrays.
 constexpr int step=16;struct L16{int r,g,b;};int nx=(f.width+step-1)/step+1,ny=(f.height+step-1)/step+1;std::vector<L16> tile(size_t(nx)*ny);out.workspaceBytes=tile.capacity()*sizeof(L16)+sizeof(a)+sizeof(out);
 auto quant=[](double v){return int(bound(v)*65535+.5);};
 for(int y=0;y<ny;++y)for(int x=0;x<nx;++x){Vec v=a.radiance(c.ray(x*step+.5,y*step+.5));tile[size_t(y)*nx+x]={quant(v.x),quant(v.y),quant(v.z)};}
 const auto& lut=encodeTable();
 for(int y=0;y<f.height;++y){int iy=y>>4,fy=y&15;auto p=&tile[size_t(iy)*nx];auto q=p+nx;auto lerp16=[&](int x){return L16{(p[x].r*(16-fy)+q[x].r*fy+8)>>4,(p[x].g*(16-fy)+q[x].g*fy+8)>>4,(p[x].b*(16-fy)+q[x].b*fy+8)>>4};};L16 A=lerp16(0);
  for(int ix=0,x=0;x<f.width;++ix){L16 B=lerp16(ix+1);int r=(A.r<<4)+8,g=(A.g<<4)+8,b=(A.b<<4)+8;int dr=B.r-A.r,dg=B.g-A.g,db=B.b-A.b;int limit=std::min(f.width,x+16);size_t i=size_t(y)*f.width+x;
   for(;x<limit;++x,++i,r+=dr,g+=dg,b+=db){if(f.depth[i]!=0){++out.depthBlocked;continue;}uint32_t col=uint32_t(lut[size_t(r>>4)])|(uint32_t(lut[size_t(g>>4)])<<8)|(uint32_t(lut[size_t(b>>4)])<<16)|0xff000000u;f.image[i]=f.scenePixel(col);++out.backgroundPixels;}A=B;
  }
 }

 Observer obs(s.unixUtcSeconds,s.latitudeDeg,s.longitudeDeg);
 // Catalogue photometric flux; attenuation/visibility does not alter position. PSF resolves as continuous subpixel kernel.
 for(const Star&st:catalogue.stars){Vec d;
#ifdef ASTRAL_USE_ERFA
  astral_erfa::ENU apparentDirection{};if(!apparent.transform({st.ra,st.dec,st.pmra,st.pmdec,st.epoch},apparentDirection))continue;d={apparentDirection.e,apparentDirection.n,apparentDirection.u};
#else
  d=obs.transform(st);
#endif
  if(d.z<=0)continue;++out.aboveHorizon;double x,y;if(!c.project(d,x,y)||x<-5||x>f.width+5||y<-5||y>f.height+5)continue;++out.projected;
  double m=st.mag+a.extinguish(d);double visibility=1-smooth(m,a.limit(d)-.65,a.limit(d)+.25);if(visibility<=0)continue;double flux=.92*std::pow(10.,-.4*m)*visibility;Vec col=starColor(st.hasBV?st.bv:.65);double sigma=std::max(.56,c.focus*.00022);int rad=int(std::ceil(3*sigma));double sum=0;for(int yy=int(std::floor(y))-rad;yy<=int(std::floor(y))+rad;++yy)for(int xx=int(std::floor(x))-rad;xx<=int(std::floor(x))+rad;++xx){double dx=xx+.5-x,dy=yy+.5-y;sum+=std::exp(-(dx*dx+dy*dy)/(2*sigma*sigma));}bool drawn=false;
  for(int yy=int(std::floor(y))-rad;yy<=int(std::floor(y))+rad;++yy)for(int xx=int(std::floor(x))-rad;xx<=int(std::floor(x))+rad;++xx){if(xx<0||xx>=f.width||yy<0||yy>=f.height)continue;size_t q=size_t(yy)*f.width+xx;if(f.depth[q]!=0){++out.depthBlocked;continue;}double dx=xx+.5-x,dy=yy+.5-y;double e=flux*std::exp(-(dx*dx+dy*dy)/(2*sigma*sigma))/sum;if(e<1e-6)continue;uint32_t before=f.image[q];uint32_t after=f.scenePixel(encode(decode(before)+col*e));if(after!=before){f.image[q]=after;++out.starPixelWrites;drawn=true;}}
  if(drawn)++out.drawnStars;
 }
 auto disk=[&](Body body,bool lunar){double x,y;if(body.enu.z<-std::sin(body.angularRadiusRad)||!c.project(body.enu,x,y))return;double d=dot(body.enu,c.forward);double extent=c.focus*std::tan(body.angularRadiusRad)/(d*d)+3;if(extent>300)return;int x0=std::max(0,int(std::floor(x-extent))),x1=std::min(f.width-1,int(std::ceil(x+extent))),y0=std::max(0,int(std::floor(y-extent))),y1=std::min(f.height-1,int(std::ceil(y+extent)));double sinR=std::sin(body.angularRadiusRad);size_t lit=0,total=0;
  for(int yy=y0;yy<=y1;++yy)for(int xx=x0;xx<=x1;++xx){size_t q=size_t(yy)*f.width+xx;if(f.depth[q]!=0){++out.depthBlocked;continue;}Vec ray=c.ray(xx+.5,yy+.5);if(ray.z<0)continue;double co=dot(ray,body.enu);if(co<=0)continue;Vec tangent=ray-body.enu*co;double r=norm(tangent)/sinR;double pxAngular=std::max(.1,d*d)/(c.focus*sinR);double coverage=bound((1-r)/pxAngular+.5);if(coverage<=0)continue;Vec col;
   if(lunar){Vec normal=tangent/sinR-body.enu*std::sqrt(std::max(0.,1-r*r));double lambert=std::max(0.,dot(normal,s.sun.enu));double transit=std::exp(-s.aerosolOpticalDepth*airMass(std::max(.001,ray.z)));col=Vec{.63,.60,.55}*(.004+lambert*.90)*(.45+.55*transit);if(r<1){++total;if(lambert>0)++lit;}++out.moonPixels;}
   else{double limb=.64+.36*std::sqrt(std::max(0.,1-r*r));col=Vec{1,.92,.72}*limb;++out.sunPixels;}
   f.image[q]=f.scenePixel(encode(decode(f.image[q])*(1-coverage)+col*coverage));
  }if(lunar&&total)out.moonLitSampleFraction=double(lit)/total;
 };
 disk(s.sun,false);disk(s.moon,true);return out;
}
} // namespace astral_native
