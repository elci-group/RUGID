#include <functional>
#pragma once
#include "chase.hpp"
#include "texmat.hpp"
#include "layered-vehicle-texmat.hpp"
#include "luminar.hpp"
#include "luminar_moving.hpp"
#include "luminar_character.hpp"
#include "luminar_transport_scene.hpp"
#include <pthread.h>
#include <unordered_map>
#include "brixton_lighting.hpp"
using U=uint32_t;
// Implemented by the platform loop; monotonic time in seconds.
double now();
struct FrameProfile{double sceneMs=0,rasterMs=0,overlayMs=0;size_t triangles=0;int rays=0;};
inline int sat(int i){return max(0,min(i,255));}
inline U rgb(int r,int g,int b){return sat(r)|sat(g)<<8|sat(b)<<16|0xff000000U;}
inline V color(U c){return {float((c>>16)&255),float(c>>8&255),float(c&255)};}
inline U pack(V v){return rgb(int(v.x),int(v.y),int(v.z));}
inline V pix(U c){return {float(c&255),float(c>>8&255),float(c>>16&255)};}
inline V mul(V a,V b){return {a.x*b.x,a.y*b.y,a.z*b.z};}
inline V lerp(V a,V b,float f){return a+(b-a)*f;}
struct Point{
 V p;float u,v;V l;
 Point interpolate(const Point&b,float t)const{return {lerp(p,b.p,t),mix(u,b.u,t),mix(v,b.v,t),lerp(l,b.l,t)};}
};
struct TexMatTerms{V incident{},halfway{};float direct=0;};
struct Tri{Point a,b,c;int tex;float lod;TexMatTerms material{};V normal{};};
struct Glow{V p;float size;V c;};
#include "human-bank.hpp"
#include "east_london.hpp"
struct Frame{
 bool useBlenderSurveys=true; unsigned blenderSurveyMeshes=0, surveyMeshId=0;
 bool surveyCam=false;V surveyEye{},surveyTarget{};
 teef_east::LocationNotice eastNotice;
 bool eastAtlas=false;int eastSelection=0;
 Park&w;
 teef_luminar::StaticCache luminar; bool useLuminar=false;
 bool useLuminarMoving=true,useCharacterShadows=true,useLuminarTransport=false;
 teef_transport_scene::PatchField transport;
 teef_luminar::MovingStats luminarMovingStats{};
 teef_luminar::CharacterShadows characterShadows;
 bool useDistrictArt=false; bool useDistricts=true,useDistrictTextures=true; unsigned districtMeshes=0,districtMeshId=0; bool districtTesco=false;
 std::vector<U> image,art[66][7];std::vector<float> depth;std::vector<uint8_t> font;
 std::vector<Tri> tris;std::vector<Glow> glow;
 int width=1920,height=1080,res=2;
 float cx,cy,focus,t;
 V itemFrom,eye,forward,right,up,rider,facing;float wet=1;
 V haze={29,45,61};float wobble=0;
 float traceSum=0;int traces=0;
 std::vector<teef_luminar::Projection> regionalLights;
 bool routeDusk=false;bool routeContinuousGround=false;std::function<bool(V)> routeCoverage;const uint8_t* routeLightMap=nullptr;const float* routeGround=nullptr;int routeLightCX=0,routeLightCZ=0;
 std::array<uint64_t,1440> routeStreetLit{};
 uint64_t routeStreetPixels()const{uint64_t n=0;for(auto q:routeStreetLit)n+=q;return n;}
 float routeEnergy(V p,V n){
   if(!routeDusk||!routeLightMap||!routeGround)return 0;
   constexpr int Side=193;float x=p.x-(routeLightCX-96),z=p.z-(routeLightCZ-96);
   if(x<0||z<0||x>=192||z>=192)return 0;
   int ix=int(x),iz=int(z),k=iz*Side+ix;float a=x-ix,b=z-iz;
   auto bil=[&](auto map){return mix(mix(float(map[k]),float(map[k+1]),a),mix(float(map[k+Side]),float(map[k+Side+1]),a),b);};
   float edge=clamp((max(fabsf(p.x-routeLightCX),fabsf(p.z-routeLightCZ))-76.f)/19.f);edge=1.f-edge*edge*(3-2*edge);
   float above=max(0.f,p.y-bil(routeGround));float height=clamp(1.f-above/8.f);
   return bil(routeLightMap)*(edge/255.f)*height*(.42f+.58f*max(0.f,n.y));
 }
 bool routeMode=false;std::vector<unsigned> routeAdmitted; bool southMode=false,hackneyMode=false,highburyDay=false,brixtonMode=false,brixtonTransport=false;std::vector<uint8_t> brixtonEmission;
 void brixtonBloom(){if(!brixtonTransport||brixtonEmission.empty())return;
 // Optical glare generated only from depth-tested fixture pixels in this engine frame.
 // Source lighting itself is already evaluated in the material raster, before this lens stage.
 if(routeDusk){for(int y=0;y<height;y++)for(int x=0;x<width;x++){uint8_t e=brixtonEmission[y*width+x];if(!e)continue;V c=e==1?V{3,13,60}:V{33,20,7};for(int dy=-6;dy<=6;dy++)for(int dx=-6;dx<=6;dx++){int xx=x+dx,yy=y+dy;float dd=dx*dx+dy*dy;if(xx<0||yy<0||xx>=width||yy>=height||dd>36)continue;size_t j=yy*width+xx;image[j]=pack(pix(image[j])+c*(.022f*expf(-dd/14.f)));}}return;}
 std::vector<V> glow(image.size());for(int y=0;y<height;y++)for(int x=0;x<width;x++){uint8_t e=brixtonEmission[y*width+x];if(!e)continue;V c=e==1?V{4,22,155}:V{105,62,21};for(int dy=-5;dy<=5;dy++)for(int dx=-5;dx<=5;dx++){int xx=x+dx,yy=y+dy;float dd=dx*dx+dy*dy;if(xx<0||yy<0||xx>=width||yy>=height||dd>25)continue;glow[yy*width+xx]=glow[yy*width+xx]+c*(.08f*expf(-dd/9.f));}}
 for(size_t i=0;i<image.size();i++)image[i]=pack(pix(image[i])+glow[i]);}

