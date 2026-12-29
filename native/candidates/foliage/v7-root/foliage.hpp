#pragma once
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>
namespace leaves {
constexpr uint32_t LIMIT=500000, WIDTH=1280,HEIGHT=720;
constexpr uint64_t CAP=256ull*1024*1024;
constexpr float PI=3.14159265358979323846f;
struct Vec{float x,y,z;Vec operator+(Vec b)const{return{x+b.x,y+b.y,z+b.z};}Vec operator-(Vec b)const{return{x-b.x,y-b.y,z-b.z};}Vec operator*(float f)const{return{x*f,y*f,z*f};}};
inline float dot(Vec a,Vec b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline Vec cross(Vec a,Vec b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline Vec norm(Vec a){float n=std::sqrt(dot(a,a));return a*(n>1e-8f?1/n:0);}
inline uint64_t mix(uint64_t x){x+=0x9e3779b97f4a7c15ull;x=(x^(x>>30))*0xbf58476d1ce4e5b9ull;x=(x^(x>>27))*0x94d049bb133111ebull;return x^(x>>31);}
inline float un(uint64_t x){return float(mix(x)>>40)/16777216.f;}
inline uint64_t F(uint64_t h,uint64_t x){for(int k=0;k<8;k++){h^=(x>>(8*k))&255;h*=1099511628211ull;}return h;}
struct Meta{Vec anchor;uint32_t id;uint8_t species=0;};
struct Branch{Vec a,b;float radius;uint32_t tree,branch;Vec c1{},c2{};float tip=0;bool curved=false;uint16_t slots=0;uint8_t twig=255;};
inline Vec branchpoint(const Branch &b,float t){if(!b.curved)return b.a+(b.b-b.a)*t;float u=1-t;return b.a*(u*u*u)+b.c1*(3*u*u*t)+b.c2*(3*u*t*t)+b.b*(t*t*t);}
inline Vec branchclosest(const Branch &b,Vec at){Vec best=b.a;float bestd=1e30f;int steps=b.curved?12:1;Vec a=b.a;for(int j=1;j<=steps;j++){Vec c=branchpoint(b,float(j)/steps),v=c-a;float t=std::clamp(dot(at-a,v)/std::max(1e-8f,dot(v,v)),0.f,1.f);Vec q=a+v*t,w=q-at;float d=dot(w,w);if(d<bestd){best=q;bestd=d;}a=c;}return best;}
struct Patch{uint64_t id;uint16_t size;uint8_t season,flags;uint32_t tick;};static_assert(sizeof(Patch)==16);
struct State {
 std::vector<uint64_t> id;
 std::vector<int32_t> x,y,z; // version 7, local micrometres (same width as legacy mm)
 std::vector<uint16_t> yaw,pitch,size,phase,tree;
 std::vector<uint8_t> season,flags;
 std::vector<Meta> trees;
 std::vector<Branch> branch;
 size_t n()const{return id.size();}
 uint64_t capacity_bytes()const{return id.capacity()*8+x.capacity()*4+y.capacity()*4+z.capacity()*4+yaw.capacity()*2+pitch.capacity()*2+size.capacity()*2+phase.capacity()*2+tree.capacity()*2+season.capacity()+flags.capacity()+trees.capacity()*sizeof(Meta)+branch.capacity()*sizeof(Branch);}
 explicit State(size_t count){if(count>LIMIT||count*32ull>CAP-64*1024*1024)throw std::length_error("resident capacity rejected");id.reserve(count);x.reserve(count);y.reserve(count);z.reserve(count);yaw.reserve(count);pitch.reserve(count);size.reserve(count);phase.reserve(count);tree.reserve(count);season.reserve(count);flags.reserve(count);trees.reserve(4096);branch.reserve(8192);}
 void add(uint64_t lid,uint16_t ti,Vec p,uint16_t len,uint64_t seed){if(n()>=LIMIT||ti>=trees.size())throw std::length_error("leaf limit");auto q=[](float x){if(!std::isfinite(x)||std::abs(x)>2147.f)throw std::range_error("local micrometre coordinate");return int32_t(std::lround(double(x)*1000000));};id.push_back(lid);x.push_back(q(p.x));y.push_back(q(p.y));z.push_back(q(p.z));yaw.push_back(uint16_t(mix(seed)));pitch.push_back(uint16_t(mix(seed+1)));size.push_back(len);phase.push_back(uint16_t(mix(seed+2)));tree.push_back(ti);season.push_back(uint8_t(mix(seed+3)%70));flags.push_back(1);}
 Vec pos(size_t i)const{return trees[tree[i]].anchor+Vec{x[i]*1e-6f,y[i]*1e-6f,z[i]*1e-6f};}
 uint64_t checksum()const{uint64_t h=1469598103934665603ull;for(size_t i=0;i<n();i++){h=F(h,id[i]);h=F(h,uint32_t(x[i]));h=F(h,uint32_t(y[i]));h=F(h,uint32_t(z[i]));h=F(h,yaw[i]);h=F(h,pitch[i]);h=F(h,size[i]);h=F(h,phase[i]);h=F(h,tree[i]);h=F(h,season[i]);h=F(h,flags[i]);}return h;}
 void sorted_unique()const{if(!std::is_sorted(id.begin(),id.end())||std::adjacent_find(id.begin(),id.end())!=id.end())throw std::runtime_error("ID order/collision");}
 // Patch set from canonical simulation tick, not observer; validate whole sparse batch before mutation.
 void apply(const std::vector<Patch>& d,uint32_t tick){uint64_t prior=0;bool first=true;for(auto p:d){if((!first&&p.id<=prior)||p.tick!=tick||p.flags>1||p.size>600)throw std::runtime_error("invalid patch batch");if(!std::binary_search(id.begin(),id.end(),p.id))throw std::runtime_error("unknown leaf");prior=p.id;first=false;}for(auto p:d){auto i=std::lower_bound(id.begin(),id.end(),p.id)-id.begin();size[i]=p.size;season[i]=p.season;flags[i]=p.flags;}}
};
inline State fixture(size_t count){State s(count);constexpr uint32_t B=125,S=250;uint32_t ti=0;for(;s.n()<count;ti++){float xx=float(ti%4)*8-12,zz=float(ti/4)*8-12;s.trees.push_back({{xx,0,zz},ti+1});float trh=7.3f+(un(ti+9)-.5f)*1.4f;s.branch.push_back({{xx,0,zz},{xx,trh,zz},.23f,ti,0});for(uint32_t b=0;b<B&&s.n()<count;b++){uint64_t bid=(uint64_t(ti+1)<<32)|((b+1ull)<<16);float az=2*PI*un(bid),v=un(bid+1),h=2.4f+v*5.3f;float radial=3.5f*std::sqrt(std::max(0.f,1-std::pow((h-5.1f)/3.25f,2.f)))*(.45f+.55f*un(bid+2));Vec centre={std::cos(az)*radial,h,std::sin(az)*radial};Vec root={0,h*.75f,0};s.branch.push_back({s.trees.back().anchor+root,s.trees.back().anchor+centre,.018f+(.03f*radial/3.5f),ti,b+1});for(uint32_t k=0;k<S&&s.n()<count;k++){uint64_t id=bid|(k+1),seed=mix(id);float a=2*PI*un(seed),u=2*un(seed+1)-1,rr=.70f*std::cbrt(un(seed+2)),flat=std::sqrt(std::max(0.f,1-u*u));Vec p=centre+Vec{std::cos(a)*rr*flat,u*rr*.67f,std::sin(a)*rr*flat};s.add(id,ti,p, uint16_t(76+96*un(seed+3)),seed);}}}s.sorted_unique();return s;}
inline std::vector<Patch> make_patch(const State&s,uint32_t tick){std::vector<Patch> d;d.reserve((s.n()+996)/997);for(size_t i=(tick%997);i<s.n();i+=997)d.push_back({s.id[i],s.size[i],uint8_t(std::min(255,s.season[i]+1)),uint8_t((i%23)==0?0:s.flags[i]),tick});return d;}
struct Camera{Vec eye,look;float fov;};
struct Project{float x,y,z;bool ok;};
struct Counts{uint64_t resident=0,active=0,visible=0,culled=0,low=0,mid=0,high=0,submitted_triangles=0,pixels=0;};
struct Renderer{
 const int W=WIDTH,H=HEIGHT;std::vector<uint32_t> rgb;std::vector<float> depth;
 Camera c;Vec f,r,u;float focal;
 struct Micro{uint8_t pigment,raised,roughness,transmission;};
 static constexpr int ATLAS=64;std::array<Micro,6*ATLAS*ATLAS> micro{};
 // Shared, UV-bearing, serrated outline and apex (20 silhouette vertices, no per-leaf expanded buffers).
 static constexpr std::array<std::array<float,2>,20> poly={{{0,-.5f},{-.13f,-.37f},{-.22f,-.27f},{-.20f,-.19f},{-.31f,-.12f},{-.29f,-.04f},{-.34f,.03f},{-.29f,.12f},{-.25f,.23f},{-.14f,.36f},{0,.53f},{.14f,.36f},{.25f,.23f},{.29f,.12f},{.34f,.03f},{.29f,-.04f},{.31f,-.12f},{.20f,-.19f},{.22f,-.27f},{.13f,-.37f}}};
 Renderer():rgb(W*H),depth(W*H){
  for(int k=0;k<6;k++)for(int y=0;y<ATLAS;y++)for(int x=0;x<ATLAS;x++){
   float U=(x+.5f)/ATLAS-.5f,V=(y+.5f)/ATLAS-.5f;
   float main=std::max(0.f,1-std::abs(U)*48),secondary=std::max(0.f,1-std::abs(std::sin((40+k*3)*V-19*std::abs(U)))*9);
   float fine=std::max(0.f,1-std::abs(std::sin(85*V+70*U))*10)*.11f;float seed=un(0x7654321ull+k*4096+y*ATLAS+x);
   micro[k*ATLAS*ATLAS+y*ATLAS+x]={uint8_t(std::clamp(155+25*main+11*secondary+10*fine+13*seed,0.f,255.f)),uint8_t(std::clamp(main*160+secondary*80+fine*35,0.f,255.f)),uint8_t(111+20*seed),uint8_t(78+28*seed)};
  }
 }
 std::array<float,2> outline(size_t j,unsigned species)const{auto p=poly[j];float v=p[1];float factor=1;
  switch(species){case 0:factor=1.18f+.34f*std::cos(15*v);break;case 1:factor=1.12f-.25f*v;break;case 2:factor=1.02f+.29f*std::cos(30*v);break;case 3:factor=.79f;break;case 4:factor=1.25f+.30f*std::cos(17*v);break;case 5:factor=.72f+.2f*v;break;}p[0]=p[0]*factor;
  // Tiny central tip notch for lime's heart-shaped base, not a full botanical geometry.
  if(species==1&&j==0)p[1]=-.43f;
  return p;
 }
 uint64_t bytes()const{return rgb.capacity()*4+depth.capacity()*4+sizeof(micro);}
 Project project(Vec p)const{Vec d=p-c.eye;float z=dot(d,f);if(z<=.08f)return{0,0,z,false};return {W*.5f+focal*dot(d,r)/z,H*.5f-focal*dot(d,u)/z,z,true};}
 void setup(Camera a){c=a;f=norm(c.look-c.eye);r=norm(cross(f,{0,1,0}));u=norm(cross(r,f));focal=W*.5f/std::tan(a.fov*.5f*PI/180);std::fill(depth.begin(),depth.end(),std::numeric_limits<float>::infinity());for(int y=0;y<H;y++)for(int x=0;x<W;x++){float t=float(y)/H;rgb[y*W+x]=uint32_t(152+62*t)|(uint32_t(192+36*t)<<8)|(uint32_t(214+26*t)<<16);}}
 static uint32_t rgba(float r,float g,float b){auto t=[](float x){return uint32_t(std::clamp(x,0.f,255.f));};return t(r)|(t(g)<<8)|(t(b)<<16);}
 void put(int x,int y,float z,uint32_t col,Counts& k){if(x>=0&&y>=0&&x<W&&y<H){size_t j=y*W+x;if(z<depth[j]){depth[j]=z;rgb[j]=col;k.pixels++;}}}
 void bark(Vec a,Vec b,float radius,Counts& k){auto p=project(a),q=project(b);if(!p.ok||!q.ok)return;int n=std::min(3000,std::max(1,int(std::hypot(q.x-p.x,q.y-p.y)*1.1f)));for(int j=0;j<=n;j++){float t=float(j)/n;float z=p.z+t*(q.z-p.z),x=p.x+t*(q.x-p.x),y=p.y+t*(q.y-p.y),rr=std::min(40.f,focal*radius/z*(1-.65f*t));int R=std::max(1,int(std::ceil(rr)));for(int v=-R;v<=R;v++)for(int w=-R;w<=R;w++)if(w*w+v*v<=R*R)put(int(x)+w,int(y)+v,z-rr*.001f,rgba(67+22.f*w/R,48+15.f*w/R,28+10.f*w/R),k);}}
 void tri(Project a,Project b,Project c,std::array<float,2> ua,std::array<float,2> ub,std::array<float,2> uc,float light,float hue,unsigned species,Counts& k){if(!(a.ok&&b.ok&&c.ok))return;float area=(b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);if(std::abs(area)<.001f)return;int x0=std::max(0,int(std::floor(std::min({a.x,b.x,c.x})))),x1=std::min(W-1,int(std::ceil(std::max({a.x,b.x,c.x}))));int y0=std::max(0,int(std::floor(std::min({a.y,b.y,c.y})))),y1=std::min(H-1,int(std::ceil(std::max({a.y,b.y,c.y}))));if(x0>x1||y0>y1)return;k.submitted_triangles++;
 for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){float px=x+.5f,py=y+.5f,w1=((px-a.x)*(c.y-a.y)-(py-a.y)*(c.x-a.x))/area,w2=((b.x-a.x)*(py-a.y)-(b.y-a.y)*(px-a.x))/area,w0=1-w1-w2;if(std::min({w0,w1,w2})<0)continue;float z=a.z*w0+b.z*w1+c.z*w2;auto j=y*W+x;if(z>=depth[j])continue;float U=ua[0]*w0+ub[0]*w1+uc[0]*w2,V=ua[1]*w0+ub[1]*w1+uc[1]*w2; // shared procedural atlas: primary + lateral vein relief
 int tx=std::clamp(int((U+.5f)*ATLAS),0,ATLAS-1),ty=std::clamp(int((V+.5f)*ATLAS),0,ATLAS-1);
 auto m=micro[species*ATLAS*ATLAS+ty*ATLAS+tx];float pigment=m.pigment/165.f, relief=m.raised/255.f, rough=m.roughness/255.f, transmit=m.transmission/255.f;
 float spec=(1-rough)*.12f*std::pow(std::max(0.f,light-.5f),3);float surface=pigment*(.93f+.17f*relief),bounce=.08f*transmit;
 float gr=(105+38*hue)*(light+bounce)*surface+spec*255;put(x,y,z,rgba((36+73*hue)*(light+bounce)*surface+spec*90,gr,(14+8*hue)*light+spec*85),k);}}
 static Vec sway(Vec p,uint32_t tick){float w=std::sin(tick*.055f+p.x*.08f+p.z*.11f)*(.002f*p.y+.0005f*p.y*p.y);return p+Vec{w,0,w*.45f};}
 Counts draw(const State&s,Camera cam,uint32_t tick,bool image,bool all=false){setup(cam);Counts k;k.resident=s.n();if(image)for(const auto &b:s.branch){if(!b.curved){bark(sway(b.a,tick),sway(b.b,tick),b.radius,k);continue;}Vec a=sway(b.a,tick);int steps=(b.twig!=255?3:6);if(b.twig!=255){auto q=project(a);auto e=project(sway(b.b,tick));if(!q.ok&&!e.ok)continue;if(q.ok&&e.ok&&focal*b.radius/q.z<.18f&&std::hypot(q.x-e.x,q.y-e.y)<1.6f)continue;}for(int segment=1;segment<=steps;segment++){float t=float(segment)/steps;Vec c=sway(branchpoint(b,t),tick);bark(a,c,b.radius+(b.tip-b.radius)*(t-.5f/steps),k);a=c;}}for(size_t i=0;i<s.n();i++){if(!(s.flags[i]&1))continue;k.active++;Vec p=s.pos(i);float yaw=2*PI*s.yaw[i]/65536.f,phase=2*PI*s.phase[i]/65536.f,pitch=(float(s.pitch[i])/65535.f-.5f)*PI; // visual wind read-only
 Vec original=p;p=sway(p,tick);float flutter=.014f*std::sin(tick*.21f+phase);
 p.y+=flutter;p.x+=flutter*.45f;pitch+=.14f*std::sin(tick*.14f+phase);
 auto q=project(p);float sz=s.size[i]*.001f,px=q.ok?focal*sz/q.z:0;
 if(!all&&(!q.ok||q.x<-px||q.x>W+px||q.y<-px||q.y>H+px)){k.culled++;continue;}k.visible++;
 if(!q.ok||!image)continue;
 unsigned species=s.trees[s.tree[i]].species;float hue=s.season[i]/255.f;float lit=.72f+.28f*std::abs(std::sin(pitch))+.12f*std::sin(yaw+1.4f);
 if(px<1.5f){k.low++;put(int(q.x),int(q.y),q.z,rgba((42+55*hue)*lit,(105+40*hue)*lit,25*lit),k);continue;}
 Vec axis={std::cos(yaw)*std::cos(pitch),std::sin(pitch),std::sin(yaw)*std::cos(pitch)},side=norm(cross(axis,{0,1,0}));if(dot(side,side)<.1f)side={1,0,0};Vec normal=norm(cross(side,axis));float illumination=(.38f+.72f*std::abs(dot(normal,norm({-.4f,.85f,.45f}))))*(.72f+.28f*un(s.id[i]+123)); // two-sided diffuse/transmission approximation
 if(px<5){k.mid++;std::array<float,2> a{0,-.5f},b{-.42f,0},c{0,.52f},d{.42f,0};auto pp=[&](auto uv){return project(p+side*(uv[0]*sz)+axis*(uv[1]*sz));};tri(pp(a),pp(b),pp(c),a,b,c,illumination,hue,species,k);tri(pp(a),pp(c),pp(d),a,c,d,illumination,hue,species,k);}
 else{k.high++;
  // Petiole generated on demand from canonical branch segment; no resident petiole mesh or per-leaf allocations.
  uint32_t ti=s.tree[i],bi=uint16_t(s.id[i]>>16);
  auto br=std::lower_bound(s.branch.begin(),s.branch.end(),std::pair<uint32_t,uint32_t>{ti,bi},[](const Branch&a,auto key){return std::pair<uint32_t,uint32_t>{a.tree,a.branch}<key;});
  if(br!=s.branch.end()&&br->tree==ti&&br->branch==bi){if(br->slots){unsigned g=(uint16_t(s.id[i])-1u)*8u/br->slots;auto twig=br+1+g;if(twig>=s.branch.end()||twig->tree!=ti||twig->branch!=bi||twig->twig!=g)throw std::logic_error("twig index");br=twig;}Vec stem=sway(branchclosest(*br,original),tick);bark(stem,p-axis*(.45f*sz),std::max(.0006f,sz*.009f),k);}
  std::array<float,2> center{0,0};for(size_t j=0;j<poly.size();j++){auto a=outline(j,species),b=outline((j+1)%poly.size(),species);auto pp=[&](auto t){return project(p+side*(t[0]*sz)+axis*(t[1]*sz)+normal*(std::abs(t[0])*.13f*sz));};tri(q,pp(a),pp(b),center,a,b,illumination,hue,species,k);}}}
 return k;}
 uint64_t pixel_checksum()const{uint64_t h=1469598103934665603ull;for(auto q:rgb)h=F(h,q);return h;}
 void ppm(const char*path)const{std::ofstream o(path,std::ios::binary);o<<"P6\n"<<W<<" "<<H<<"\n255\n";for(auto q:rgb){char a[3]={char(q),char(q>>8),char(q>>16)};o.write(a,3);}}
};
inline void print(Counts a){std::cout<<"resident="<<a.resident<<" active="<<a.active<<" visible="<<a.visible<<" culled="<<a.culled<<" lod_low="<<a.low<<" lod_mid="<<a.mid<<" lod_high="<<a.high<<" submitted_triangles="<<a.submitted_triangles<<" depth_writes="<<a.pixels<<"\n";}
}
