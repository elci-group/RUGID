#pragma once
#include "tree.hpp"
#include <tuple>
namespace rugid::tree::curved {
constexpr uint16_t PHENOTYPE_VERSION=6, UQ=65535;
constexpr int32_t DQ=16384;
struct Phenotype {
 uint16_t version=PHENOTYPE_VERSION;
 uint16_t lean_azimuth,lean_permille,crown_azimuth,crown_bias_permille;
 uint16_t sweep_permille,sag_permille,root_flare_permille,ellipticity_permille;
 int16_t twist_steps;
 uint16_t crook_fraction,scar_azimuth,scar_fraction,scar_depth_permille;
 uint16_t fissure_depth_permille,bark_roughness_q16,bark_plate_mm;
};
inline Phenotype phenotype(const State&s){
 const uint64_t seed=mix(s.seed^uint64_t(s.tree_id)*0xd6e8feb86659fd93ULL^uint64_t(s.species)*0xa0761d6478bd642fULL);
 uint64_t a=mix(seed),b=mix(seed+1),c=mix(seed+2),d=mix(seed+3);
 static constexpr uint16_t lean0[]={25,18,25,55,25,18},sweep0[]={110,80,125,145,90,76},sag0[]={85,50,115,95,60,40},plate0[]={165,36,48,52,85,65},rough0[]={38000,52000,59000,38000,47000,50000},fissure0[]={15,45,88,18,50,55};
 const unsigned k=unsigned(s.species);preset(s.species);
 Phenotype p{};p.lean_azimuth=a&31;p.lean_permille=lean0[k]+((a>>5)%91);p.crown_azimuth=(a>>15)&31;p.crown_bias_permille=215+((a>>20)%425);
 p.sweep_permille=sweep0[k]+(b&63);p.sag_permille=sag0[k]+((b>>6)&63);p.root_flare_permille=140+((b>>12)%350);p.ellipticity_permille=35+((b>>22)%150);p.twist_steps=int16_t((b>>32)%13)-6;
 p.crook_fraction=uint16_t(19000+((c>>4)%27000));p.scar_azimuth=c&31;p.scar_fraction=uint16_t(8000+((c>>19)%30000));p.scar_depth_permille=90+((c>>35)%220);
 p.fissure_depth_permille=fissure0[k]+(d&31);p.bark_roughness_q16=uint16_t(rough0[k]+((d>>5)%6000));p.bark_plate_mm=plate0[k]+((d>>18)%35);return p;
}
inline Bytes phenotype_bytes(const State&s){
 auto p=phenotype(s);Bytes b;put(b,p.version,2);put(b,s.tree_id,4);put(b,s.seed,8);put(b,uint8_t(s.species),1);
 for(auto v:{p.lean_azimuth,p.lean_permille,p.crown_azimuth,p.crown_bias_permille,p.sweep_permille,p.sag_permille,p.root_flare_permille,p.ellipticity_permille,uint16_t(p.twist_steps),p.crook_fraction,p.scar_azimuth,p.scar_fraction,p.scar_depth_permille,p.fissure_depth_permille,p.bark_roughness_q16,p.bark_plate_mm})put(b,v,2);
 return b;
}
inline uint64_t isqrt(uint64_t v){
 uint64_t a=0,bit=uint64_t(1)<<62;while(bit>v)bit>>=2;while(bit){if(v>=a+bit){v-=a+bit;a=(a>>1)+bit;}else a>>=1;bit>>=2;}return a;
}
inline int64_t dot(Vec3 a,Vec3 b){return int64_t(a.x)*b.x+int64_t(a.y)*b.y+int64_t(a.z)*b.z;}
inline Vec3 cross(Vec3 a,Vec3 b){return{int32_t(int64_t(a.y)*b.z-int64_t(a.z)*b.y),int32_t(int64_t(a.z)*b.x-int64_t(a.x)*b.z),int32_t(int64_t(a.x)*b.y-int64_t(a.y)*b.x)};}
inline int32_t length(Vec3 a){return int32_t(isqrt(uint64_t(dot(a,a))));}
inline Vec3 norm(Vec3 a){uint64_t sq=uint64_t(dot(a,a));if(!sq)return {0,DQ,0};int64_t factor=1;while(sq<=std::numeric_limits<uint64_t>::max()/4&&factor<1024){sq*=4;factor*=2;}int64_t n=int64_t(isqrt(sq));return {int32_t(int64_t(a.x)*DQ*factor/n),int32_t(int64_t(a.y)*DQ*factor/n),int32_t(int64_t(a.z)*DQ*factor/n)};}
inline Vec3 lerp(Vec3 a,Vec3 b,uint16_t t){return plus(a,scale(minus(b,a),t,UQ));}
inline Vec3 compass(unsigned yaw,int32_t y=0){yaw&=31;return {mul_div(COS[yaw],DQ,32767),y,mul_div(COS[(yaw+24)&31],DQ,32767)};}
inline Vec3 cubic(Vec3 a,Vec3 b,Vec3 c,Vec3 d,uint16_t t){return lerp(lerp(lerp(a,b,t),lerp(b,c,t),t),lerp(lerp(b,c,t),lerp(c,d,t),t),t);}
struct CubicBranch: Branch {
 Vec3 p1{},p2{};
 uint16_t attach_q16=0,azimuth=0,collar_permille=0,ellipse_permille=0,sag_permille=0;
 uint16_t flare_permille=0,scar_fraction=0,scar_azimuth=0,scar_depth_permille=0;
 int16_t twist_steps=0;
 // Retain stable mature controls so derived geometry frames do not jitter under mm quantisation.
 Vec3 mature_start{},mature_p1{},mature_p2{},mature_end{};uint16_t mature_radius=0,mature_tip_radius=0,geometry_grow_q=UQ;
 // Canonical V6 journal remains unchanged; derived geometry version 7, integer micrometres.
 Vec3 start_um{},p1_um{},p2_um{},end_um{};
 int32_t radius_um0=0,tip_um0=0,parent_radius_cap_um=INT32_MAX;
 uint16_t mature_collar=0;
 uint64_t grow_num=0,grow_den=1;

};
inline CubicBranch mature_copy(CubicBranch b){if(b.mature_radius){b.start=b.mature_start;b.p1=b.mature_p1;b.p2=b.mature_p2;b.end=b.mature_end;b.radius_mm=b.mature_radius;b.tip_radius_mm=b.mature_tip_radius;b.collar_permille=b.mature_collar;}return b;}
inline Vec3 point(const CubicBranch&b,uint16_t t){
 // One rounded Bernstein evaluation, not three independently truncated interpolations.
 // Max coordinate in authored envelope is <32700 mm, avoiding signed int64 overflow at full Q16 weights.
 const int64_t u=int64_t(UQ)-t,v=t,d=int64_t(UQ)*UQ*UQ;
 const int64_t w0=u*u*u,w1=3*u*u*v,w2=3*u*v*v,w3=v*v*v;
 auto one=[&](int32_t a,int32_t b1,int32_t c,int32_t e){int64_t n=int64_t(a)*w0+int64_t(b1)*w1+int64_t(c)*w2+int64_t(e)*w3;return int32_t((n+(n>=0?d/2:-d/2))/d);};
 return {one(b.start.x,b.p1.x,b.p2.x,b.end.x),one(b.start.y,b.p1.y,b.p2.y,b.end.y),one(b.start.z,b.p1.z,b.p2.z,b.end.z)};
}
// Precise scale uses the exact integral, not maturity's integer Q16 projection.
// Signed intermediate 128-bit products avoid overflow of micrometre cubic weights.
inline int32_t rounded128(__int128 n,__int128 d){
 require(d>0,"positive geometry denominator");
 __int128 v=(n+(n>=0?d/2:-d/2))/d;
 require(v>=INT32_MIN&&v<=INT32_MAX,"micrometre range");return int32_t(v);
}
inline std::pair<uint64_t,uint64_t> exact_growth(const State&s){
 const uint64_t duration=uint64_t(preset(s.species).mature_years)*HOURS_PER_YEAR;
 const uint64_t full=duration*Q;
 return {3800*full+uint64_t(Q-3800)*std::min(s.growth_hours_q,full),full*Q};
}
inline int32_t scaled_um(int32_t mm,uint64_t n,uint64_t d){return rounded128(__int128(mm)*1000*n,d);}
inline Vec3 scaled_um(Vec3 mm,uint64_t n,uint64_t d){return {scaled_um(mm.x,n,d),scaled_um(mm.y,n,d),scaled_um(mm.z,n,d)};}
inline Vec3 point_um(const CubicBranch&b,uint16_t t){
 const int64_t u=int64_t(UQ)-t,v=t,d=int64_t(UQ)*UQ*UQ;
 const int64_t w0=u*u*u,w1=3*u*u*v,w2=3*u*v*v,w3=v*v*v;
 auto one=[&](int32_t a,int32_t c1,int32_t c2,int32_t e){return rounded128(__int128(a)*w0+__int128(c1)*w1+__int128(c2)*w2+__int128(e)*w3,d);};
 return {one(b.start_um.x,b.p1_um.x,b.p2_um.x,b.end_um.x),one(b.start_um.y,b.p1_um.y,b.p2_um.y,b.end_um.y),one(b.start_um.z,b.p1_um.z,b.p2_um.z,b.end_um.z)};
}
inline int32_t radius_um(const CubicBranch&b,uint16_t t){
 const int64_t x=UQ-t;
 const int64_t taper=b.tip_um0+rounded128(__int128(b.radius_um0-b.tip_um0)*x,UQ);
 const int32_t flare=rounded128(__int128(taper)*(b.flare_permille+b.mature_collar)*x*x,__int128(1000)*UQ*UQ);
 return std::max(1000,std::min(b.parent_radius_cap_um,int32_t(taper)+flare));
}
inline void set_precision(CubicBranch&b,uint64_t n,uint64_t d,const CubicBranch*parent){
 b.grow_num=n;b.grow_den=d;
 b.start_um=parent?point_um(*parent,b.attach_q16):scaled_um(b.mature_start,n,d);
 b.p1_um=scaled_um(b.mature_p1,n,d);b.p2_um=scaled_um(b.mature_p2,n,d);b.end_um=scaled_um(b.mature_end,n,d);
 b.parent_radius_cap_um=parent?radius_um(*parent,b.attach_q16):INT32_MAX;
 b.radius_um0=std::max(1000,std::min(b.parent_radius_cap_um,scaled_um(b.mature_radius,n,d)));
 b.tip_um0=std::max(1000,std::min(b.radius_um0,scaled_um(b.mature_tip_radius,n,d)));
}
inline Vec3 tangent(const CubicBranch&b,uint16_t t){return norm(lerp(lerp(minus(b.p1,b.start),minus(b.p2,b.p1),t),lerp(minus(b.p2,b.p1),minus(b.end,b.p2),t),t));}
inline int32_t radius(const CubicBranch&b,uint16_t t){
 uint32_t x=UQ-t;uint32_t w=uint32_t(uint64_t(x)*x/UQ); // flare concentrated toward base.
 int32_t taper=b.tip_radius_mm+mul_div(int32_t(b.radius_mm)-b.tip_radius_mm,x,UQ);
 return std::max(1,taper+mul_div(mul_div(taper,b.flare_permille+b.collar_permille,1000),w,UQ));
}
// Versioned target envelope: scoped local Hackney mature non-pollard survey medians and p10/p90
// plus observed European crown form classes. Authored fit target, not a field-validated growth model.
struct Envelope {
 int32_t height_mm,radius_mm,base_mm,centre_y_mm,below_mm,above_mm;
 Vec3 centre_shift;
 uint16_t form; // 0 ovoid, 1 spherical, 2 half ellipsoid, 3 narrow ovoid
};
inline Envelope envelope(const State&s){
 const auto ph=phenotype(s);
 // H metres*1000 and spread/H permille, scoped active mature exact species in three Hackney crops.
 static constexpr int h10[]={15900,12000,16000,14300,12000,7450};
 static constexpr int h50[]={20000,17000,18000,15000,17000,16000};
 static constexpr int h90[]={21100,22000,22000,15700,18000,18100};
 static constexpr int w10[]={706,412,595,533,500,398};
 static constexpr int w50[]={879,467,778,552,750,770};
 static constexpr int w90[]={1000,750,1000,696,942,934};
 static constexpr int base[]={240,270,230,300,230,255};
 const unsigned k=unsigned(s.species);preset(s.species);
 uint64_t r=mix(s.seed^uint64_t(s.tree_id)*0x8d12e7f4cd038142ULL^k);
 int32_t hv=int32_t(r&65535),wv=int32_t((r>>16)&65535);
 auto quant=[](int l,int m,int h,int v){ // central range limited toward observed medians; not statistical fit
  return v<32768?m+mul_div(l-m,32768-v,42000):m+mul_div(h-m,v-32768,42000);
 };
 int32_t H=quant(h10[k],h50[k],h90[k],hv),ratio=quant(w10[k],w50[k],w90[k],wv);
 Envelope e{};e.height_mm=H;e.radius_mm=mul_div(H,ratio,2000);e.base_mm=mul_div(H,base[k]+int((r>>34)%61)-30,1000);
 e.form= k==0?uint16_t((r>>30)&1):k==5?2:k==3?3:k==1?0:1;
 const int32_t crown=H-e.base_mm;
 int32_t centre_ratio=e.form==2?220:e.form==3?480:e.form==0?425:500;
 e.centre_y_mm=e.base_mm+mul_div(crown,centre_ratio,1000);e.below_mm=e.centre_y_mm-e.base_mm;e.above_mm=H-e.centre_y_mm;
 e.centre_shift=plus(scale(compass(ph.lean_azimuth),mul_div(H,ph.lean_permille,1900),DQ),scale(compass(ph.crown_azimuth),mul_div(e.radius_mm,ph.crown_bias_permille,4200),DQ));
 return e;
}
inline int32_t horizontal_radius(const Envelope&e,int32_t y){
 const int32_t d=y-e.centre_y_mm,half=d<0?e.below_mm:e.above_mm;
 int32_t q=mul_div(d,DQ,std::max(1,half));if(std::abs(q)>=DQ)return 0;
 // Half-ellipsoidal chestnut broad lower crown. Keep a soft bottom taper, not a discontinuity.
 int32_t rad=mul_div(e.radius_mm,int32_t(isqrt(uint64_t(int64_t(DQ)*DQ-int64_t(q)*q))),DQ);
 return rad;
}
inline bool inside(const Envelope&e,Vec3 p,int margin=1000){
 int32_t y=p.y;if(y<=e.base_mm||y>=e.height_mm)return false;
 int32_t rad=std::max(1,horizontal_radius(e,y));rad=mul_div(rad,margin,1000);
 const int64_t x=int64_t(p.x)-e.centre_shift.x,z=int64_t(p.z)-e.centre_shift.z;
 return x*x+z*z<=int64_t(rad)*rad;
}
inline Vec3 fit_endpoint(const Envelope&e,Vec3 start,Vec3 offset){
 Vec3 proposed=plus(start,offset);if(inside(e,proposed,970))return proposed;
 // Caller may be just outside due to quantized tapered crown. Move toward centre rather than collapse branch.
 if(!inside(e,start,970)){
  Vec3 toward=minus(Vec3{e.centre_shift.x,std::max(e.base_mm+100,std::min(e.height_mm-100,start.y)),e.centre_shift.z},start);
  if(length(toward)>0)offset=plus(scale(offset,45,100),scale(norm(toward),std::max(20,length(offset)/2),DQ));
  proposed=plus(start,offset);if(inside(e,proposed,970))return proposed;
 }
 uint16_t lo=0,hi=65535;
 for(unsigned i=0;i<16;i++){uint16_t mid=uint16_t((unsigned(lo)+unsigned(hi)+1)/2);if(inside(e,plus(start,scale(offset,mid,UQ)),970))lo=mid;else hi=mid?mid-1:0;}
 // tiny outside branches are still attached and extended a controlled minimum, not collapsed.
 return plus(start,scale(offset,std::max<uint16_t>(lo,13000),UQ));
}
inline std::vector<CubicBranch> branches(const State&s){
 validate_state(s);const auto& p=preset(s.species);const auto ph=phenotype(s);auto e=envelope(s);
 uint32_t m=maturity(s),grow=3800+uint64_t(Q-3800)*m/Q;
 std::vector<CubicBranch> v;v.reserve(MAX_BRANCH);std::array<int,MAX_BRANCH+1> ix{};ix.fill(-1);
 for(uint16_t i=1;i<=MAX_BRANCH;i++){
  if(!valid_branch(s.species,i))continue;
  unsigned dep=depth_of(i);CubicBranch b;b.id=stable_id(s.tree_id,i);b.branch_index=i;b.parent_id=dep?stable_id(s.tree_id,parent_index(i)):0;b.depth=dep;b.growth_stamp=s.growth_hours_q;
  b.leaf_slots=dep==4?p.leaves_per_twig:0;b.active=!cut(s,i)&&(dep==0||m>=dep*4300);
  uint64_t r=mix(s.seed^uint64_t(s.tree_id)*0x9e3779b97f4a7c15ULL^uint64_t(i)*0xa24baed4963ee407ULL);b.azimuth=uint16_t(r&31);
  b.ellipse_permille=uint16_t(ph.ellipticity_permille/2+((r>>7)&63));b.sag_permille=uint16_t(ph.sag_permille+((r>>13)&31));b.twist_steps=dep?int16_t((r>>19)%7)-3:ph.twist_steps;
  b.scar_fraction=dep?uint16_t(16000+((r>>23)%30000)):ph.scar_fraction;b.scar_azimuth=dep?uint16_t((r>>40)&31):ph.scar_azimuth;b.scar_depth_permille=dep?uint16_t((r>>48)%95):ph.scar_depth_permille;
  int32_t H=e.height_mm;
  if(!dep){
   b.start={0,0,0};b.radius_mm=uint16_t(std::max(45,mul_div(p.trunk_radius_mm,H,p.height_mm)));
   b.tip_radius_mm=std::max<uint16_t>(2,b.radius_mm/55);b.flare_permille=ph.root_flare_permille;b.ellipse_permille=ph.ellipticity_permille;b.azimuth=ph.lean_azimuth;
   Vec3 lean=scale(compass(ph.lean_azimuth),mul_div(H,ph.lean_permille,1000),DQ);
   Vec3 crook=scale(compass(ph.lean_azimuth+8),mul_div(H,ph.sweep_permille,2600),DQ);
   b.p1=plus(Vec3{0,mul_div(H,ph.crook_fraction,UQ),0},plus(scale(lean,-25,100),scale(crook,65,100)));
   b.p2=plus(Vec3{0,mul_div(H,750,1000),0},plus(scale(lean,110,100),scale(crook,-45,100)));
   b.end=plus(Vec3{0,mul_div(H,974,1000),0},lean);
  }else{
   const CubicBranch& par=v.at(ix[parent_index(i)]);unsigned k=(i-2)%5,cnt=p.children[dep-1];
   int32_t along;
   if(dep==1){ // scaffold attachments distributed through the lower and middle crown, not at apex
    int32_t bottom=mul_div(e.base_mm,UQ,H)+1800,span=mul_div((H-e.base_mm),UQ,H)*43/100;
    unsigned tier=(k*3+ph.crown_azimuth)%cnt;along=bottom+int32_t(tier)*span/std::max(1u,cnt-1)+int32_t((r>>31)%2001)-1000;
    if(tier==cnt-1)along+=mul_div(H-e.base_mm,UQ,H)*17/100;
   }else along=14000+int32_t(k)*44000/std::max(1u,cnt-1)+int32_t((r>>31)%3001)-1500;
   b.attach_q16=uint16_t(std::clamp(along,3500,61500));b.start=point(par,b.attach_q16);auto pt=tangent(par,b.attach_q16);
   unsigned yaw=dep==1?(ph.crown_azimuth+k*32/cnt+((r>>8)%5)+30)&31:(par.azimuth+int(k*24/std::max(1u,cnt-1))-12+int((r>>8)%5)-2)&31;
   b.azimuth=yaw;Vec3 radial=compass(yaw),side=compass(yaw+8);
   if(dep==1){
    int32_t crown=H-e.base_mm;
    // Main scaffold endpoint target tracks observed crown shape and occupancy across a variety of heights.
    int32_t yy=b.start.y+mul_div(crown,135+int((r>>21)%145),1000);
    yy=std::clamp(yy,e.base_mm+crown/5,H-crown/9);
    int32_t rr=horizontal_radius(e,yy);int32_t asym=mul_div(ph.crown_bias_permille,dot(radial,compass(ph.crown_azimuth))/DQ,DQ);
    rr=mul_div(rr,690+int((r>>42)%101)+asym/5,1000);
    b.end=plus(Vec3{e.centre_shift.x,yy,e.centre_shift.z},scale(radial,rr,DQ));
   }else{
    // Hierarchical volume allocation: secondary scaffolds distribute across the primary sector
    // vertically and azimuthally, tertiary/quaternary tips follow the local fan. The authored
    // deterministic sector allocation is not a full resource-competition solver.
    int32_t l=std::max(55,mul_div(length(minus(par.end,par.start)),dep==2?700:dep==3?650:620,1000));
    l=mul_div(l,850+int((r>>42)%301),1000);
    if(dep==2){
     int32_t crown=H-e.base_mm;
     // Alternate heights independently of monotone attachment and avoid all subtrees piling up at the outermost tip.
     unsigned tier=(k*(cnt==3?2:cnt-1)+((r>>38)&1))%cnt;
     int32_t frac=230+int32_t(tier)*550/std::max(1u,cnt-1)+int32_t((r>>24)%111)-55;
     int32_t yy=e.base_mm+mul_div(crown,frac,1000);
     yy=std::max(b.start.y-l*45/100, std::min(b.start.y+l*70/100,yy));
     int32_t rr=horizontal_radius(e,yy);
     rr=mul_div(rr,670+int((r>>29)%210),1000);
     // Primary sectors overlap modestly: fan tips consistently left/right across rows.
     unsigned syaw=(par.azimuth+int(k*12/std::max(1u,cnt-1))-6+int((r>>8)%3)-1)&31;
     b.azimuth=syaw;radial=compass(syaw);side=compass(syaw+8);
     Vec3 target=plus(Vec3{e.centre_shift.x,yy,e.centre_shift.z},scale(radial,rr,DQ));
     Vec3 delta=minus(target,b.start);int32_t dl=length(delta);
     if(dl>l)delta=scale(delta,l,std::max(1,dl));
     if(dl<l/3)delta=plus(delta,scale(norm(plus(radial,pt)),l/3,DQ));
     b.end=fit_endpoint(e,b.start,delta);
    }else{
     int32_t rise=int((r>>20)%441)-130;
     if(k%3==0)rise-=420;else if(k%3==2)rise+=330;
     int32_t toward=mul_div(e.centre_y_mm-b.start.y,260,std::max(1,e.above_mm));
     rise=std::clamp(rise+toward,-720,840);
     Vec3 d=norm(plus(plus(scale(pt,280,1000),scale(radial,780,1000)),Vec3{0,mul_div(DQ,rise,1000),0}));
     b.end=fit_endpoint(e,b.start,scale(d,l,DQ));
    }
   }
   Vec3 off=minus(b.end,b.start);int32_t minlen=dep==1?1500:dep==2?700:dep==3?350:220;int32_t len=std::max(minlen,length(off));
   if(length(off)<minlen){Vec3 min_dir=length(off)?norm(off):pt;b.end=plus(b.start,scale(min_dir,minlen,DQ));}
   off=minus(b.end,b.start);
   Vec3 destdir=norm(off);
   // A limb may not reverse through the parent direction merely to satisfy an envelope fit.
   // Permit bounded envelope overhang instead of creating a loop/cusp.
   if(dot(pt,destdir)<int64_t(DQ)*DQ/12){
    int32_t dp=int32_t(dot(pt,destdir)/DQ);destdir=norm(plus(destdir,scale(pt,DQ/8-dp,DQ)));
    // Keep the corrected limb inside the mature envelope whenever feasible without collapsing it.
    Vec3 delta=scale(destdir,len,DQ);uint16_t lo=0,hi=65535;
    if(inside(e,b.start,970)&&!inside(e,plus(b.start,delta),970)){for(unsigned q=0;q<16;q++){uint16_t mid=uint16_t((unsigned(lo)+unsigned(hi)+1)/2);if(inside(e,plus(b.start,scale(delta,mid,UQ)),970))lo=mid;else hi=mid?mid-1:0;}delta=scale(delta,std::max<uint16_t>(lo,22000),UQ);}
    b.end=plus(b.start,delta);off=minus(b.end,b.start);len=std::max(8,length(off));destdir=norm(off);
   }
   // Parent tangent contribution dominates branch emergence, then turns toward its independently fitted endpoint.
   Vec3 dir=norm(plus(scale(pt,650,1000),scale(destdir,520,1000)));
   b.p1=plus(b.start,scale(dir,std::max(2,len/3),DQ));
   int32_t sweep=mul_div(len,ph.sweep_permille,1400);if((r>>63)&1)sweep=-sweep;
   b.p2=plus(plus(b.start,scale(destdir,mul_div(len,690,1000),DQ)),plus(scale(side,sweep,DQ),Vec3{0,-mul_div(len,b.sag_permille,1800),0}));
   int32_t available=radius(par,b.attach_q16);b.radius_mm=uint16_t(std::max(1,mul_div(available,dep==1?650:710,1000)));b.tip_radius_mm=uint16_t(std::max(1,mul_div(b.radius_mm,dep==4?80:130,1000)));
   b.collar_permille=uint16_t(std::min(220,70+int((r>>51)%150)));
  }
  ix[i]=int(v.size());v.push_back(b);
 }
 // Compute allometric architecture once in mature-size coordinates, scale from exact canonical growth.
 // Reattach every child to the exact *scaled* parent cubic; do not independently round attachment point.
 const auto growth=exact_growth(s);
 for(auto& b:v){
  b.mature_collar=b.collar_permille;
  b.mature_start=b.start;b.mature_p1=b.p1;b.mature_p2=b.p2;b.mature_end=b.end;b.mature_radius=b.radius_mm;b.mature_tip_radius=b.tip_radius_mm;b.geometry_grow_q=uint16_t(grow);
  set_precision(b,growth.first,growth.second,b.depth?&v.at(ix[parent_index(b.branch_index)]):nullptr);
  Vec3 expected=scale(b.start,grow,Q);
  Vec3 actual=b.depth?point(v.at(ix[parent_index(b.branch_index)]),b.attach_q16):expected;
  b.start=actual;
  // Remaining mature control points scale independently. Reattachment rounding must not
  // propagate recursively into downstream control points and cause artificial growth jumps.
  b.p1=scale(b.p1,grow,Q);b.p2=scale(b.p2,grow,Q);b.end=scale(b.end,grow,Q);
  b.radius_mm=uint16_t(std::max(1,mul_div(b.radius_mm,grow,Q)));b.tip_radius_mm=uint16_t(std::max(1,mul_div(b.tip_radius_mm,grow,Q)));
  if(b.depth){auto& par=v.at(ix[parent_index(b.branch_index)]);int avail=radius(par,b.attach_q16);b.radius_mm=uint16_t(std::max(1,std::min<int>(b.radius_mm,avail)));b.tip_radius_mm=std::min(b.tip_radius_mm,b.radius_mm);if(radius(b,0)>avail)b.collar_permille=0;}
 }
 return v;
}
// Frame along centreline, deterministic for even nearly vertical stems. Surface ring deforms ellipse, twist and scar indentation.
struct Frame {Vec3 n,binormal,axis;};
inline Frame frame(const CubicBranch& b,uint16_t t){
 auto a=tangent(b,t),a0=tangent(b,0);Vec3 ref=compass(b.azimuth+8);Vec3 q=cross(a0,ref);if(length(q)<DQ*DQ/20)q=cross(a0,Vec3{0,DQ,0});if(length(q)<DQ*DQ/20)q=cross(a0,Vec3{DQ,0,0});
 auto n0=norm(q);int64_t den=int64_t(DQ)*DQ+dot(a0,a),num=dot(n0,a);Vec3 n;
 if(den>10000){Vec3 sum=plus(a0,a);Vec3 adjust{int32_t(int64_t(sum.x)*num/den),int32_t(int64_t(sum.y)*num/den),int32_t(int64_t(sum.z)*num/den)};n=norm(minus(n0,adjust));}
 else n=norm(cross(a,ref));
 // Integer polar rotation is then orthogonalized to the actual quantized tangent.
 int64_t proj=dot(n,a),aa=dot(a,a);Vec3 k{int32_t(int64_t(a.x)*proj/aa),int32_t(int64_t(a.y)*proj/aa),int32_t(int64_t(a.z)*proj/aa)};
 n=norm(minus(n,k));auto bn=norm(cross(a,n));return {n,bn,a};
}
inline Vec3 surface_um(const CubicBranch& b,uint16_t t,unsigned ring_angle){
 const auto f=frame(mature_copy(b),t);uint32_t yaw=ring_angle&31;
 uint32_t rot=(yaw+b.azimuth+32+mul_div(b.twist_steps,t,UQ))&31;
 int32_t base=radius_um(b,t);
 int32_t ecc=mul_div(base,b.ellipse_permille,1000);
 int32_t ra=base+ecc,rb=std::max(1,base-ecc/2);
 int32_t dt=std::abs(int32_t(t)-b.scar_fraction);unsigned da=unsigned(std::abs(int(yaw)-int(b.scar_azimuth)));da=std::min(da,32-da);
 int32_t scar=dt<6000&&da<4?mul_div(mul_div(base,b.scar_depth_permille,1000),6000-dt,6000)*(4-int(da))/4:0;
 ra=std::max(1,ra-scar);rb=std::max(1,rb-scar);
 Vec3 off=plus(scale(f.n,mul_div(ra,COS[rot],32767),DQ),scale(f.binormal,mul_div(rb,COS[(rot+24)&31],32767),DQ));
 return plus(point_um(b,t),off);
}
inline Vec3 surface(const CubicBranch&b,uint16_t t,unsigned ring_angle){return scale(surface_um(b,t,ring_angle),1,1000);}
// Leaf-bearing twiglets are deterministic derived geometry within a persistent terminal branch.
// They have no independent journal ID; group/slot identities remain stable, leaf damage remains canonical.
constexpr uint16_t TWIGLETS=8;
inline uint16_t twig_group(const CubicBranch&b,uint16_t slot){require(slot&&slot<=b.leaf_slots,"twig slot");return uint16_t((slot-1)*TWIGLETS/b.leaf_slots);}
inline CubicBranch twiglet(const State&s,const CubicBranch&b,uint16_t group){
 require(b.leaf_slots&&group<TWIGLETS&&b.growth_stamp==s.growth_hours_q,"twiglet parent");
 CubicBranch parent=mature_copy(b),t=parent;t.leaf_slots=0;t.depth=5;t.parent_id=b.id;
 uint64_t r=mix(s.seed^b.id^uint64_t(group)*0x8ebc6af09c88c6e3ULL);
 uint16_t at=uint16_t(6500+group*7500+((r>>7)%2600));t.attach_q16=at;t.start=point(parent,at);
 Frame fr=frame(parent,at);unsigned yaw=(group*11+b.azimuth+((r>>13)&3))&31;Vec3 side=plus(scale(fr.n,COS[yaw],32767),scale(fr.binormal,COS[(yaw+24)&31],32767));
 Vec3 dir=norm(plus(scale(fr.axis,350+((r>>24)%351),1000),scale(side,980,1000)));
 int32_t parentlen=length(minus(parent.end,parent.start));int32_t len=std::max(50,mul_div(parentlen,900+((r>>41)%470),1000));
 len=std::min(len,s.species==Species::SilverBirch?1050:1450);t.end=plus(t.start,scale(dir,len,DQ));t.p1=plus(t.start,scale(norm(plus(scale(side,700,1000),scale(fr.axis,650,1000))),len/3,DQ));
 t.p2=plus(plus(t.start,scale(dir,mul_div(len,710,1000),DQ)),Vec3{0,-len/16,0});
 uint16_t pr=uint16_t(radius(parent,at));t.radius_mm=uint16_t(std::max(1,mul_div(pr,650,1000)));t.tip_radius_mm=1;t.ellipse_permille=0;t.flare_permille=0;t.collar_permille=0;t.scar_depth_permille=0;t.twist_steps=0;t.azimuth=yaw;
 t.mature_start=t.start;t.mature_p1=t.p1;t.mature_p2=t.p2;t.mature_end=t.end;t.mature_radius=t.radius_mm;t.mature_tip_radius=t.tip_radius_mm;t.geometry_grow_q=b.geometry_grow_q;t.mature_collar=0;
 set_precision(t,b.grow_num,b.grow_den,&b);
 t.start=point(b,at);uint16_t g=b.geometry_grow_q;
 t.p1=scale(t.p1,g,UQ);t.p2=scale(t.p2,g,UQ);t.end=scale(t.end,g,UQ);
 t.radius_mm=uint16_t(std::max(1,std::min(radius(b,at),mul_div(t.radius_mm,g,UQ))));t.tip_radius_mm=1;
 return t;
}
inline uint16_t twig_leaf_t(const CubicBranch&b,uint16_t slot){
 uint16_t group=twig_group(b,slot);uint16_t first=uint16_t((group*b.leaf_slots+TWIGLETS-1)/TWIGLETS+1),last=uint16_t(((group+1)*b.leaf_slots+TWIGLETS-1)/TWIGLETS);
 require(first<=slot&&slot<=last,"twig range");return uint16_t(6500+uint32_t(slot-first)*58000/std::max(1,int(last-first)));
}
struct PreciseLeaf: LeafSample { Vec3 position_um{}; };
inline PreciseLeaf leaf(const State&s,const CubicBranch&b,uint16_t slot){
 PreciseLeaf a;static_cast<LeafSample&>(a)=rugid::tree::leaf(s,static_cast<const Branch&>(b),slot);uint64_t r=mix(s.seed^a.id);
 auto twig=twiglet(s,b,twig_group(b,slot));uint16_t t=twig_leaf_t(b,slot);auto f=frame(mature_copy(twig),t);int32_t spread=22+((r>>29)%58);unsigned yaw=(r>>12)&31;
 a.position=plus(point(twig,t),plus(scale(f.n,mul_div(spread,COS[yaw],32767),DQ),scale(f.binormal,mul_div(spread,COS[(yaw+24)&31],32767),DQ)));
 int32_t u=rounded128(__int128(spread)*1000*COS[yaw],32767),v=rounded128(__int128(spread)*1000*COS[(yaw+24)&31],32767);
 // Preserve stable petiole spacing (not age-dependent); only the attachment moves.
 auto offset=[&](int32_t n,int32_t k){return rounded128(__int128(n)*u+__int128(k)*v,DQ);};
 a.position_um=plus(point_um(twig,t),{offset(f.n.x,f.binormal.x),offset(f.n.y,f.binormal.y),offset(f.n.z,f.binormal.z)});
 return a;
}
} // namespace rugid::tree::curved
