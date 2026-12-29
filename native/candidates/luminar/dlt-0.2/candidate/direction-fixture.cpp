#include "render-piccadilly.hpp"
#include "luminar-direction.hpp"
#include <cassert>
#include <fstream>
#include <chrono>
#include <iostream>
#include <iomanip>
using namespace luminar_direction;
double now(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
V vv(Dir x){return {float(x.x),float(x.y),float(x.z)};}V vv(RGB x){return {float(x.r),float(x.g),float(x.b)};}
void ppm(Frame&f,const char* name){std::ofstream out(name,std::ios::binary);out<<"P6\n"<<f.width<<" "<<f.height<<"\n255\n";for(auto x:f.image){unsigned char a[3]={(unsigned char)x,(unsigned char)(x>>8),(unsigned char)(x>>16)};out.write((char*)a,3);}assert(out.good());}
struct Room{
 std::vector<Panel> panels;std::vector<V> tint;std::vector<unsigned> roles;std::vector<Beam> beams;
 void panel(Dir c,Dir u,Dir v,Material m,V t,unsigned role,unsigned grid=32,unsigned medium=0){panels.push_back({c-u*.5-v*.5,u,v,m,medium,grid});tint.push_back(t);roles.push_back(role);}
 Room(bool blocked=false,bool wet=true){
  Material wall{{.65,.65,.65},{},{},.9,1.45}, mirror{{.03,.03,.03},{.88,.88,.88},{},0,1.45},glass{{.015,.015,.015},{.04,.04,.04},{.78,.91,.85},0,1.52}, black{{.02,.02,.02},{},{},1,1.45};
  panel({-3,1.5,0},{2.5,0,2.5},{0,3,0},mirror,{125,139,151},72);
  panel({3,1.5,0},{2.5,0,2.5},{0,3,0},mirror,{125,139,151},72);
  // Medium 1 is a closed plate, with both major faces and all four sides.
  Dir u{2.4*std::cos(.35),0,2.4*std::sin(.35)},v{0,3,0},thick{-.4*std::sin(.35),0,.4*std::cos(.35)},c{-7.5,1.5,0};
  panel(c-thick*.5,u,v,glass,{77,149,128},72,32,1);
  panel(c+thick*.5,u,v,glass,{77,149,128},72,32,1);
  panel(c-u*.5,thick,v,glass,{77,149,128},72,16,1);
  panel(c+u*.5,thick,v,glass,{77,149,128},72,16,1);
  panel(c-v*.5,u,thick,glass,{77,149,128},72,16,1);
  panel(c+v*.5,u,thick,glass,{77,149,128},72,16,1);
  // Independent wall panels: detector receives only spatially resolved ray intersections.
  panel({-7.5,2.1,5},{5.5,0,0},{0,4.2,0},wall,{190,198,188},68,64);
  panel({3,2.1,5},{5.5,0,0},{0,4.2,0},wall,{190,198,188},68,64);
  panel({8,2.1,5},{4.5,0,0},{0,4.2,0},wall,{190,198,188},68,64);
  // Wet material from existing TexMat-DLT cooking; compare same material dry.
  auto m=fromCooked({.36,.31,.26},.6,wet?1:0,false);
  panel({8,0,0},{4,0,0},{0,0,6},m,{130,120,109},71,64);
  panel({-2,0,.5},{15,0,0},{0,0,13},black,{63,67,75},71,32);
  panel({0,1.5,blocked?0.:3.5},{0,0,2.2},{0,3.0,0},black,{82,87,94},72);
  // 3 independent finite collimated aperture beams. Source 0 must reflect twice, source 1 refract twice,
  // source 2 reflects off pavement toward its detector at z=5.
  beams.push_back({{-3.65,1.0,-5},{1.3,0,0},{0,1,0},{0,0,1},{15,7,2},128});
  beams.push_back({{-8.10,1.0,-5},{1.2,0,0},{0,1,0},{0,0,1},{3,12,17},128});
  beams.push_back({{7.35,3,-4.5},{1.3,0,0},{0,.5,0},{0,-.6,1},{18,13,5},128});
 }
};
RGB sum(const Field& f,const Room& r,unsigned panel,unsigned branch,uint64_t gen){RGB x{};for(unsigned i=0;i<=r.panels[panel].grid;i++)for(unsigned j=0;j<=r.panels[panel].grid;j++)x=x+f.flux(panel,i,j,branch,gen);return x;}
double near(RGB a,RGB b){return std::max({std::abs(a.r-b.r),std::abs(a.g-b.g),std::abs(a.b-b.b)});}
void ledger(const Field& f,uint64_t g){
 for(unsigned i=0;i<f.responses(g).size();i++){
  auto& l=f.responses(g)[i].ledger;auto e=l.escaped+l.absorbed+l.diffuse+l.truncated;double err=near(e,{1,1,1});assert(err<1e-9);
  std::cout<<"source="<<i<<" rays="<<l.rays<<" hits="<<l.hits<<" R="<<l.reflected<<" T="<<l.transmitted<<" TIR="<<l.tir<<" energy_residual="<<err<<" diffuse_removed="<<l.diffuse.r<<" escaped="<<l.escaped.r<<" truncated="<<l.truncated.r<<" order_incident=";for(auto q:l.incidents)std::cout<<q.r<<"/";std::cout<<" records="<<f.responses(g)[i].coefficients.size()<<" scalar="<<f.responses(g)[i].coefficients.scalar<<" rgb="<<f.responses(g)[i].coefficients.rgb<<"\n";
 }
}
int main(int argc,char**argv){
 std::cout<<std::setprecision(12);Room room;Field f;Config cfg;auto start=now();assert(f.bake(room.panels,room.beams,cfg,10));std::cout<<"bake_ms="<<(now()-start)*1000<<" cache_bytes="<<f.coefficientBytes(10)<<" dependency_bytes="<<f.dependencyBytes(10)<<" rays="<<f.traceRays<<"\n";ledger(f,10);
 auto mirror=sum(f,room,9,1,10),glass=sum(f,room,8,2,10),wet=sum(f,room,10,1,10);
 std::cout<<"mirror_wall="<<mirror.r<<","<<mirror.g<<","<<mirror.b<<" glass_wall="<<glass.r<<","<<glass.g<<","<<glass.b<<" wet_wall="<<wet.r<<","<<wet.g<<","<<wet.b<<"\n";
 assert(near(mirror,room.beams[0].flux*(.88*.88))<1e-8);assert(glass.g>9&&glass.b>11&&glass.r>1);assert(wet.r>.8);
 assert(sum(f,room,9,0,10).peak()==0&&sum(f,room,8,0,10).peak()==0);
 // Verify expected two-interface Snell displacement against independent analytic expression.
 double a=.35,b=std::asin(std::sin(a)/1.52),shift=.4*std::sin(a-b)/std::cos(b);double mx=0,nn=0;auto& g=room.panels[8];
 for(unsigned y=0;y<=g.grid;y++)for(unsigned x=0;x<=g.grid;x++){double w=f.flux(8,x,y,2,10).g;mx+=(g.p.x+g.u.x*x/g.grid)*w;nn+=w;}
 std::cout<<"glass_centroid_x="<<mx/nn<<" analytic_abs_lateral_shift="<<shift<<" measured_abs_shift="<<std::abs(mx/nn+7.5)<<"\n";assert(std::abs(std::abs(mx/nn+7.5)-shift)<1e-7);
 auto old=f.output(10);const uint64_t rays=f.traceRays;
 auto t=now();for(unsigned j=0;j<256;j++){RGB c{double(j%17),double(j%11),double(j%7)};assert(f.cue(0,c,10));}assert(f.cue(0,room.beams[0].flux,10));double diff=0;for(unsigned i=0;i<old.size();i++)diff=std::max(diff,near(old[i],f.output(10)[i]));assert(diff<1e-9&&rays==f.traceRays);
 std::cout<<"257_cue_ms="<<(now()-t)*1000<<" drift="<<diff<<" no_retrace="<<(rays==f.traceRays)<<"\n";
 auto park=std::make_unique<Park>();auto frame=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});frame->resolution(argc>1?4:1);assert(frame->texmatBank.enabled());frame->focus=frame->width*.78f;frame->t=18;frame->wet=0;frame->fogRamp=0;frame->routeDusk=false;frame->brixtonTransport=false;frame->brixtonMode=true;frame->useLuminar=true;
 frame->eye={0,8.0f,-14};V look={0,1.8f,1.5f};frame->forward=(look-frame->eye).normal();frame->right=frame->forward.side().normal();frame->up=cross(frame->right,frame->forward).normal();
 auto render=[&](const char* label,const Room& r,const Field& field,uint64_t gen,int branches){
  auto& F=*frame;F.tris.clear();for(auto& b:F.bins)b.clear();F.texmatShaded.fill(0);F.dltPixels.fill(0);F.depth.assign(F.width*F.height,0);F.image.assign(F.width*F.height,pack(V{19,23,31}));F.dltMode=2;F.dltReceivers.assign(r.panels.size(),{});
  for(unsigned i=0;i<r.panels.size();i++){auto& p=r.panels[i];unsigned N=p.grid;
   auto point=[&](unsigned x,unsigned y){double X=double(x)/N,Y=double(y)/N;RGB L{};for(unsigned b=0;b<4;b++)if(branches&(1<<b))L=L+field.irradiance(i,x,y,b,gen);return Point{F.camera(vv(p.p+p.u*X+p.v*Y)),float(X*len(p.u)),float(Y*len(p.v)),vv(L)};};
   for(unsigned y=0;y<N;y++)for(unsigned x=0;x<N;x++){auto a=point(x,y),b=point(x+1,y),c=point(x+1,y+1),d=point(x,y+1);int role=Frame::DIESEL_FIRST+r.roles[i]-66;F.tri(a,b,c,role,.03f,int(i),r.tint[i]);F.tri(a,c,d,role,.03f,int(i),r.tint[i]);}
  }F.raster();ppm(F,label);uint64_t writes=0;for(auto x:F.dltPixels)writes+=x;assert(writes>10000);std::cout<<label<<" submitted="<<F.tris.size()<<" texmat="<<F.texmatPixels()<<" DLT="<<writes<<"\n";return F.image;
 };
 auto direct=render("direct.ppm",room,f,10,1);
 auto full=render("directional.ppm",room,f,10,15);auto count=[](const auto&a,const auto&b){size_t n=0;for(unsigned i=0;i<a.size();i++)n+=a[i]!=b[i];return n;};assert(count(direct,full)>1000);std::cout<<"directional_pixel_changes="<<count(direct,full)<<"\n";
 assert(f.cue(0,{2,10,18},10));auto cool=render("cue.ppm",room,f,10,15);std::cout<<"source_cue_pixel_changes="<<count(full,cool)<<"\n";assert(count(full,cool)>1000);assert(f.cue(0,room.beams[0].flux,10));
 // Dynamic geometry epoch invalidates prior responses before rebuild; a bad budget may not serve stale light.
 Room block(true);auto tmove=now();assert(f.movePanel(13,block.panels[13].p,11));double msec=(now()-tmove)*1000;assert(!f.isReady(10)&&!f.cue(0,{1,1,1},10));try{f.flux(9,0,0,1,10);assert(false);}catch(const std::logic_error&){}
 Field rebuilt;auto trebuild=now();assert(rebuilt.bake(block.panels,block.beams,cfg,11));double fullms=(now()-trebuild)*1000;double movediff=0;for(unsigned j=0;j<f.output(11).size();j++)movediff=std::max(movediff,near(f.output(11)[j],rebuilt.output(11)[j]));
 std::cout<<"move_ms="<<msec<<" full_rebuild_ms="<<fullms<<" move_sources="<<f.lastMoveSources<<" of "<<block.beams.size()<<" move_rays="<<f.lastMoveRays<<" full_rays="<<rebuilt.traceRays<<" diff="<<movediff<<"\n";assert(movediff==0&&f.lastMoveSources<block.beams.size()&&f.lastMoveSources>0);
 Field budget;assert(budget.bake(room.panels,room.beams,cfg,10));assert(budget.invalidate(11));Config bad=cfg;bad.maxRays=1;assert(!budget.bake(block.panels,block.beams,bad,11)&&!budget.isReady(11));assert(sum(f,block,9,1,11).peak()==0);assert(near(sum(f,block,8,2,11),glass)<1e-9);ledger(f,11);
 auto blockedDirect=render("blocked-direct.ppm",block,f,11,1),blocked=render("blocked.ppm",block,f,11,15);std::cout<<"blocked_directional_pixels="<<count(blocked,blockedDirect)<<"\n";
 assert(f.movePanel(13,room.panels[13].p,12));auto restored=render("restored.ppm",room,f,12,15);assert(full==restored);std::cout<<"restored_exact="<<(full==restored)<<" builds="<<f.geometryBuilds<<"\n";
 // Dry/wet source response independent from other sources.
 Room dry(false,false);Field d;assert(d.bake(dry.panels,dry.beams,cfg,20));auto et=now();assert(f.editOpaqueMaterial(11,dry.panels[11].m,13));double edms=(now()-et)*1000,ediff=0;for(unsigned j=0;j<f.output(13).size();j++)ediff=std::max(ediff,near(f.output(13)[j],d.output(20)[j]));std::cout<<"material_edit_ms="<<edms<<" sources="<<f.lastMoveSources<<" rays="<<f.lastMoveRays<<" fresh_diff="<<ediff<<"\n";assert(ediff==0&&f.lastMoveSources<3);auto dryFlux=sum(d,dry,10,1,20);std::cout<<"wet_receiver_ratio="<<wet.r/dryFlux.r<<" dry="<<dryFlux.r<<" wet="<<wet.r<<"\n";assert(wet.r>3*dryFlux.r);
 auto dryimg=render("dry.ppm",dry,f,13,15);std::cout<<"wet_dry_pixel_changes="<<count(full,dryimg)<<"\n";assert(count(full,dryimg)>1000);
}
