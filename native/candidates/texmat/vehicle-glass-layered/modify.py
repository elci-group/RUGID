from pathlib import Path
p=Path('src/render-piccadilly.hpp');s=p.read_text()
s=s.replace('#include "texmat-dlt.hpp"','#include "texmat-dlt.hpp"\n#include "layered-vehicle-texmat.hpp"')
s=s.replace('CAR_LAMP=153};','CAR_LAMP=153,VEHICLE_OLD_GLASS=CAR_FIRST+1,VEHICLE_GLASS_FIRST=154,VEHICLE_GLASS_LAST=159};\n static bool layeredVehicleID(int tex){return tex>=VEHICLE_GLASS_FIRST&&tex<=VEHICLE_GLASS_LAST;}\n static int vehicleGlassTex(vehicle_texmat::Profile p){return VEHICLE_GLASS_FIRST+int(p);}\n bool vehicleGlassEnabled=!(getenv("TEEF_VEHICLE_GLASS")&&std::string(getenv("TEEF_VEHICLE_GLASS"))=="0");\n // Optional test/source override represents controlled reflected incident radiance only.\n bool vehicleReflectionOverride=false;V vehicleReflectionRadiance{};\n std::vector<U> glassOpaqueSnapshot;std::vector<uint8_t> vehicleGlassMask;\n std::array<uint64_t,1440> vehicleGlassFragments{},vehicleGlassPixels{},vehicleGlassRaysHit{},vehicleGlassRaysMiss{},vehicleGlassTransmittedShift{},vehicleGlassCoalesced{},vehicleGlassOverflow{};\n uint64_t glassCount(const std::array<uint64_t,1440>& q)const{uint64_t n=0;for(auto x:q)n+=x;return n;}\n bool transparentVehicleTex(int tex)const{return vehicleGlassEnabled&&(tex==VEHICLE_OLD_GLASS||layeredVehicleID(tex));}')
# profile lookup; reserve old behavior for disabled exactly
s=s.replace('const auto material=(tex>=50','if(!vehicleGlassEnabled&&layeredVehicleID(tex))tex=VEHICLE_OLD_GLASS;\n   const auto material=(layeredVehicleID(tex))||(tex>=50',1)
# explicit two-pass dispatch
old=''' void raster(bool lens=false){
    next=0;pthread_mutex_lock(&mutex);lensPass=lens;complete=0;epoch++;pthread_cond_broadcast(&wake);pthread_mutex_unlock(&mutex);
    bands();pthread_mutex_lock(&mutex);
    while(complete<workerCount)pthread_cond_wait(&done,&mutex);
    pthread_mutex_unlock(&mutex);
 }'''
new=''' int vehicleGlassPass=0;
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
 }'''
