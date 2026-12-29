#include "render-piccadilly.hpp"
#include "luminar-unified.hpp"
#include "luminar-direction.hpp"
#include <cassert>
#include <fstream>
#include <chrono>
#include <iostream>
#include <iomanip>
using namespace luminar_unified;
double now(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
V vv(Dir x){return {float(x.x),float(x.y),float(x.z)};}V vv(RGB x){return {float(x.r),float(x.g),float(x.b)};}
void ppm(Frame&f,const char* name){std::ofstream out(name,std::ios::binary);out<<"P6\n"<<f.width<<" "<<f.height<<"\n255\n";for(auto x:f.image){unsigned char a[3]={(unsigned char)x,(unsigned char)(x>>8),(unsigned char)(x>>16)};out.write((char*)a,3);}assert(out.good());}
#include "unified-room.hpp"

double near(RGB a,RGB b){return std::max({std::abs(a.r-b.r),std::abs(a.g-b.g),std::abs(a.b-b.b)});}
double diff(const Field&f,const Field&g,uint64_t a,uint64_t b){assert(f.output(a).size()==g.output(b).size());double v=0;for(size_t j=0;j<f.output(a).size();j++)v=std::max(v,near(f.output(a)[j],g.output(b)[j]));return v;}
size_t pixels(const std::vector<U>&a,const std::vector<U>&b){size_t n=0;for(size_t i=0;i<a.size();i++)n+=a[i]!=b[i];return n;}
void ledger(const Field&f,uint64_t generation,bool mixed){
 RGB arriveDR{},arriveRD{},arriveDT{},arriveTD{};
 for(unsigned i=0;i<f.responses(generation).size();i++){
  auto& l=f.responses(generation)[i].ledger;auto e=l.escaped+l.absorbed+l.diffuse+l.truncated;double err=near(e,{1,1,1});assert(err<2e-9);if(mixed)assert(l.diffuse.peak()==0);
  arriveDR=arriveDR+l.transitions[2][0];arriveRD=arriveRD+l.transitions[0][2];arriveDT=arriveDT+l.transitions[2][1];arriveTD=arriveTD+l.transitions[1][2];
  std::cout<<"source "<<i<<" rays "<<l.rays<<" hits "<<l.hits<<" spec "<<l.reflected<<" transmit "<<l.transmitted<<" diffuse_rays "<<l.diffuseRays<<" energy_error "<<err<<" diffuse_removed "<<l.diffuse.r<<" escaped "<<l.escaped.r<<" absorbed "<<l.absorbed.r<<" truncated "<<l.truncated.r<<" launched_D "<<l.diffuseLaunched.r<<" arrival_masks ";for(auto x:l.arrivals)std::cout<<x.r<<"/";std::cout<<" records "<<f.responses(generation)[i].coefficients.size()<<"\n";
 }
 std::cout<<"arrivals_after_DR "<<arriveDR.r<<" RD "<<arriveRD.r<<" DT "<<arriveDT.r<<" TD "<<arriveTD.r<<"\n";
 if(mixed)assert(arriveDR.peak()>0&&arriveRD.peak()>0&&arriveDT.peak()>0&&arriveTD.peak()>0);
}
int main(int argc,char** argv){
 std::cout<<std::setprecision(12);
 bool high=argc>1&&std::string(argv[1])=="high4k";Room r;if(high)for(auto& b:r.beams)b.samples=64;Config c;c.depth=4;c.diffuseSamples=high?8:4;c.cutoff=1e-9;c.maxRays=8000000;c.maxRecords=300000;Field u;double t=now();assert(u.bake(r.panels,r.beams,c,10));std::cout<<"unified_bake_ms "<<1000*(now()-t)<<" rays "<<u.traceRays<<" cache_bytes "<<u.coefficientBytes(10)<<" field_bytes "<<u.output(10).size()*sizeof(RGB)<<" dependency_bytes "<<u.dependencyBytes(10)<<"\n";ledger(u,10,true);
 Config no=c;no.diffuseSamples=0;Field d;assert(d.bake(r.panels,r.beams,no,10));ledger(d,10,false);
 // Independent original 0.2 class compiled against identical 14 actual panels / source samples.
 std::vector<luminar_direction::Panel> op;std::vector<luminar_direction::Beam> ob;
 for(auto&p:r.panels)op.push_back({p.p,p.u,p.v,p.m,p.medium,p.grid});
 for(auto&b:r.beams)ob.push_back({b.p,b.u,b.v,b.d,b.flux,b.samples});
 luminar_direction::Config oc;oc.depth=c.depth;oc.cutoff=c.cutoff;oc.maxRays=c.maxRays;oc.maxRecords=c.maxRecords;
 luminar_direction::Field original;assert(original.bake(op,ob,oc,10));uint64_t oldChecks=0;
 for(unsigned i=0;i<r.panels.size();i++)for(unsigned x=0;x<=r.panels[i].grid;x++)for(unsigned y=0;y<=r.panels[i].grid;y++)for(unsigned b=0;b<4;b++){assert(near(d.flux(i,x,y,b,10),original.flux(i,x,y,b,10))==0);oldChecks++;}
 assert(original.traceRays==d.traceRays);std::cout<<"independent_DLT02_exact_coefficients "<<oldChecks<<" rays "<<d.traceRays<<"\n";
 // Pure directional channels must match exactly. New diffuse branches never feed these keys.
 for(unsigned i=0;i<r.panels.size();i++)for(unsigned x=0;x<=r.panels[i].grid;x++)for(unsigned y=0;y<=r.panels[i].grid;y++)for(unsigned b=0;b<4;b++)assert(near(u.flux(i,x,y,b,10),d.flux(i,x,y,b,10))==0);
 auto park=std::make_unique<Park>();auto frame=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});frame->resolution(argc>1?4:1);assert(frame->texmatBank.enabled());frame->focus=frame->width*.78f;frame->t=18;frame->wet=0;frame->fogRamp=0;frame->routeDusk=false;frame->brixtonTransport=false;frame->brixtonMode=true;frame->useLuminar=true;
 frame->eye={0,8.0f,-14};V look={0,1.8f,1.5f};frame->forward=(look-frame->eye).normal();frame->right=frame->forward.side().normal();frame->up=cross(frame->right,frame->forward).normal();
 auto render=[&](const char* label,const Room& r,const Field& field,uint64_t gen,int branches){
  auto& F=*frame;F.tris.clear();for(auto& b:F.bins)b.clear();F.texmatShaded.fill(0);F.dltPixels.fill(0);F.depth.assign(F.width*F.height,0);F.image.assign(F.width*F.height,pack(V{19,23,31}));F.dltMode=2;F.dltReceivers.assign(r.panels.size(),{});
  for(unsigned i=0;i<r.panels.size();i++){auto& p=r.panels[i];unsigned N=p.grid;
   auto point=[&](unsigned x,unsigned y){double X=double(x)/N,Y=double(y)/N;RGB L{};for(unsigned b=0;b<8;b++)if(branches&(1<<b))L=L+field.irradiance(i,x,y,b,gen);return Point{F.camera(vv(p.p+p.u*X+p.v*Y)),float(X*len(p.u)),float(Y*len(p.v)),vv(L)};};
   for(unsigned y=0;y<N;y++)for(unsigned x=0;x<N;x++){auto a=point(x,y),b=point(x+1,y),c=point(x+1,y+1),d=point(x,y+1);int role=Frame::DIESEL_FIRST+r.roles[i]-66;F.tri(a,b,c,role,.03f,int(i),r.tint[i]);F.tri(a,c,d,role,.03f,int(i),r.tint[i]);}
  }F.raster();ppm(F,label);uint64_t writes=0;for(auto x:F.dltPixels)writes+=x;assert(writes>10000);std::cout<<label<<" submitted "<<F.tris.size()<<" texmat "<<F.texmatPixels()<<" DLT "<<writes<<"\n";return F.image;
 };
 auto direct=render("direct.ppm",r,u,10,1);auto old=render("directional.ppm",r,d,10,15);auto mask=render("directional-masked.ppm",r,u,10,15);assert(old==mask);
 auto combined=render("unified.ppm",r,u,10,255);auto diffuse=render("diffuse-paths.ppm",r,u,10,240);assert(pixels(combined,old)>1000);std::cout<<"directional_control_pixels "<<pixels(old,mask)<<" diffuse_added_pixels "<<pixels(combined,old)<<" total_vs_direct "<<pixels(combined,direct)<<"\n";
 if(high){std::cout<<"high4k_static_only\n";return 0;}
 auto prev=u.output(10);auto nr=u.traceRays;t=now();for(unsigned i=0;i<256;i++)assert(u.cue(0,{double(i%17),double(i%11),double(i%7)},10));assert(u.cue(0,r.beams[0].flux,10));double drift=0;for(size_t i=0;i<prev.size();i++)drift=std::max(drift,near(prev[i],u.output(10)[i]));assert(drift<1e-9&&u.traceRays==nr);std::cout<<"257_cues_ms "<<1000*(now()-t)<<" drift "<<drift<<" unchanged_rays "<<nr<<"\n";
 assert(u.cue(0,{2,10,18},10));auto cue=render("cue.ppm",r,u,10,255);assert(pixels(cue,combined)>1000);assert(u.cue(0,r.beams[0].flux,10));
 Room blocked(true);t=now();assert(u.movePanel(13,blocked.panels[13].p,11));double ms=(now()-t)*1000;Field rebuilt;assert(rebuilt.bake(blocked.panels,blocked.beams,c,11));assert(diff(u,rebuilt,11,11)==0&&!u.isReady(10));std::cout<<"move_exact "<<diff(u,rebuilt,11,11)<<" sources "<<u.lastMoveSources<<" rays "<<u.lastMoveRays<<" fresh "<<rebuilt.traceRays<<" ms "<<ms<<"\n";
 auto obs=render("blocked.ppm",blocked,u,11,255);assert(pixels(obs,combined)>1000);
 assert(u.movePanel(13,r.panels[13].p,12));assert(render("restored.ppm",r,u,12,255)==combined);
 Room dry(false,false);assert(u.editOpaqueMaterial(11,dry.panels[11].m,13));Field f;assert(f.bake(dry.panels,dry.beams,c,13));assert(diff(u,f,13,13)==0);auto dryimg=render("dry.ppm",dry,u,13,255);std::cout<<"wet_dry_changed "<<pixels(dryimg,combined)<<" material_sources "<<u.lastMoveSources<<" rays "<<u.lastMoveRays<<"\n";assert(pixels(dryimg,combined)>1000);
}