 brixton::Field brixtonField;std::array<uint64_t,1440> brixtonLit{};
 uint64_t brixtonLitPixels()const{uint64_t n=0;for(auto i:brixtonLit)n+=i;return n;}
 V brixtonShade(V rgb,V p,V n,int band){if(!brixtonMode)return rgb;
   V ambient=routeDusk?V{.43f,.48f,.62f}:highburyDay?V{.90f,.94f,1.f}:V{.40f,.44f,.57f};
   V direct{};if(brixtonTransport&&brixtonField.valid(p))direct=brixtonField.sample(p,n);
   if(direct.span()>.015f)++brixtonLit[band];
   float e=routeEnergy(p,n);if(e>.015f)++routeStreetLit[band];
   V street=V{1.48f,1.18f,.68f}*e;
   return mul(rgb,ambient+direct*1.95f+street)+direct*18.f+street*7.f;
 }
 const texmat::Bank& texmatBank=texmat::Bank::shared();
 std::array<uint64_t,1440> texmatShaded{};
 uint64_t texmatPixels() const{uint64_t total=0;for(auto n:texmatShaded)total+=n;return total;}
 bool texmatActive() const{return (useLuminar||brixtonMode)&&texmatBank.enabled();}
 TexMatTerms texmatTerms(const Point& a,const Point& b,const Point& c,int tex) {
   if(!texmatActive()||tex==SOLID||tex==SHADOW)return {};
   const V m=(a.p+b.p+c.p)*(1.f/3),ab=b.p-a.p,ac=c.p-a.p;
   V n=cross(ab,ac).normal();
   const V view=(m*-1.f).normal();
   if(n.dot(view)<0)n=n*-1.f;
   if(!n.dot(n))return {};
   const float d=(b.u-a.u)*(c.v-a.v)-(b.v-a.v)*(c.u-a.u);
   if(fabsf(d)<.000001f)return {};
   const V raw=(ab*(c.v-a.v)-ac*(b.v-a.v))*(d>0?1.f:-1.f);
   const V rawV=(ac*(b.u-a.u)-ab*(c.u-a.u))*(d>0?1.f:-1.f);
   const V t=(raw-n*n.dot(raw)).normal();
   V k=cross(n,t).normal();if(rawV.dot(k)<0)k=k*-1.f;
   const V world=eye+right*m.x-up*m.y+forward*m.z;
   V worldLight{-0.43f,.84f,.32f};float direct=0;
   if(!regionalLights.empty()){
      for(const auto& lamp:regionalLights){
         float w=lamp.incident(world);
         if(w>direct){direct=w;worldLight=(lamp.source-world).normal();}
      }
      // Existing shadow/pool visibility owns actual light. This surface
      // term modulates established light; it must not add a second lamp.
      direct=std::min(.78f,direct);
   }else if(world.x>=0&&world.x<MW-1&&world.z>=0&&world.z<MH-1&&(world-eye).span()<34.f){
      teef_luminar::Light light;
      if(luminar.query(w,world.x,world.z,light)&&light.direct()>0&&light.moment.length()>.001f){
         worldLight=light.moment.normal();direct=std::min(.78f,light.direct());
      }
   }
   const V incoming={worldLight.dot(right),-worldLight.dot(up),worldLight.dot(forward)};
   const V half=(incoming+view).normal();
   return {{incoming.dot(t),incoming.dot(k),incoming.dot(n)},
           {half.dot(t),half.dot(k),half.dot(n)},direct};
 }
 inline V finishTexmat(V rgb0,const TexMatTerms& t,int id,float u,float v,int albedoLOD,int band){
   const int base=id>=50?256:id>=extraFirst?extraSize:1024;
   const auto* px=texmatBank.sample(id,u,v,max(0,albedoLOD-(base==1024?4:base==512?3:2)));
   if(!px)return rgb0;
   ++texmatShaded[band];
   const float nx=(float(px[0])-128.f)*(1.f/127.f),ny=(float(px[1])-128.f)*(1.f/127.f);
   const float nz=sqrtf(max(0.f,1.f-nx*nx-ny*ny)),ao=float(px[3])*(1.f/255.f),rough=float(px[2])*(1.f/255.f);
   const V normal={nx,ny,nz};
   const float delta=clamp(normal.dot(t.incident))-clamp(t.incident.z);
   const float facing=clamp(normal.dot(t.halfway)),flat=clamp(t.halfway.z);
   const float wide=sq(sq(facing)),flatWide=sq(sq(flat));
   const float shiny=mix(sq(sq(wide))-sq(sq(flatWide)),wide-flatWide,rough);
   const float reflect=clamp(max(rgb0.x,max(rgb0.y,rgb0.z))*(1.f/150.f),.0f,1.f);
   const float response=(.74f+.26f*ao)*(1.f+delta*(.29f+.70f*t.direct));
   const float sheen=shiny*(1.f-rough)*reflect*t.direct*(10.f+11.f*wet);
   return rgb0*response+V{1.0f,.90f,.73f}*sheen;
 }
 // Vehicle-only donor normal map. Source KTX2 transcoded to exact RGBA; validated CRC.
 std::vector<uint8_t> hatchTireNormal;unsigned hatchNormalW=0,hatchNormalH=0;
 bool loadHatchTireNormal(const char*path){
   FILE*fp=fopen(path,"rb");if(!fp)return false;uint32_t h[4]{};
   bool ok=fread(h,4,4,fp)==4&&h[0]==256&&h[1]==1024&&h[2]==h[0]*h[1]*4;
   if(!ok||fseek(fp,0,SEEK_END)){fclose(fp);return false;}long n=ftell(fp);
   if(n<=16||n>2*1024*1024||fseek(fp,16,SEEK_SET)){fclose(fp);return false;}
   std::vector<uint8_t>b(n-16);ok=fread(b.data(),1,b.size(),fp)==b.size();fclose(fp);
   hatchTireNormal.resize(h[2]);uLongf dst=h[2];uLong src=b.size();
   ok=ok&&uncompress2(hatchTireNormal.data(),&dst,b.data(),&src)==Z_OK&&dst==h[2]&&src==b.size()&&crc32(0,hatchTireNormal.data(),dst)==h[3];
   if(!ok){hatchTireNormal.clear();return false;}hatchNormalW=h[0];hatchNormalH=h[1];return true;
 }
 // Stage05: decoded source albedo atlas, finite/CRC checked, no change to legacy path.
 std::vector<uint8_t> miniAtlas;std::array<uint64_t,1440> miniAtlasSamples{};
 bool loadMiniAtlas(const char*path){
   FILE*fp=fopen(path,"rb");if(!fp)return false;uint8_t magic[8];uint32_t h[4]{};
   bool ok=fread(magic,1,8,fp)==8&&!memcmp(magic,"MINIAT1\0",8)&&fread(h,4,4,fp)==4&&h[0]==1024&&h[1]==4&&h[2]==4*1024*1024*3;
   if(!ok||fseek(fp,0,SEEK_END)){fclose(fp);return false;}long n=ftell(fp);
   if(n<=24||n>4*1024*1024||fseek(fp,24,SEEK_SET)){fclose(fp);return false;}
   std::vector<uint8_t>b(n-24);ok=fread(b.data(),1,b.size(),fp)==b.size();fclose(fp);miniAtlas.resize(h[2]);uLongf dst=h[2],src=b.size();
   if(!ok||uncompress2(miniAtlas.data(),&dst,b.data(),&src)!=Z_OK||dst!=h[2]||src!=b.size()||crc32(0,miniAtlas.data(),dst)!=h[3]){miniAtlas.clear();return false;}return true;
 }
 V miniSource(unsigned atlas,float u,float v,int band){
   if(miniAtlas.empty()||atlas<1||atlas>4)return V{255,0,255};
   constexpr int n=1024;float x=(u-floorf(u))*n-.5f,y=(1.f-v+floorf(v))*n-.5f,fx=x-floorf(x),fy=y-floorf(y);
   unsigned x0=unsigned(int(floorf(x)))&(n-1),x1=(x0+1)&(n-1),y0=unsigned(int(floorf(y)))&(n-1),y1=(y0+1)&(n-1);
   auto read=[&](unsigned x,unsigned y){const auto*p=miniAtlas.data()+((size_t(atlas-1)*n+y)*n+x)*3;return V{float(p[0]),float(p[1]),float(p[2])};};
   ++miniAtlasSamples[band];return lerp(lerp(read(x0,y0),read(x1,y0),fx),lerp(read(x0,y1),read(x1,y1),fx),fy);
 }
 std::array<uint64_t,1440> hatchGlassSamples{};std::vector<uint8_t> hatchShadowMask;
 // Default-on optical-only window coating; legacy false is for matched host QA.
 bool opaqueVehicleWindows=getenv("TEEF_VEHICLE_GLASS")&&std::string(getenv("TEEF_VEHICLE_GLASS"))=="0";
 uint64_t hatchGlassPixels()const{uint64_t n=0;for(auto q:hatchGlassSamples)n+=q;return n;}
 V hatchEnvironment(V ray)const{
   // Controlled neutral luminous sky/floor, broad reflection panels; no scene ray tracing.
   V low{37,43,50},sky{187,205,220};V c=lerp(low,sky,clamp(ray.y*.85f+.35f));
   float hi=powf(clamp(ray.dot(V{.52f,.78f,.34f}.normal())),22.f);
   float fill=powf(clamp(ray.dot(V{-.84f,.45f,-.25f}.normal())),14.f);
   float panel=powf(clamp(ray.dot(V{-.48f,.83f,-.28f}.normal())),28.f);return c+V{80,85,91}*hi+V{48,54,61}*fill+V{155,163,172}*panel;
 }
 // Isolated powertrain-only role branch. Preserve production texture code.
 V finishDieselTexmat(V rgb0,const TexMatTerms& t,unsigned id,float u,float v,float footprint,int band){
   const float lod=clamp(log2f(max(1.f,footprint))+.65f,0.f,6.f);
   const unsigned lo=unsigned(lod),hi=min(6u,lo+1u);float val[4]={};
   for(unsigned layer=0;layer<2;layer++){
     const unsigned m=layer?hi:lo,n=64u>>m;const auto* page=texmatBank.tile(id,m);
     if(!page)return rgb0;
     const float fx=(u-floorf(u))*n-.5f,fy=(v-floorf(v))*n-.5f;
     const int ix=int(floorf(fx)),iy=int(floorf(fy));
     const unsigned x0=unsigned(ix)&(n-1),x1=(x0+1)&(n-1),y0=unsigned(iy)&(n-1),y1=(y0+1)&(n-1);
     const float tx=fx-floorf(fx),ty=fy-floorf(fy),lw=layer?lod-lo:1.f-(lod-lo);
     const unsigned taps[]={y0*n+x0,y0*n+x1,y1*n+x0,y1*n+x1};
     const float ws[]={(1-tx)*(1-ty),tx*(1-ty),(1-tx)*ty,tx*ty};
     for(unsigned k=0;k<4;k++)for(unsigned c=0;c<4;c++)val[c]+=lw*ws[k]*page[taps[k]*4+c];
   }
   ++texmatShaded[band];
   float nx=(val[0]-128.f)/127.f,ny=(val[1]-128.f)/127.f;
   if(id==75&&!hatchTireNormal.empty()){
      const unsigned x=unsigned(int(floorf((u-floorf(u))*hatchNormalW)))%hatchNormalW,y=unsigned(int(floorf((1.f-v+floorf(v))*hatchNormalH)))%hatchNormalH;
      size_t k=(size_t(y)*hatchNormalW+x)*4;nx=(float(hatchTireNormal[k])-127.5f)/127.5f;ny=(float(hatchTireNormal[k+1])-127.5f)/127.5f;
   }
   const float nz=sqrtf(max(0.f,1.f-nx*nx-ny*ny)),ao=val[3]/255.f,rough=val[2]/255.f;
   const V n{nx,ny,nz};const float delta=clamp(n.dot(t.incident))-clamp(t.incident.z);
   const float wide=sq(sq(clamp(n.dot(t.halfway)))),flat=sq(sq(clamp(t.halfway.z)));
   const float shiny=mix(sq(sq(wide))-sq(sq(flat)),wide-flat,rough);
   const float reflect=clamp(max(rgb0.x,max(rgb0.y,rgb0.z))/150.f,0.f,1.f);
   return rgb0*((.74f+.26f*ao)*(1.f+delta*(.29f+.70f*t.direct)))+V{1.f,.90f,.73f}*(shiny*(1.f-rough)*reflect*t.direct*(10.f+11.f*wet));
 }
 std::vector<U> sky;
 // Offline-cooked clay material: colour, normal XY, roughness, occlusion.
 // Five photo-informed platform TexMats, separately cooked and mip-filtered.
 std::array<std::array<std::vector<U>,7>,5> highburyColour;
 std::array<std::array<std::vector<uint8_t>,7>,5> highburyMaterial;
 std::array<std::array<uint64_t,1440>,5> highburySamples{};
 std::array<bool,5> highburyReady{};bool highburyTried=false,highburyAll=false;
 std::unordered_map<uint64_t,std::array<float,6>> highburyUV;
 bool loadHighbury(){
   if(highburyTried)return highburyAll;highburyTried=true;bool all=true;
   for(int role=21;role<=25;role++){
    char filename[128];snprintf(filename,sizeof(filename),TEEF_MAP_FILE("highbury-%d.texmat"),role);
    FILE*f=fopen(filename,"rb");if(!f){all=false;continue;}
    unsigned char header[16]{};bool ok=fread(header,1,16,f)==16&&!memcmp(header,"HIPLAT1\0",8)&&header[8]==0&&header[9]==1&&header[10]==0&&header[11]==0&&header[12]==7&&!header[13]&&!header[14]&&!header[15];
    int k=role-21;for(int m=0;ok&&m<7;m++){size_t n=256u>>m,n2=n*n;highburyColour[k][m].resize(n2);highburyMaterial[k][m].resize(n2*4);ok=fread(highburyColour[k][m].data(),4,n2,f)==n2&&fread(highburyMaterial[k][m].data(),1,n2*4,f)==n2*4;}
    highburyReady[k]=ok&&fgetc(f)==EOF;fclose(f);all=all&&highburyReady[k];
   }
   FILE*uv=fopen(TEEF_MAP_FILE("highbury-uv.bin"),"rb");if(!uv)return false;
   uint32_t hdr[2]{};bool ok=fread(hdr,4,2,uv)==2&&hdr[0]==0x31565548u&&hdr[1]<=20000;
   for(uint32_t i=0;ok&&i<hdr[1];i++){uint32_t key[2];std::array<float,6> a{};ok=fread(key,4,2,uv)==2&&fread(a.data(),4,6,uv)==6;for(float f:a)if(!std::isfinite(f))ok=false;if(ok)highburyUV.emplace((uint64_t(key[0])<<32)|key[1],a);}
   ok=ok&&fgetc(uv)==EOF&&highburyUV.size()==hdr[1];fclose(uv);highburyAll=all&&ok;return highburyAll;
 }
 // Eight neighbourhood surfaces and two photo-based seasonal ad materials, separately cooked and mip-filtered.
 std::array<std::array<std::vector<U>,7>,14> hackneyColour;
 std::array<std::array<std::vector<uint8_t>,7>,14> hackneyMaterial;
 std::array<std::array<uint64_t,1440>,14> hackneySamples{};
 std::array<bool,14> hackneyReady{};bool hackneyTried=false,hackneyAll=false;
 std::unordered_map<uint64_t,std::array<float,6>> hackneyUV;
 bool loadHackney(){
   if(hackneyTried)return hackneyAll;hackneyTried=true;bool all=true;
   for(int role=26;role<=(southMode?39:35);role++){
    char filename[128];snprintf(filename,sizeof(filename),TEEF_MAP_FILE("hackney-%d.texmat"),role);
    FILE*f=fopen(filename,"rb");if(!f){all=false;continue;}
    unsigned char header[16]{};bool ok=fread(header,1,16,f)==16&&!memcmp(header,"HACKTX1\0",8)&&header[8]==0&&header[9]==1&&header[10]==0&&header[11]==0&&header[12]==7&&!header[13]&&!header[14]&&!header[15];
    int k=role-26;for(int m=0;ok&&m<7;m++){size_t n=256u>>m,n2=n*n;hackneyColour[k][m].resize(n2);hackneyMaterial[k][m].resize(n2*4);ok=fread(hackneyColour[k][m].data(),4,n2,f)==n2&&fread(hackneyMaterial[k][m].data(),1,n2*4,f)==n2*4;}
    hackneyReady[k]=ok&&fgetc(f)==EOF;fclose(f);all=all&&hackneyReady[k];
   }
   FILE*uv=fopen(TEEF_MAP_FILE("hackney-uv.bin"),"rb");if(!uv)return false;
   uint32_t hdr[2]{};bool ok=fread(hdr,4,2,uv)==2&&hdr[0]==0x3156554bu&&hdr[1]<=80000;
   for(uint32_t i=0;ok&&i<hdr[1];i++){uint32_t key[2];std::array<float,6> a{};ok=fread(key,4,2,uv)==2&&fread(a.data(),4,6,uv)==6;for(float f:a)if(!std::isfinite(f))ok=false;if(ok)hackneyUV.emplace((uint64_t(key[0])<<32)|key[1],a);}
   ok=ok&&fgetc(uv)==EOF&&hackneyUV.size()==hdr[1];fclose(uv);hackneyAll=all&&ok;return hackneyAll;
 }
 std::array<std::vector<U>,7> narrowClayColour;
 std::array<std::vector<uint8_t>,7> narrowClayMaterial;
 std::array<uint64_t,1440> narrowClayShaded{};
 bool narrowClayTried=false,narrowClayReady=false,narrowDaylight=false;
 bool loadNarrowClay(){
   if(narrowClayTried)return narrowClayReady;narrowClayTried=true;
   FILE*f=fopen(TEEF_MAP_FILE("narrow-clay.texmat"),"rb");if(!f)return false;
   unsigned char header[16]{};bool ok=fread(header,1,16,f)==16&&!memcmp(header,"NCLAY1\0\0",8)&&texmat::Bank::baseSize==64&&header[8]==0&&header[9]==1&&header[10]==0&&header[11]==0&&header[12]==7&&!header[13]&&!header[14]&&!header[15];
   for(int m=0;ok&&m<7;m++){size_t n=256u>>m,n2=n*n;narrowClayColour[m].resize(n2);narrowClayMaterial[m].resize(n2*4);ok=fread(narrowClayColour[m].data(),sizeof(U),n2,f)==n2&&fread(narrowClayMaterial[m].data(),1,n2*4,f)==n2*4;}
   narrowClayReady=ok&&fgetc(f)==EOF;fclose(f);
   if(!narrowClayReady){for(auto&a:narrowClayColour)a.clear();for(auto&a:narrowClayMaterial)a.clear();}return narrowClayReady;
 }
 uint64_t narrowClayPixels()const{uint64_t n=0;for(auto k:narrowClayShaded)n+=k;return n;}