assert old in s;s=s.replace(old,new)
insert=''' // Vehicle screen-space transport: rasterize exact glass geometry into bounded
 // per-band fragments. All opaque geometry/lights already wrote their colour and depth.
 // Then resolve ordered panes, distinct from the individual TexMat plies within each pane.
 struct VehicleFrag {int pixel;float z;V normal;uint8_t profile;float rough;};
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
       if(texmatActive()){auto p=texmatBank.sample(79,(l.u+du*q)*m,(l.v+dv*q)*m,0);if(p){rough=p[2]/255.f;++carMaterialPixels[lo/lines];++texmatShaded[lo/lines];}}
       v.push_back({i,z,t.normal,profile,rough});
     }
   }
 }
 V glassWorld(int i,float reciprocal)const{float m=1.f/reciprocal;int x=i%width,y=i/width;return eye+forward*m+right*((x+.5f-cx)*m/focus)-up*((y+.5f-cy)*m/focus);}
 V vehicleReflected(V at,V d,float rough,int pixel,int band){
   if(vehicleReflectionOverride)return vehicleReflectionRadiance;
   // Depth-aware primary reflected ray. The opaque image is immutable and
   // shared between workers; off-screen misses use the explicit local sky source.
   V env=haze;float distance=.045f;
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
 static vehicle_texmat::Result glassOptics(uint8_t profile,float cosine){
   constexpr unsigned N=512;
   static const auto lut=[](){std::array<std::array<vehicle_texmat::Result,N+1>,6>a{};
    for(unsigned p=0;p<6;p++)for(unsigned i=0;i<=N;i++)a[p][i]=vehicle_texmat::solve(vehicle_texmat::stack(vehicle_texmat::Profile(p)),std::max(.0001,double(i)/N));return a;}();
   float x=clamp(cosine)*N;unsigned k=std::min(N-1,unsigned(x));float w=x-k;
   auto a=lut[profile][k];auto&b=lut[profile][k+1];for(int i=0;i<3;i++){a.R[i]+=(b.R[i]-a.R[i])*w;a.T[i]+=(b.T[i]-a.T[i])*w;a.A[i]=1-a.R[i]-a.T[i];}a.lateralOffsetM+=(b.lateralOffsetM-a.lateralOffsetM)*w;return a;
 }
 static vehicle_texmat::RGB physicalLinear(V v){return {vehicle_texmat::srgbToLinear(v.x/255.),vehicle_texmat::srgbToLinear(v.y/255.),vehicle_texmat::srgbToLinear(v.z/255.)};}
 static V physicalDisplay(vehicle_texmat::RGB v){return {float(255*vehicle_texmat::linearToSrgb(v[0])),float(255*vehicle_texmat::linearToSrgb(v[1])),float(255*vehicle_texmat::linearToSrgb(v[2]))};}
 void resolveVehicleBand(int k,int lo,int hi){
   std::vector<VehicleFrag> g;const size_t cap=size_t(width)*(hi-lo)*MaxFragmentsPerPixel;
   bool overflow=false;for(int i:bins[k])if(transparentVehicleTex(tris[i].tex)){collectVehicle(tris[i],lo,hi,g,cap,overflow);if(overflow)break;}
   if(overflow){++vehicleGlassOverflow[k];for(int i:bins[k])if(transparentVehicleTex(tris[i].tex)){auto old=tris[i];old.tex=VEHICLE_OLD_GLASS;scan(old,lo,hi);}return;}
   std::sort(g.begin(),g.end(),[](const VehicleFrag&a,const VehicleFrag&b){if(a.pixel!=b.pixel)return a.pixel<b.pixel;if(a.z!=b.z)return a.z<b.z;return a.profile<b.profile;});
   for(size_t i=0;i<g.size();){
    size_t j=i+1;while(j<g.size()&&g[j].pixel==g[i].pixel)++j;int ix=g[i].pixel;vehicleGlassMask[ix]=1;++vehicleGlassPixels[k];
    V prevN{};float prevZ=0;uint8_t prevProfile=255;vehicle_texmat::RGB trans=physicalLinear(pix(image[ix]));
    unsigned distinct=0;for(size_t a=i;a<j;a++){
     auto&q=g[a];auto stack=vehicle_texmat::stack(vehicle_texmat::Profile(q.profile));double thickness=0;for(unsigned b=0;b<stack.n;b++)thickness+=stack.plies[b].thicknessM;
     if(prevProfile==q.profile&&prevZ>0&&std::abs(1.f/q.z-1.f/prevZ)<thickness+.002&&std::abs(q.normal.dot(prevN))>.96f){++vehicleGlassCoalesced[k];continue;}
     prevZ=q.z;prevN=q.normal;prevProfile=q.profile;
     V p=glassWorld(ix,q.z),view=(eye-p).normal(),n=q.normal;if(n.dot(view)<0)n=n*-1.f;float cosine=clamp(n.dot(view));auto opt=glassOptics(q.profile,cosine);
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
'''
marker=' void bands(){';assert marker in s;s=s.replace(marker,insert+marker)
s=s.replace('if(lensPass)lensBand(y,h);else {\n      std::vector<int> glass;', 'if(lensPass)lensBand(y,h);else if(vehicleGlassPass==2){resolveVehicleBand(k,y,h);}else {\n      std::vector<int> glass;')
s=s.replace('for(int i:bins[k]){if(tris[i].tex==BRIXTON_GLASS)glass.push_back(i);else scan(tris[i],y,h);}', 'for(int i:bins[k]){if(vehicleGlassPass==1&&transparentVehicleTex(tris[i].tex))continue;if(tris[i].tex==BRIXTON_GLASS)glass.push_back(i);else scan(tris[i],y,h);}')
p.write_text(s)
# Actual role79 fleet path. Explicit known source windows only, not lamp or trim.
p=Path('src/multifleet.hpp');s=p.read_text().replace('t.role==79?Frame::VEHICLE_OPAQUE_GLASS:Frame::CAR_FIRST+int(std::clamp<int>(t.role,78,90))-78','Frame::CAR_FIRST+int(std::clamp<int>(t.role,78,90))-78')
s=s.replace('if(t.lamp>=2&&t.lamp<=9){','if(t.role==79&&t.lamp==0&&f.vehicleGlassEnabled){V mid=(p[0]+p[1]+p[2])*(1.f/3);float localX=(mid.x-at.x)*c+(mid.z-at.z)*s;float localNx=n.x*c+n.z*s;tex=Frame::vehicleGlassTex(vehicle_texmat::classify(localX,localNx,extent.x,two,name=="Tesla"||name=="Patrol",name=="Bus"));}\n   if(t.lamp>=2&&t.lamp<=9){')
p.write_text(s)
# MINI exact roughness discriminator preserved as prior source-specific audit.
p=Path('src/adapters/fleetdraw.hpp');s=p.read_text().replace('unsigned char tag,role;','unsigned char tag,role;bool window=false;')
s=s.replace('if((p[5]&3)==1){if(p[6]==31)continue; t.base={58,76,91};}','if((p[5]&3)==1){if(p[6]==31)continue;if(p[6]!=38)return false;t.window=true;t.base={58,76,91};}')
s=s.replace('int tex=Frame::CAR_FIRST+t.role-73;','int tex=Frame::CAR_FIRST+t.role-73;if(t.window&&f.vehicleGlassEnabled){V mid=(t.p[0]+t.p[1]+t.p[2])*(1.f/3);float nx=n.x*c+n.z*s;tex=Frame::vehicleGlassTex(vehicle_texmat::classify(mid.x,nx,1.95,false,false));}')
p.write_text(s)