 std::array<std::vector<U>,2> brixtonAds;
 std::array<uint64_t,1440> brixtonAdShaded{};
 bool brixtonAdsTried=false,brixtonAdsReady=false;
 bool loadBrixtonAds(){
    if(brixtonAdsTried)return brixtonAdsReady;brixtonAdsTried=true;
    FILE*f=fopen(TEEF_MAP_FILE("brixton-ads.rgba"),"rb");if(!f)return false;
    const size_t count=384u*544u;
    for(auto& a:brixtonAds){a.resize(count);if(fread(a.data(),sizeof(U),count,f)!=count){fclose(f);for(auto& b:brixtonAds)b.clear();return false;}}
    brixtonAdsReady=fgetc(f)==EOF;fclose(f);if(!brixtonAdsReady)for(auto& b:brixtonAds)b.clear();return brixtonAdsReady;
 }
 uint64_t brixtonAdPixels() const{uint64_t total=0;for(auto n:brixtonAdShaded)total+=n;return total;}

 enum{GROUND=12,SOLID=13,SHADOW=14,BRIXTON_GLASS=66,BRIXTON_AD_A=67,BRIXTON_AD_B=68,BRIXTON_EMIT=69,NARROW_CLAY=70,HIGHBURY_FIRST=71,HIGHBURY_LAST=75,HACKNEY_FIRST=76,HACKNEY_LAST=89,DIESEL_FIRST=90,DIESEL_LAST=109,HATCH_GLASS=110,HATCH_SHADOW=111,HATCH_LAMP_GLASS=112,VEHICLE_GLASS_FIRST=154,VEHICLE_GLASS_LAST=163,HATCH_OVERFLOW_OPAQUE=164}; static bool layeredVehicleID(int tex){return tex>=VEHICLE_GLASS_FIRST&&tex<=VEHICLE_GLASS_LAST;}
 static int vehicleGlassTex(vehicle_texmat::Profile p){return VEHICLE_GLASS_FIRST+int(p);}
 bool vehicleGlassEnabled=!(getenv("TEEF_VEHICLE_GLASS")&&std::string(getenv("TEEF_VEHICLE_GLASS"))=="0");
 // Optional test/source override represents controlled reflected incident radiance only.
 bool vehicleReflectionOverride=false;V vehicleReflectionRadiance{};
 bool vehicleRearPrivacy=getenv("TEEF_VEHICLE_REAR_PRIVACY")&&std::string(getenv("TEEF_VEHICLE_REAR_PRIVACY"))=="1";
 std::vector<U> glassOpaqueSnapshot;std::vector<uint8_t> vehicleGlassMask;
 std::array<uint64_t,1440> vehicleGlassFragments{},vehicleGlassPixels{},vehicleGlassRaysHit{},vehicleGlassRaysMiss{},vehicleGlassTransmittedShift{},vehicleGlassCoalesced{},vehicleGlassOverflow{};
 uint64_t glassCount(const std::array<uint64_t,1440>& q)const{uint64_t n=0;for(auto x:q)n+=x;return n;}
 bool transparentVehicleTex(int tex)const{return vehicleGlassEnabled&&(tex==HATCH_GLASS||layeredVehicleID(tex));}

 static constexpr int extraFirst=15,extraCount=24,extraSize=512;
 static constexpr int riverFirst=42,riverCount=8; bool useRiverMaterials=false;bool riverLightProbe=false;V riverLamp{};float fogRamp=.0033f;
 bool useExtra=false;
 int authored(int requested,int fallback=SOLID)const{return useExtra?requested:fallback;}
 void mipChain(int m,int base){
    for(int j=1;j<7;j++){
       int n=base>>j;auto &b=art[m][j-1],&a=art[m][j];a.resize(n*n);
       for(int y=0;y<n;y++)for(int x=0;x<n;x++){
         int k=4*y*n+x*2;
         auto avg=[](U a,U b){return (a&b)+(((a^b)&0xfefefefe)>>1);};
         a[y*n+x]=avg(avg(b[k],b[k+1]),avg(b[k+2*n],b[k+2*n+1]));
       }
    }
 }
 void readExtraArt(){
#ifdef POLLO_PS4
    const char* path="/app0/assets/misc/art.extra.raw";
#else
    const char* path="assets/art.extra.raw";
#endif
    FILE*f=fopen(path,"rb");if(!f)return;
    constexpr size_t pixels=size_t(extraSize)*extraSize;
    bool ok=fseek(f,0,SEEK_END)==0&&ftell(f)==long(extraCount*pixels*sizeof(U))&&fseek(f,0,SEEK_SET)==0;
    for(int i=0;i<extraCount&&ok;i++){
      auto &base=art[extraFirst+i][0];base.resize(pixels);
      ok=fread(base.data(),sizeof(U),pixels,f)==pixels;
    }
    fclose(f);
    if(!ok){
      for(int i=0;i<extraCount;i++)std::vector<U>().swap(art[extraFirst+i][0]);
      puts("Optional material atlas invalid; using original materials.");
      return;
    }
    for(int i=0;i<extraCount;i++)mipChain(extraFirst+i,extraSize);
    useExtra=true;
 }
 static constexpr int lines=16,maxHeight=2160,resolutions=5;
 std::vector<int> bins[(maxHeight+lines-1)/lines];
 FrameProfile timings;
 // Experimental host GPU lens may reinterpret RGBA alpha as a coverage bit.
 // Untouched scene pixels are transparent here solely as an internal tag;
 // submitted/presented pixels are always opaque.
 bool requestGpuLens=false,gpuLensThisFrame=false;
 bool requestGpuComposite=false,gpuCompositeThisFrame=false;
 // Horizontal bands, packed once per touched HUD band for the persistent GPU layer.
 struct HudBand{int lo=0,hi=0;};
 static constexpr int hudBandRows=36;
 std::array<HudBand,(maxHeight+hudBandRows-1)/hudBandRows> hudDirty{};
 std::vector<U> hudLayer;
 void startGpuHud(){
    hudLayer.resize(image.size());
    for(auto& b:hudDirty)b={width,0};
 }
 void pushGpuHud(int x,int y,V c,float alpha){
    auto& b=hudDirty[y/hudBandRows];
    if(!b.hi){
      const int top=y/hudBandRows*hudBandRows,bottom=min(height,top+hudBandRows);
      std::fill(hudLayer.begin()+size_t(top)*width,hudLayer.begin()+size_t(bottom)*width,0u);
    }
    b.lo=min(b.lo,x);b.hi=max(b.hi,x+1);
    U& p=hudLayer[size_t(y)*width+x];
    const float a=clamp(alpha), left=1-a;
    p=(pack(pix(p)*left+c*a)&0x00ffffffu)|(U(sat(int((p>>24)*left+255*a+.5f)))<<24);
 }
 // Reconstruct the legacy frame after the CPU/GPU path is rejected.
 void redrawCpu(const Game&g){
   const bool wanted=requestGpuComposite;requestGpuComposite=false;draw(g);requestGpuComposite=wanted;
 }
 U scenePixel(U color)const{return gpuLensThisFrame?color&0x00ffffffU:color;}
 inline U lensPixel(U color,int x,int y)const{
    float yy=sq((y-cy)/cy),k=1-.203f*(yy+sq((x-cx)/cx));
    float grain=(rng((unsigned)(y*width+x)+int(t*20)*773)-.5f)*3.25f;
    return pack(pix(color)*k+V{grain,grain,grain});
 }
 void prepareHudPixel(U&color,int x,int y)const{
   if(gpuLensThisFrame&&!(color>>24))color=lensPixel(color,x,y);
 }
 void completeGpuLens(){if(gpuLensThisFrame){raster(true);gpuLensThisFrame=false;}}
 // Worker bands own disjoint rows, including their depth values.
 std::atomic<int> next{0};pthread_t workers[4]{};int workerCount=0,epoch=0,complete=0;
 pthread_mutex_t mutex=PTHREAD_MUTEX_INITIALIZER;
 pthread_cond_t wake=PTHREAD_COND_INITIALIZER,done=PTHREAD_COND_INITIALIZER;
 bool quit=false,lensPass=false;
 static void* worker(void*p){
  auto&f=*(Frame*)p;int seen=0;
  for(;;){
   pthread_mutex_lock(&f.mutex);
   while(seen==f.epoch&&!f.quit)pthread_cond_wait(&f.wake,&f.mutex);
   if(f.quit){pthread_mutex_unlock(&f.mutex);return nullptr;}
   seen=f.epoch;pthread_mutex_unlock(&f.mutex);f.bands();
   pthread_mutex_lock(&f.mutex);if(++f.complete==f.workerCount)pthread_cond_signal(&f.done);pthread_mutex_unlock(&f.mutex);
  }
 }
 int vehicleGlassPass=0;
 void rasterDispatch(bool lens){
    next=0;pthread_mutex_lock(&mutex);lensPass=lens;complete=0;epoch++;pthread_cond_broadcast(&wake);pthread_mutex_unlock(&mutex);
    bands();pthread_mutex_lock(&mutex);
    while(complete<workerCount)pthread_cond_wait(&done,&mutex);
    pthread_mutex_unlock(&mutex);
 }
 void raster(bool lens=false){
    if(lens){vehicleGlassPass=0;rasterDispatch(true);return;}
    vehicleGlassFragments.fill(0);vehicleGlassPixels.fill(0);vehicleGlassRaysHit.fill(0);vehicleGlassRaysMiss.fill(0);vehicleGlassTransmittedShift.fill(0);vehicleGlassCoalesced.fill(0);vehicleGlassOverflow.fill(0);
    bool any=vehicleGlassEnabled&&std::any_of(tris.begin(),tris.end(),[&](const Tri&t){return transparentVehicleTex(t.tex);});
    if(!any){vehicleGlassMask.clear();glassOpaqueSnapshot.clear();vehicleGlassPass=0;rasterDispatch(false);return;}
    vehicleGlassMask.assign(image.size(),0);vehicleGlassPass=1;rasterDispatch(false);
    // Only one immutable image copy; opaque depth remains unmodified during glass transport.
    glassOpaqueSnapshot=image;vehicleGlassPass=2;rasterDispatch(false);
    vehicleGlassPass=0;glassOpaqueSnapshot.clear();
 }
 ~Frame(){pthread_mutex_lock(&mutex);quit=true;pthread_cond_broadcast(&wake);pthread_mutex_unlock(&mutex);
  for(int i=0;i<workerCount;i++)pthread_join(workers[i],nullptr);}
 void resolution(int q){
   static constexpr int widths[]={960,1280,1920,2560,3840};
   res=(q%resolutions+resolutions)%resolutions;width=widths[res];height=width*9/16;
   image.resize(width*height);depth.resize(width*height);cx=width*.5f;cy=height*.5f;
 }
 void readRiverMaterials(){
#ifndef POLLO_PS4
   FILE* in=fopen("assets/thames-materials.rgba","rb");if(!in)return;
   if(fseek(in,0,SEEK_END)||ftell(in)!=long(riverCount*extraSize*extraSize*sizeof(U))||fseek(in,0,SEEK_SET)){fclose(in);return;}
   for(int slot=riverFirst;slot<riverFirst+riverCount;slot++){
      auto& image=art[slot][0];image.resize(extraSize*extraSize);
      if(fread(image.data(),sizeof(U),image.size(),in)!=image.size()){
          fclose(in);
          for(int i=riverFirst;i<riverFirst+riverCount;i++)for(auto& j:art[i])j.clear();
          return;
      }
      mipChain(slot,extraSize);
   }
   fclose(in);useRiverMaterials=true;
#endif
 }
 void readDistrictArt(){
#ifdef TEEF_MAP_IO
    constexpr int DistrictSize=256,DistrictCount=16,DistrictFirst=50;
    constexpr size_t rawSize=DistrictCount*DistrictSize*DistrictSize*sizeof(U);
    FILE* in=fopen(TEEF_MAP_FILE("district-textures.dta"),"rb");if(!in)return;
    unsigned char tag[8];bool ok=fread(tag,1,8,in)==8&&!memcmp(tag,"TEEFDX1\0",8);
    ok=ok&&!fseek(in,0,SEEK_END);const long len=ok?ftell(in):0;
    if(len<=8||len>long(rawSize+65536)||fseek(in,8,SEEK_SET)){fclose(in);return;}
    std::vector<unsigned char> packed(size_t(len)-8);
    ok=fread(packed.data(),1,packed.size(),in)==packed.size();fclose(in);
    std::vector<U> raw(rawSize/sizeof(U));
    if(!ok||len!=1122547||crc32(0,packed.data(),packed.size())!=0x2e063091u||!teef_map_io::block(raw.data(),rawSize,packed.data(),packed.size()))return;
    for(int i=0;i<DistrictCount;i++){
       const auto begin=raw.begin()+size_t(i)*DistrictSize*DistrictSize;
       art[DistrictFirst+i][0].assign(begin,begin+DistrictSize*DistrictSize);
       mipChain(DistrictFirst+i,DistrictSize);
    }
    useDistrictArt=true;
#endif
 }
 struct DistrictProbeTag{};
 Frame(Park&world,DistrictProbeTag):w(world){
    resolution(0);tris.reserve(110000);
    for(int i=0;i<4;i++)if(pthread_create(&workers[workerCount],nullptr,worker,this)==0)workerCount++;
 }
 Frame(Park&world,bool allowExtraArt=true):w(world){
    resolution(2);File f("art.raw");File("font.raw").array(font,1024*1024);
    for(int m=0;m<12;m++){f.array(art[m][0],1024*1024);mipChain(m,1024);}
    if(allowExtraArt){readExtraArt();if(useExtra){readRiverMaterials();}if(texmatBank.enabled())readDistrictArt();}
    tris.reserve(110000);
    for(int i=0;i<4;i++)if(pthread_create(&workers[workerCount],nullptr,worker,this)==0)workerCount++;
 }
 inline U texel(int id,float x,float y,int lod)const{
   int n=(id>=50?256:id>=extraFirst?extraSize:1024)>>lod;int u=int(x*n)&(n-1),v=int(y*n)&(n-1);
   return art[id][lod][v*n+u];
 }
 V camera(V p)const{p=p-eye;return {p.dot(right),-p.dot(up),p.dot(forward)};}
 V screen(V p)const{auto q=camera(p);return {cx+q.x*focus/max(.01f,q.z),cy+q.y*focus/max(.01f,q.z),q.z};}
 bool visible(V p,float r,float range=320)const{
   V d=camera(p);return d.z+r>.09f&&d.z-r<range&&fabsf(d.x)<d.z*cx/focus+r*1.6f&&fabsf(d.y)<d.z*cy/focus+r*1.6f;
 }
 Point project(Point a)const{
    float k=1/a.p.z;a.p={cx+a.p.x*focus*k,cy+a.p.y*focus*k,k};a.u*=k;a.v*=k;a.l=a.l*k;return a;
 }
 void bin(Point a,Point b,Point c,int tex,float lod,TexMatTerms material,V normal){
   if(a.p.y>b.p.y)std::swap(a,b);if(a.p.y>c.p.y)std::swap(a,c);if(b.p.y>c.p.y)std::swap(b,c);
   if(c.p.y<0||a.p.y>=height||c.p.y-a.p.y<.04f||max(a.p.x,max(b.p.x,c.p.x))<0||min(a.p.x,min(b.p.x,c.p.x))>width)return;
   int from=max(0,int(a.p.y)/lines),to=min((height-1)/lines,int(c.p.y)/lines);
   int i=tris.size();tris.push_back({a,b,c,tex,lod,material,normal});
   for(int k=from;k<=to;k++)bins[k].push_back(i);
 }
 void tri(Point a,Point b,Point c,int tex=SOLID,float lod=0){
   if(!vehicleGlassEnabled&&layeredVehicleID(tex))tex=HATCH_GLASS;
   const auto material=(tex>=50&&tex<66)||(tex>=DIESEL_FIRST&&tex<=DIESEL_LAST)||tex==NARROW_CLAY||(tex>=HIGHBURY_FIRST&&tex<=HIGHBURY_LAST)||(tex>=HACKNEY_FIRST&&tex<=HACKNEY_LAST)?texmatTerms(a,b,c,tex):TexMatTerms{};
   V nc=cross(b.p-a.p,c.p-a.p).normal();if(nc.dot(a.p)>0)nc=nc*-1.f;V normal=right*nc.x-up*nc.y+forward*nc.z;
   constexpr float near=.148f;
   if(a.p.z>=near&&b.p.z>=near&&c.p.z>=near){bin(project(a),project(b),project(c),tex,lod,material,normal);return;}
   if(max(a.p.z,max(b.p.z,c.p.z))<near)return;
   Point v[3]={a,b,c},clip[5];int n=0;
   for(int k=0;k<3;k++){
    Point u=v[k],w=v[(k+1)%3];if(u.p.z>=near)clip[n++]=project(u);
    if((u.p.z>=near)!=(w.p.z>=near))clip[n++]=project(u.interpolate(w,(near-u.p.z)/(w.p.z-u.p.z)));
   }
   for(int k=2;k<n;k++)bin(clip[0],clip[k-1],clip[k],tex,lod,material,normal);
 }
 void face(V a,V b,V c,V d,V col,int tex=SOLID,float u=1,float v=1,float lod=.2f){
   Point l={camera(a),0,0,col},r={camera(b),u,0,col},p={camera(c),u,v,col},q={camera(d),0,v,col};
   tri(l,r,p,tex,lod);tri(l,p,q,tex,lod);
 }
 void box(V p,V x,V y,V z,V col,int tex=SOLID){
   V a=p-x-z,b=p+x-z,c=p+x+z,d=p-x+z;
   face(a+y,b+y,b-y,a-y,col*.9f,tex);face(b+y,c+y,c-y,b-y,col*.64f,tex);
   face(d+y,c+y,c-y,d-y,col*.82f,tex);face(a+y,d+y,d-y,a-y,col*.58f,tex);
   face(a+y,b+y,c+y,d+y,col*1.13f,tex);face(a-y,b-y,c-y,d-y,col*.42f,tex);
 }
 void pole(V a,V b,float radius,V col,int tex=SOLID){
    V edge=cross(b-a,a-eye).normal()*radius;
    face(a-edge,a+edge,b+edge,b-edge,col,tex);
 }
 void ball(V p,float r,V col){
    V q=p+Y*r,h=p-Y*r;
    for(int i=0;i<7;i++){
      V a=dir(i*2*pi/7)*r,b=dir((i+1)*2*pi/7)*r;
      face(q,p+a*.87f+Y*(r*.45f),p+b*.87f+Y*(r*.45f),q,col*1.33f);
      face(p+a*.87f+Y*(r*.45f),p+a*.94f-Y*(r*.35f),p+b*.94f-Y*(r*.35f),p+b*.87f+Y*(r*.45f),col*(.76f+a.x*.12f/r));
      face(p+a*.94f-Y*(r*.35f),h,h,p+b*.94f-Y*(r*.35f),col*.6f);
    }
 }
 // Perspective-correct texture and light interpolation over subspans.
 void scan(const Tri&t,int lo,int hi){
   const Point &a=t.a,&b=t.b,&c=t.c;
   float clayUy=0.f,clayVy=0.f,clayZy=0.f;
   if((t.tex>=DIESEL_FIRST&&t.tex<=DIESEL_LAST)||t.tex==NARROW_CLAY||(t.tex>=HIGHBURY_FIRST&&t.tex<=HIGHBURY_LAST)||(t.tex>=HACKNEY_FIRST&&t.tex<=HACKNEY_LAST)){const float det=(b.p.x-a.p.x)*(c.p.y-a.p.y)-(c.p.x-a.p.x)*(b.p.y-a.p.y);
     if(fabsf(det)>1e-8f){auto gy=[&](float A,float B,float C){return ((b.p.x-a.p.x)*(C-A)-(c.p.x-a.p.x)*(B-A))/det;};
       clayUy=gy(a.u,b.u,c.u);clayVy=gy(a.v,b.v,c.v);clayZy=gy(a.p.z,b.p.z,c.p.z);}}
   int y0=max(lo,(int)ceilf(a.p.y-.5f)),y1=min(hi,(int)ceilf(c.p.y-.5f));
   for(int y=y0;y<y1;y++){
     float fy=y+.5f;Point l=a.interpolate(c,(fy-a.p.y)/(c.p.y-a.p.y));
     Point r=fy<b.p.y?a.interpolate(b,(fy-a.p.y)/(b.p.y-a.p.y)):b.interpolate(c,(fy-b.p.y)/(c.p.y-b.p.y));
     if(l.p.x>r.p.x)std::swap(l,r);
     int begin=max(0,int(ceilf(l.p.x-.5f))),end=min(width,int(ceilf(r.p.x-.5f)));if(begin>=end)continue;
     float inv=1.f/(r.p.x-l.p.x);float du=(r.u-l.u)*inv,dv=(r.v-l.v)*inv,dz=(r.p.z-l.p.z)*inv;V dl=(r.l-l.l)*inv;
     float z=l.p.z+(begin+.5f-l.p.x)*dz;
     int offset=y*width;
     for(int x=begin;x<end;x++,z+=dz){
       int i=offset+x;
       if(z<=depth[i]||z<=.0001f)continue;
       float depthM=1.f/z,f=x+.5f-l.p.x;
       V rgb0=(l.l+dl*f)*depthM;
       V world=brixtonMode?eye+forward*depthM+right*((x+.5f-cx)*depthM/focus)-up*((y+.5f-cy)*depthM/focus):V{};
       if(t.tex==BRIXTON_EMIT){V em=brixtonTransport?(rgb0.z>rgb0.x?V{8,45,255}:V{255,205,110}):rgb0*.32f;if(!brixtonEmission.empty())brixtonEmission[i]=rgb0.z>rgb0.x?1:2;image[i]=scenePixel(pack(em));depth[i]=z;continue;}
       // Opt-in district glazing: transparent front faces are composited after
       // opaque depth-tested surfaces; no house-window albedo or depth write.
       if(t.tex==HATCH_SHADOW){
         if(hatchShadowMask.size()==image.size()&&!hatchShadowMask[i]){
           hatchShadowMask[i]=1;image[i]=scenePixel(pack(pix(image[i])*.62f));
         }continue;
       }
       if(t.tex==HATCH_GLASS||t.tex==HATCH_LAMP_GLASS||t.tex==HATCH_OVERFLOW_OPAQUE){
         const bool opaque=t.tex==HATCH_OVERFLOW_OPAQUE||(opaqueVehicleWindows&&t.tex==HATCH_GLASS);
         const V p=eye+forward*depthM+right*((x+.5f-cx)*depthM/focus)-up*((y+.5f-cy)*depthM/focus);
         V view=(eye-p).normal(),n=t.normal;if(n.dot(view)<0)n=n*-1.f;
         float c=clamp(n.dot(view));float fresnel=.04258f+.95742f*powf(1.f-c,5.f);
         V reflection=hatchEnvironment(n*(2.f*c)-view),trans=pix(image[i]);
         float tint=.15f+.80f*sqrtf(clamp(rgb0.x/255.f));
         if(texmatActive()){
           float u=(l.u+du*f)*depthM,v=(l.v+dv*f)*depthM;const uint8_t* texel=texmatBank.sample(74,u,v,0);
           if(texel){++hatchGlassSamples[lo/lines];++texmatShaded[lo/lines];float rough=texel[2]/255.f;reflection=lerp(reflection,V{155,168,181},rough*.15f);tint*=.94f+.06f*texel[3]/255.f;}
         }
         // Thin tinted dielectric; approx path attenuation, no unverified glass thickness/refraction.
         float transmission=powf(tint,1.f/max(.22f,c));
         // Window backing absorbs transmitted radiance. Keep source dielectric
         // Fresnel and TexMat roughness/reflection; do not read the scene behind.
         V col=opaque?mul(rgb0,V{.055f,.075f,.10f})*(1.f-fresnel)+reflection*fresnel:
                       mul(trans,V{.92f,.97f,1.f})*transmission*(1.f-fresnel)+reflection*fresnel;
         image[i]=scenePixel(pack(col));if(opaque)depth[i]=z;continue;
       }
       if(t.tex==BRIXTON_GLASS){
         const float coverage=clamp(t.lod,0.f,1.f);
         const float fog=clamp((depthM-4)*fogRamp,0,.99f);
         const V reflection=lerp(brixtonShade(rgb0,world,t.normal,lo/lines),V{14,26,48},.18f);
         const V transmission=lerp(pix(image[i]),lerp(reflection,haze,fog),coverage);
         image[i]=scenePixel(pack(transmission));continue;
       }
       if(t.tex==BRIXTON_AD_A||t.tex==BRIXTON_AD_B){
         const int ad=t.tex-BRIXTON_AD_A;
         const float u=clamp((l.u+du*f)*depthM),v=clamp((l.v+dv*f)*depthM);
         const int ix=min(383,int(u*384)),iy=min(543,int((1.f-v)*544));
         if(brixtonAdsReady){
            const V photo=pix(brixtonAds[ad][iy*384+ix]);
            rgb0=mul(rgb0,photo)*(1.f/255.f);++brixtonAdShaded[lo/lines];
         }
         const float fog=clamp((depthM-4)*fogRamp,0,.99f);
         if(!brixtonEmission.empty())brixtonEmission[i]=0;image[i]=scenePixel(pack(lerp(brixtonShade(rgb0,world,t.normal,lo/lines),haze,fog)));depth[i]=z;continue;
       }
       if(t.tex==NARROW_CLAY){
         const float u=(l.u+du*f)*depthM,v=(l.v+dv*f)*depthM;
         const float ux=(du-u*dz)*depthM,vx=(dv-v*dz)*depthM,uy=(clayUy-u*clayZy)*depthM,vy=(clayVy-v*clayZy)*depthM;
         const float footprint=256.f*max(hypotf(ux,vx),hypotf(uy,vy));
         const int lod=min(6,max(0,int(floorf(log2f(max(1.f,footprint))))));const unsigned n=256u>>lod;
         if(narrowClayReady){
           const float fx=(u-floorf(u))*n-.5f,fy=(v-floorf(v))*n-.5f;const int ix=int(floorf(fx)),iy=int(floorf(fy));
           const float tx=fx-floorf(fx),ty=fy-floorf(fy);const unsigned x0=unsigned(ix)&(n-1),x1=(x0+1)&(n-1),y0=unsigned(iy)&(n-1),y1=(y0+1)&(n-1);
           const unsigned q[4]={y0*n+x0,y0*n+x1,y1*n+x0,y1*n+x1};
           const float w[4]={(1-tx)*(1-ty),tx*(1-ty),(1-tx)*ty,tx*ty};V col{};float px[4]={};
           for(int j=0;j<4;j++){col=col+pix(narrowClayColour[lod][q[j]])*w[j];for(int c=0;c<4;c++)px[c]+=float(narrowClayMaterial[lod][q[j]*4+c])*w[j];}
           rgb0=mul(rgb0,col)*(1.f/255.f);
           if(texmatActive()){
             const float nx=(float(px[0])-128.f)/127.f,ny=(float(px[1])-128.f)/127.f,nz=sqrtf(max(0.f,1-nx*nx-ny*ny));
             const float ao=float(px[3])/255.f,rough=float(px[2])/255.f;
             const V gn={nx,ny,nz};const auto&m=t.material;
             const float delta=clamp(gn.dot(m.incident))-clamp(m.incident.z);
             const float wide=sq(sq(clamp(gn.dot(m.halfway)))),flatWide=sq(sq(clamp(m.halfway.z)));
             const float shiny=mix(sq(sq(wide))-sq(sq(flatWide)),wide-flatWide,rough);
             const float reflect=clamp(max(rgb0.x,max(rgb0.y,rgb0.z))/150.f);
             const float response=(.74f+.26f*ao)*(1.f+delta*(.29f+.70f*m.direct));
             rgb0=rgb0*response+V{1.f,.90f,.73f}*(shiny*(1-rough)*reflect*m.direct*10.f);
             ++narrowClayShaded[lo/lines];++texmatShaded[lo/lines];
           }
         }else rgb0=mul(rgb0,V{.51f,.34f,.25f});
         const float fog=clamp((depthM-4)*fogRamp,0,.99f);
         image[i]=scenePixel(pack(lerp(routeDusk?brixtonShade(rgb0,world,t.normal,lo/lines):rgb0,haze,fog)));depth[i]=z;continue;
       }
       if(t.tex>=HIGHBURY_FIRST&&t.tex<=HIGHBURY_LAST){
         const int mat=t.tex-HIGHBURY_FIRST;
         const float u=(l.u+du*f)*depthM,v=(l.v+dv*f)*depthM;
         const float ux=(du-u*dz)*depthM,vx=(dv-v*dz)*depthM,uy=(clayUy-u*clayZy)*depthM,vy=(clayVy-v*clayZy)*depthM;
         const float footprint=256.f*max(hypotf(ux,vx),hypotf(uy,vy));
         const int lod=min(6,max(0,int(floorf(log2f(max(1.f,footprint))))));const unsigned n=256u>>lod;
         if(highburyReady[mat]){
           const float fx=(u-floorf(u))*n-.5f,fy=(v-floorf(v))*n-.5f;const int ix=int(floorf(fx)),iy=int(floorf(fy));
           const float tx=fx-floorf(fx),ty=fy-floorf(fy);const unsigned x0=unsigned(ix)&(n-1),x1=(x0+1)&(n-1),y0=unsigned(iy)&(n-1),y1=(y0+1)&(n-1);
           const unsigned q[4]={y0*n+x0,y0*n+x1,y1*n+x0,y1*n+x1};
           const float w[4]={(1-tx)*(1-ty),tx*(1-ty),(1-tx)*ty,tx*ty};V col{};float px[4]={};
           for(int j=0;j<4;j++){col=col+pix(highburyColour[mat][lod][q[j]])*w[j];for(int c=0;c<4;c++)px[c]+=float(highburyMaterial[mat][lod][q[j]*4+c])*w[j];}
           rgb0=mul(rgb0,col)*(1.f/255.f);
           if(texmatActive()){
             const float nx=(float(px[0])-128.f)/127.f,ny=(float(px[1])-128.f)/127.f,nz=sqrtf(max(0.f,1-nx*nx-ny*ny));
             const float ao=float(px[3])/255.f,rough=float(px[2])/255.f;
             const V gn={nx,ny,nz};const auto&m=t.material;
             const float delta=clamp(gn.dot(m.incident))-clamp(m.incident.z);
             const float wide=sq(sq(clamp(gn.dot(m.halfway)))),flatWide=sq(sq(clamp(m.halfway.z)));
             const float shiny=mix(sq(sq(wide))-sq(sq(flatWide)),wide-flatWide,rough);
             const float reflect=clamp(max(rgb0.x,max(rgb0.y,rgb0.z))/150.f);
             const float response=(.74f+.26f*ao)*(1.f+delta*(.29f+.70f*m.direct));
             rgb0=rgb0*response+V{1.f,.90f,.73f}*(shiny*(1-rough)*reflect*m.direct*10.f);
             ++highburySamples[mat][lo/lines];++texmatShaded[lo/lines];
           }
         }else rgb0=V{255.f,0.f,255.f};
         const float fog=clamp((depthM-4)*fogRamp,0,.99f);
         image[i]=scenePixel(pack(lerp(brixtonShade(rgb0,world,t.normal,lo/lines),haze,fog)));depth[i]=z;continue;
       }
       if(t.tex>=HACKNEY_FIRST&&t.tex<=HACKNEY_LAST){
         const int mat=t.tex-HACKNEY_FIRST;
         const float u=(l.u+du*f)*depthM,v=(l.v+dv*f)*depthM;
         const float ux=(du-u*dz)*depthM,vx=(dv-v*dz)*depthM,uy=(clayUy-u*clayZy)*depthM,vy=(clayVy-v*clayZy)*depthM;
         const float footprint=256.f*max(hypotf(ux,vx),hypotf(uy,vy));
         const int lod=min(6,max(0,int(floorf(log2f(max(1.f,footprint))))));const unsigned n=256u>>lod;
         if(hackneyReady[mat]){
           const float fx=(u-floorf(u))*n-.5f,fy=(v-floorf(v))*n-.5f;const int ix=int(floorf(fx)),iy=int(floorf(fy));
           const float tx=fx-floorf(fx),ty=fy-floorf(fy);const unsigned x0=unsigned(ix)&(n-1),x1=(x0+1)&(n-1),y0=unsigned(iy)&(n-1),y1=(y0+1)&(n-1);
           const unsigned q[4]={y0*n+x0,y0*n+x1,y1*n+x0,y1*n+x1};
           const float w[4]={(1-tx)*(1-ty),tx*(1-ty),(1-tx)*ty,tx*ty};V col{};float px[4]={};
           for(int j=0;j<4;j++){col=col+pix(hackneyColour[mat][lod][q[j]])*w[j];for(int c=0;c<4;c++)px[c]+=float(hackneyMaterial[mat][lod][q[j]*4+c])*w[j];}
           rgb0=mul(rgb0,col)*(1.f/255.f);
           if(texmatActive()){
             const float nx=(float(px[0])-128.f)/127.f,ny=(float(px[1])-128.f)/127.f,nz=sqrtf(max(0.f,1-nx*nx-ny*ny));
             const float ao=float(px[3])/255.f,rough=float(px[2])/255.f;
             const V gn={nx,ny,nz};const auto&m=t.material;
             const float delta=clamp(gn.dot(m.incident))-clamp(m.incident.z);
             const float wide=sq(sq(clamp(gn.dot(m.halfway)))),flatWide=sq(sq(clamp(m.halfway.z)));
             const float shiny=mix(sq(sq(wide))-sq(sq(flatWide)),wide-flatWide,rough);
             const float reflect=clamp(max(rgb0.x,max(rgb0.y,rgb0.z))/150.f);
             const float response=(.74f+.26f*ao)*(1.f+delta*(.29f+.70f*m.direct));
             rgb0=rgb0*response+V{1.f,.90f,.73f}*(shiny*(1-rough)*reflect*m.direct*10.f);
             ++hackneySamples[mat][lo/lines];++texmatShaded[lo/lines];
           }
         }else rgb0=V{255.f,0.f,255.f};
         const float fog=clamp((depthM-4)*fogRamp,0,.99f);
         image[i]=scenePixel(pack(lerp(brixtonShade(rgb0,world,t.normal,lo/lines),haze,fog)));depth[i]=z;continue;
       }
       if(t.tex>=DIESEL_FIRST&&t.tex<=DIESEL_LAST){
         const float u=(l.u+du*f)*depthM,v=(l.v+dv*f)*depthM;
         const float ux=(du-u*dz)*depthM,vx=(dv-v*dz)*depthM,uy=(clayUy-u*clayZy)*depthM,vy=(clayVy-v*clayZy)*depthM;
         const float footprint=64.f*max(hypotf(ux,vx),hypotf(uy,vy));
         if(t.lod<=-1.f&&t.lod>=-4.f){
           V src=miniSource(unsigned(-t.lod),u,v,lo/lines)*(1.f/255.f);
           auto lin=[](float c){c=clamp(c);return c<=.04045f?c/12.92f:powf((c+.055f)/1.055f,2.4f);};
           auto srgb=[](float c){c=clamp(c);return 255.f*(c<=.0031308f?12.92f*c:1.055f*powf(c,1.f/2.4f)-.055f);};
           V base{lin(src.x),lin(src.y),lin(src.z)};
           float diffuse=rgb0.x/255.f,specular=rgb0.y/255.f,metal=clamp(rgb0.z/255.f);
           V value=base*(diffuse*(1.f-metal))+lerp(V{1,1,1},base,metal)*specular;
           rgb0={srgb(value.x),srgb(value.y),srgb(value.z)};
         }
         if(texmatActive())rgb0=finishDieselTexmat(rgb0,t.material,66+t.tex-DIESEL_FIRST,u,v,footprint,lo/lines);
         image[i]=scenePixel(pack(rgb0));depth[i]=z;continue;
       }
       if(teef_human::surface(t.tex)){float tu=(l.u+du*f)*depthM,tv=(l.v+dv*f)*depthM;U sample=teef_human::sample(t.tex,tu,tv);if((sample>>24)<102)continue;rgb0=mul(rgb0,pix(sample))*(1.f/255.f);}
       else if(t.tex!=SOLID){
         float u=(l.u+du*f)*depthM,v=(l.v+dv*f)*depthM;
         if(t.tex==SHADOW){
           float alpha=clamp(1-sq(2*u-1)-sq(2*v-1));
           image[i]=scenePixel(pack(pix(image[i])*(1-rgb0.x*alpha*alpha)));continue;
         }
         float footprint=t.lod*depthM*(1280.f/width);
         unsigned bits;memcpy(&bits,&footprint,4);
         int lod=min(6,max(0,int(bits>>23)-127));
         if(t.tex==GROUND){
           int id=w.visualMat(u,v);int m=id<=5?id:id==6?0:id==8?4:id==9?1:0;
           float scale=m==1?.222222f:m==0?.245f:.20f;
           const int accent=id==7?23:id==8?24:id==9?25:id==10?26:id==11?27:-1;
           bool authoredGround=useExtra&&accent>=0;
           U al=texel(authoredGround?accent:m,u*scale,v*scale,lod);
           float high=(al>>24)*.0039f;
           V diff=pix(al);
           if(id==2)diff=mul(diff,V{.78f,.89f,.86f});
           if(id==6){
             float ripple=(texel(authored(22,0),u*.083f+this->t*.0075f,v*.37f,2)&255)/255.f;
             diff=(calmShallows(u,v)?V{45,83,78}:V{31,59,82})*(.67f+ripple*.82f);
           }
           if(!authoredGround&&id==7)diff=diff*1.22f+V{76,69,58};
           if(!authoredGround&&id==10)diff=mul(diff,V{1.31f,.65f,.55f});
           if(!authoredGround&&id==8)diff=diff*1.28f;
           if(!authoredGround&&id==9&&int((u+v)*4)%2==0)diff=diff*.57f;
           if(id!=2&&id!=6&&depthM<40){
             // Low-frequency wet patches interrupt the dry paving and lamplight.
             float puddle=clamp(((texel(4,u*.034f,v*.034f,2)>>8&255)-148.f)*.047f);
             puddle*=clamp((40-depthM)*.1f);
             diff=diff*(1-.23f*puddle)+V{28,40,52}*(puddle*clamp(.22f+high*1.35f));
             high+=puddle*.48f;
           }
           rgb0=mul(diff,rgb0)*(id==6?.79f:1.f)+(id!=2?V{7,10,12}*high:V{});
           if(useLuminar&&useCharacterShadows)
              rgb0=rgb0*(1.f-characterShadows.opacity(u,v));
         }else if(t.tex>=50){
           if(useDistrictArt){
             rgb0=mul(rgb0,V{.52f,.52f,.52f}+pix(texel(t.tex,u,v,lod))*(.68f/255.f));
             if(texmatActive())rgb0=finishTexmat(rgb0,t.material,t.tex,u,v,lod,lo/lines);
           }
         }else{
           U al=texel(t.tex,u,v,lod);float alpha=(al>>24)/255.f;
           if(t.tex>=riverFirst){
             const V sampled=pix(al);
             const V diffuse=mul(sampled,rgb0);
             const float paintedMetal=t.tex==riverFirst+2||t.tex==riverFirst+6||t.tex==riverFirst+7?.14f:.032f;
             rgb0=diffuse+V{34,41,47}*((1-alpha)*paintedMetal);
           }
           else {
           if(t.tex==11&&alpha<.34f)continue;
           if(t.tex>=8&&t.tex<=10)rgb0=mul(rgb0,pix(al))+pix(al)*(alpha*.94f);
           else if(t.tex>=extraFirst)rgb0=mul(rgb0,V{.37f,.37f,.37f}+pix(al)*.0035f);
           else if(t.tex==6)rgb0=rgb0*(.55f+float((al>>8)&255)*.004f);
           else rgb0=mul(rgb0,pix(al));
           }
         }
       }
       float fog=clamp((depthM-4)*fogRamp,0,.99f);
       if(!brixtonEmission.empty())brixtonEmission[i]=0;image[i]=scenePixel(pack(lerp(brixtonShade(rgb0,world,t.normal,lo/lines),haze,fog)));depth[i]=z;
     }
   }
 }
 void contactShadow(V p,V f,float length,float width,float fade){
   auto on=[&](float x,float z){V q=p+f*x+f.side()*z;q.y=w.floor(q)+.048f;return q;};
   face(on(-length,-width),on(-length,width),on(length,width),on(length,-width),{fade,0,0},SHADOW);
 }
 // Vehicle screen-space transport: rasterize exact glass geometry into bounded
 // per-band fragments. All opaque geometry/lights already wrote their colour and depth.
 // Then resolve ordered panes, distinct from the individual TexMat plies within each pane.
 struct VehicleFrag {int pixel;float z;V normal;uint8_t profile;bool reverse;float rough;};
 static constexpr size_t MaxFragmentsPerPixel=8;
 void collectVehicle(const Tri&t,int lo,int hi,std::vector<VehicleFrag>&v,size_t cap,bool&overflow){
   const Point &a=t.a,&b=t.b,&c=t.c;
   int y0=max(lo,(int)ceilf(a.p.y-.5f)),y1=min(hi,(int)ceilf(c.p.y-.5f));
   uint8_t profile=layeredVehicleID(t.tex)?uint8_t(t.tex-VEHICLE_GLASS_FIRST):uint8_t(vehicle_texmat::Profile::Tempered);
   for(int y=y0;y<y1;y++){
     float fy=y+.5f;Point l=a.interpolate(c,(fy-a.p.y)/(c.p.y-a.p.y));
     Point r=fy<b.p.y?a.interpolate(b,(fy-a.p.y)/(b.p.y-a.p.y)):b.interpolate(c,(fy-b.p.y)/(c.p.y-b.p.y));
     if(l.p.x>r.p.x)std::swap(l,r);
     int begin=max(0,int(ceilf(l.p.x-.5f))),end=min(width,int(ceilf(r.p.x-.5f)));if(begin>=end)continue;
     float inv=1.f/(r.p.x-l.p.x),du=(r.u-l.u)*inv,dv=(r.v-l.v)*inv,dz=(r.p.z-l.p.z)*inv;
     float z=l.p.z+(begin+.5f-l.p.x)*dz;int offset=y*width;
     for(int x=begin;x<end;x++,z+=dz){
       int i=offset+x;if(z<=depth[i]||z<=.0001f)continue;
       if(v.size()==cap){overflow=true;return;}
       float m=1.f/z,q=x+.5f-l.p.x,rough=.03f;
       if(texmatActive()){auto p=texmatBank.sample(74,(l.u+du*q)*m,(l.v+dv*q)*m,0);if(p){rough=p[2]/255.f;++hatchGlassSamples[lo/lines];++texmatShaded[lo/lines];}}
       v.push_back({i,z,t.normal,profile,t.lod<0,rough});
     }
   }
 }
 V glassWorld(int i,float reciprocal)const{float m=1.f/reciprocal;int x=i%width,y=i/width;return eye+forward*m+right*((x+.5f-cx)*m/focus)-up*((y+.5f-cy)*m/focus);}
 V vehicleReflected(V at,V d,float rough,int pixel,int band){
   if(vehicleReflectionOverride)return vehicleReflectionRadiance;
   // Depth-aware primary reflected ray. The opaque image is immutable and
   // shared between workers; off-screen misses use the explicit local sky source.
   V env=hatchEnvironment(d);float distance=.045f;
   for(unsigned step=0;step<20;step++,distance*=1.37f){
    V q=at+d*distance,cam=camera(q);if(cam.z<.16f)break;
    auto ss=screen(q);int x=int(ss.x),y=int(ss.y);if(x<0||x>=width||y<0||y>=height)break;
    int j=y*width+x;if(abs(x-pixel%width)+abs(y-pixel/width)<=1)continue;
    float zz=depth[j];if(zz<=.0001f)continue;
    float difference=cam.z-1.f/zz;
    if(difference>=-.025f&&difference<.028f+distance*.14f){++vehicleGlassRaysHit[band];return lerp(pix(glassOpaqueSnapshot[j]),env,rough*.18f);}
   }
   ++vehicleGlassRaysMiss[band];return env;
 }
 static vehicle_texmat::Result glassOptics(uint8_t profile,float cosine,bool reverse){
   constexpr unsigned N=512;
   static const auto lut=[](){std::array<std::array<vehicle_texmat::Result,N+1>,20>a{};
    for(unsigned p=0;p<20;p++){auto st=vehicle_texmat::stack(vehicle_texmat::Profile(p%10));if(p>=10)std::reverse(st.plies.begin(),st.plies.begin()+st.n);for(unsigned i=0;i<=N;i++)a[p][i]=vehicle_texmat::solve(st,std::max(.0001,double(i)/N));}return a;}();
   float x=clamp(cosine)*N;unsigned k=std::min(N-1,unsigned(x));float w=x-k;
   unsigned p=profile+(reverse?10:0);auto a=lut[p][k];auto&b=lut[p][k+1];for(int i=0;i<3;i++){a.R[i]+=(b.R[i]-a.R[i])*w;a.T[i]+=(b.T[i]-a.T[i])*w;a.A[i]=1-a.R[i]-a.T[i];}a.lateralOffsetM+=(b.lateralOffsetM-a.lateralOffsetM)*w;return a;
 }
 static vehicle_texmat::RGB physicalLinear(V v){return {vehicle_texmat::srgbToLinear(v.x/255.),vehicle_texmat::srgbToLinear(v.y/255.),vehicle_texmat::srgbToLinear(v.z/255.)};}
 static V physicalDisplay(vehicle_texmat::RGB v){return {float(255*vehicle_texmat::linearToSrgb(v[0])),float(255*vehicle_texmat::linearToSrgb(v[1])),float(255*vehicle_texmat::linearToSrgb(v[2]))};}
 void resolveVehicleBand(int k,int lo,int hi){
   std::vector<VehicleFrag> g;const size_t cap=size_t(width)*(hi-lo)*MaxFragmentsPerPixel;
   bool overflow=false;for(int i:bins[k])if(transparentVehicleTex(tris[i].tex)){collectVehicle(tris[i],lo,hi,g,cap,overflow);if(overflow)break;}
   if(overflow){++vehicleGlassOverflow[k];for(int i:bins[k])if(transparentVehicleTex(tris[i].tex)){auto old=tris[i];old.tex=HATCH_OVERFLOW_OPAQUE;scan(old,lo,hi);}return;}
   std::sort(g.begin(),g.end(),[](const VehicleFrag&a,const VehicleFrag&b){if(a.pixel!=b.pixel)return a.pixel<b.pixel;if(a.z!=b.z)return a.z<b.z;return a.profile<b.profile;});
   for(size_t i=0;i<g.size();){
    size_t j=i+1;while(j<g.size()&&g[j].pixel==g[i].pixel)++j;int ix=g[i].pixel;vehicleGlassMask[ix]=1;++vehicleGlassPixels[k];
    V prevN{};float prevZ=0;uint8_t prevProfile=255;vehicle_texmat::RGB trans=physicalLinear(pix(image[ix]));
    unsigned distinct=0;for(size_t a=i;a<j;a++){
     auto&q=g[a];auto stack=vehicle_texmat::stack(vehicle_texmat::Profile(q.profile));double thickness=0;for(unsigned b=0;b<stack.n;b++)thickness+=stack.plies[b].thicknessM;
     if(prevProfile==q.profile&&prevZ>0&&std::abs(1.f/q.z-1.f/prevZ)<thickness+.002&&std::abs(q.normal.dot(prevN))>.96f){++vehicleGlassCoalesced[k];continue;}
     prevZ=q.z;prevN=q.normal;prevProfile=q.profile;
     V p=glassWorld(ix,q.z),view=(eye-p).normal(),n=q.normal;if(n.dot(view)<0)n=n*-1.f;float cosine=clamp(n.dot(view));auto opt=glassOptics(q.profile,cosine,q.reverse);
     // A parallel stack exits in its incident direction but displaced laterally.
     // Use the actual opaque depth at the displaced screen ray; never transmit
     // a foreground occluder or sample beyond an observed screen edge.
     if(j==i+1&&distinct==0&&cosine>.15f){V tangent=(view*-1.f+n*cosine).normal();V shifted=p-tangent*float(opt.lateralOffsetM);auto s=screen(shifted);int x=int(s.x),y=int(s.y);
      if(x>=0&&x<width&&y>=0&&y<height){int sample=y*width+x;if(sample!=ix&&depth[sample]<q.z){trans=physicalLinear(pix(glassOpaqueSnapshot[sample]));++vehicleGlassTransmittedShift[k];}}}
     V reflected=n*(2.f*cosine)-view;V light=vehicleReflected(p,reflected,q.rough,ix,k);
     trans=vehicle_texmat::combine(opt,physicalLinear(light),trans);++vehicleGlassFragments[k];++distinct;
    }
    image[ix]=scenePixel(pack(physicalDisplay(trans)));
    // Depth remains the true opaque receiver, not a fake solid window.
    // Existing lighting/emissive masks are preserved for the underlying geometry.
    i=j;
   }
 }
 void bands(){
   while(true){int k=next.fetch_add(1);if(k*lines>=height)break;
    int y=k*lines,h=min(y+lines,height);
    if(lensPass)lensBand(y,h);else if(vehicleGlassPass==2){resolveVehicleBand(k,y,h);}else {
      std::vector<int> glass;
      for(int i:bins[k]){if(vehicleGlassPass==1&&transparentVehicleTex(tris[i].tex))continue;if(tris[i].tex==BRIXTON_GLASS||tris[i].tex==HATCH_LAMP_GLASS||(!opaqueVehicleWindows&&tris[i].tex==HATCH_GLASS))glass.push_back(i);else scan(tris[i],y,h);}
      // Projected p.z is reciprocal depth, so distant glazing is ordered first.
      std::stable_sort(glass.begin(),glass.end(),[&](int a,int b){
         const auto& A=tris[a];const auto& B=tris[b];
         return A.a.p.z+A.b.p.z+A.c.p.z < B.a.p.z+B.b.p.z+B.c.p.z;
      });
      for(int i:glass)scan(tris[i],y,h);
    }
   }
 }
 void lensBand(int lo,int hi);
 void terrain(const Game&);
 void buildings();
 void props();
 void avatar(const Bike&,int);
 void people(const Game&);
 void combatPeople(const Game&);
 void mountingPerson(const Game&);
 void streetDecor(const Game&);
 void streetTraffic(const Game&);
 void eastStreet(const Game&);
 void londonInfrastructure(const Game&);
 void effects(const Game&);
 void hud(const Game&);
 bool standAlone=false,studio=false;
 int civilianDetailSlots=0;
 void tuningUI(const Game&);
 void garages();
 void draw(const Game&g){
   const double frameStart=now();timings={};
   blenderSurveyMeshes=0;
   characterShadows.clear();t=g.time;itemFrom=g.itemFrom;tris.clear();glow.clear();for(auto&b:bins)b.clear();
   gpuCompositeThisFrame=requestGpuComposite&&!g.shop.active();
   gpuLensThisFrame=requestGpuLens&&!gpuCompositeThisFrame&&!g.shop.active();
   if(g.shop.active()){tuningUI(g);timings.overlayMs=(now()-frameStart)*1000;return;}
   const Bike&r=g.r;const bool onFoot=g.fight.active||g.inBikeTransition();
   civilianDetailSlots=onFoot?1:2;
   const V anchor=g.fight.active?g.fight.p:g.inBikeTransition()?teef_bike_transition::pose(w,r,g.bikeTransition).root:r.p;
   rider=anchor;facing=g.fight.active?dir(g.fight.yaw):r.facing();
   V aim=dir(r.yaw+g.pan);float speed=r.v.span();
   V target=r.p+Y*(1.11f+.02f*r.pitch)+aim*1.65f;
   eye=r.p+Y*(1.92f+.31f*clamp(speed/18)+r.hit*.06f*sinf(75*t))-aim*(4.02f+speed*.044f);
   if(g.fight.active){
     aim=facing;
     target=anchor+aim*1.54f+Y*.91f;
     eye=anchor-aim*3.23f+aim.side()*1.21f+Y*2.47f;
   }else if(g.inBikeTransition()){
     const float t=teef_bike_transition::ease(g.bikeTransition.progress());
     const float off=g.bikeTransition.mount?1-t:t;
     target=lerp(target,anchor+facing*1.54f+Y*.91f,off);
     eye=lerp(eye,anchor-facing*3.23f+facing.side()*(g.bikeTransition.side()*.78f)+Y*2.47f,off);
   }
   // Camera obstruction sweep.
   V start=anchor+Y*1.52f;
   for(int i=1;i<=12;i++){V p=lerp(start,eye,i/12.f);if(w.solid[cell(p)]==1){eye=lerp(start,eye,(i-1)*.083333f);break;}}
   eye.y=max(eye.y,w.base(eye.x,eye.z)+.83f);if(surveyCam){eye=surveyEye;target=surveyTarget;}forward=(target-eye).normal();right=forward.side().normal();up=cross(right,forward).normal();
   float bank=onFoot?0.f:-r.roll*.047f;
   right=(right+up*bank).normal();up=cross(right,forward).normal();
   focus=width*(.707f-.065f*clamp(speed/28));haze={30,45,63};
   std::fill(depth.begin(),depth.end(),0.f);
   for(int y=0;y<height;y++){
    float v=clamp((cy-y)/focus+forward.y);
    V c=lerp(haze,{3,7,19},clamp(v*2.52f));std::fill(image.begin()+y*width,image.begin()+(y+1)*width,scenePixel(pack(c)));
   }
   terrain(g);buildings();props();garages();streetDecor(g);
   if(onFoot){
     if(visible(r.p+Y,1.5f,30)){
       const bool was=standAlone;standAlone=true;avatar(r,g.skin);standAlone=was;
       contactShadow(r.p,r.facing(),1.37f,.52f,.68f);
     }
     if(g.fight.active)combatPeople(g);else mountingPerson(g);
   }else avatar(r,g.skin);
   people(g);streetTraffic(g);eastStreet(g);londonInfrastructure(g);
   if(g.mode==HOT)for(auto&b:g.police)if(visible(b.p,2,100))avatar(b,3);
   if(!onFoot)contactShadow(rider,facing,1.73f,.73f,.89f*clamp(1-(rider.y-w.floor(rider))*.42f));
   if(g.mode==HOT)for(auto&b:g.police)if(visible(b.p,2,62))contactShadow(b.p,b.facing(),1.79f,.85f,.89f);
   for(auto&m:g.marks)if(visible(m.home,6,42))contactShadow(m.position(w,t),dir(m.phase),.77f,.51f,.85f);
   const double rasterStart=now();
   raster();const double postStart=now();effects(g);
   if(gpuCompositeThisFrame)startGpuHud();
   if(!surveyCam)hud(g);
   timings={(rasterStart-frameStart)*1000,(postStart-rasterStart)*1000,(now()-postStart)*1000,tris.size(),traces};
 }
};
