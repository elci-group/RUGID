#include <render.hpp>
#include "mesh-retina.hpp"
#include <cassert>
#include <cstdio>
#include <memory>
using namespace meshret;
double now(){return 0;}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
V fv(Vec p){return{float(p.x),float(p.y),float(p.z)};}
struct Result{std::vector<U>rgb;std::vector<float>depth;uint64_t tris=0,texmat=0,rays=0,blocked=0;};
std::shared_ptr<const Mesh>floorMesh(){
 Triangle a{{-5,0,-5},{5,0,-5},{5,0,4},950001,950001,{137,143,146},0,0,0,false},b{{-5,0,-5},{5,0,4},{-5,0,4},950002,950001,{137,143,146},0,0,0,false};
 return std::make_shared<const Mesh>(std::vector<Triangle>{a,b});
}
struct Native{
 std::unique_ptr<Park> pk=std::make_unique<Park>();std::unique_ptr<Frame> f=std::make_unique<Frame>(*pk,Frame::DistrictProbeTag{});
 Native(){f->resolution(1);assert(f->texmatBank.enabled());f->focus=1280/(2*tan(52*retina::deg));f->fogRamp=0;}
 Eye align(Eye e){
  f->eye=fv(e.p);f->forward=fv(e.f).normal();f->right=fv(e.r).normal();f->up=fv(e.u).normal();f->cx=640;f->cy=360;
  return Eye({f->eye.x,f->eye.y,f->eye.z},{f->forward.x,f->forward.y,f->forward.z},{f->up.x,f->up.y,f->up.z});
 }
 Result draw(const Snapshot&s,Eye e,bool shade=true){
  align(e);f->tris.clear();for(auto&b:f->bins)b.clear();f->image.assign(1280*720,pack({42,54,64}));f->depth.assign(f->image.size(),0);f->brixtonEmission.assign(f->image.size(),0);f->brixtonLit.fill(0);f->texmatShaded.fill(0);
  f->brixtonMode=true;f->brixtonTransport=shade;f->highburyDay=true;f->routeDusk=false;f->useLuminar=true;f->municipal4Texmat=shade;
  if(shade){f->brixtonField=brixton::Field{};f->brixtonField.step=.45f;f->brixtonField.lamps={{{-2,3.5f,-2},{.95f,.91f,.82f},6,.9f,false},{{2,3.0f,1.5f},{.62f,.78f,1.f},5,.6f,false}};
   for(auto inst:s.instances())for(auto&t:inst.mesh->triangles())if(!t.unresolved)f->brixtonField.add(fv(t.a+inst.offset),fv(t.b+inst.offset),fv(t.c+inst.offset));
   f->regionalLights.clear();for(auto&l:f->brixtonField.lamps)f->regionalLights.push_back({l.p,l.radius});f->brixtonField.bake();}
  for(auto inst:s.instances())for(auto&t:inst.mesh->triangles()){
   assert(!t.unresolved);V col{float(t.rgb.r),float(t.rgb.g),float(t.rgb.b)};auto point=[&](Vec v,int i){return Point{f->camera(fv(v+inst.offset)),t.uv[i*2],t.uv[i*2+1],col};};
   int tex=(shade&&t.flag==0&&municipal4::page(t.role)>=0&&t.surface!=950001)?Frame::MUNICIPAL4_MAT_FIRST+t.role:Frame::SOLID;
   f->tri(point(t.a,0),point(t.b,1),point(t.c,2),tex,.03f);
  }
  f->raster();uint64_t n=0;for(auto x:f->texmatShaded)n+=x;return {f->image,f->depth,f->tris.size(),n,shade?f->brixtonField.rays:0,shade?f->brixtonField.blocked:0};
 }
 Vec ray(Eye e,int x,int y)const{return (e.f+e.r*((x+.5-f->cx)/f->focus)+e.u*((f->cy-y-.5)/f->focus)).unit();}
};
struct Audit{uint64_t total=0,depthMatch=0,expectedMiss=0,rasterMiss=0,wrongDepth=0,stable=0,stableMatch=0;double maxError=0,stableError=0;};
Audit audit(Native&n,const Snapshot&s,Eye eye,const Result&r){
 Audit a;Count count;auto test=[&](int x,int y){
  if(x<1||x>=1279||y<1||y>=719)return;auto dir=n.ray(eye,x,y);auto h=s.nearest(eye.p,dir,count,s.generation());float z=r.depth[y*1280+x];a.total++;
  bool match=false;double error=0;if(!h.primitive&&z==0)match=true;
  else if(!h.primitive)a.expectedMiss++;
  else if(z==0)a.rasterMiss++;
  else{double expected=h.distance*dir.dot(eye.f);error=fabs(expected-1./z);a.maxError=std::max(a.maxError,error);if(error<.002)match=true;else a.wrongDepth++;}
  a.depthMatch+=match;
  // Independent stable-pixel subset: check complete one-pixel neighborhood
  // against BVH, reject silhouette/edge/occluded depth discontinuities.
  bool stable=h.primitive&&z>0;
  for(auto d:{std::pair<int,int>{-1,0},{1,0},{0,-1},{0,1}}){if(!stable)break;auto q=s.nearest(eye.p,n.ray(eye,x+d.first,y+d.second),count,s.generation());stable=q.primitive==h.primitive&&fabs(q.distance-h.distance)<.08;}
  if(stable){a.stable++;a.stableMatch+=match;a.stableError=std::max(a.stableError,error);}
 };
 for(auto p:retina::lattice()){int x=int(floor(640+n.f->focus*tan(p.x*retina::deg))),y=int(floor(360-n.f->focus*tan(p.y*retina::deg)));test(x,y);}
 for(int y=15;y<705;y+=17)for(int x=15;x<1265;x+=17)test(x,y);
 return a;
}
void copyHalf(std::vector<unsigned char>&rgb,const Result&r,int column){
 for(int y=0;y<360;y++)for(int x=0;x<640;x++){U q=r.rgb[(y*2)*1280+x*2];size_t i=3*(y*1280+column*640+x);rgb[i]=q;rgb[i+1]=q>>8;rgb[i+2]=q>>16;}
}
void evidence(std::vector<unsigned char>&rgb,const retina::Frame&r,int col){
 for(int y=370;y<720;y++)for(int x=col*640;x<(col+1)*640;x++){size_t i=3*(y*1280+x);rgb[i]=17;rgb[i+1]=27;rgb[i+2]=35;}
 auto dot=[&](int x,int y,int rad,Color c){for(int a=-rad;a<=rad;a++)for(int b=-rad;b<=rad;b++)if(a*a+b*b<=rad*rad&&x+a>=col*640&&x+a<(col+1)*640&&y+b>=370&&y+b<720){size_t k=3*((y+b)*1280+x+a);rgb[k]=c.r;rgb[k+1]=c.g;rgb[k+2]=c.b;}};
 for(auto s:r.samples){int x=col*640+320+int(s.dir.x*4.7),y=543-int(s.dir.y*3.9);dot(x,y,s.dir.zone==0?3:s.dir.zone==1?4:6,s.rgb);}
}
int main(int argc,char**argv){
 assert(argc==2);auto homes=readShelters(argv[1],Import::OpaqueOnly);auto f=fixture(homes[0]);auto ground=floorMesh();Snapshot blocked(200,{{f.station,{}},{f.panel,f.blockedOffset},{ground,{}}}),clear(201,{{f.station,{}},{f.panel,f.revealedOffset},{ground,{}}});
 Native n;auto eye=n.align(f.eye);auto a=n.draw(blocked,eye),b=n.draw(clear,eye),br=n.draw(clear,eye);assert(b.rgb==br.rgb&&b.depth==br.depth);
 auto before=observe(blocked,eye,0,200,1),after=observe(clear,eye,0,201,4);
 auto count=[](auto&f,uint32_t token){unsigned n=0;for(auto s:f.samples)n+=s.observed==token;return n;};assert(count(before,f.target)==0&&count(after,f.target)>0);
 uint64_t changed=0;for(size_t i=0;i<a.rgb.size();i++)changed+=a.rgb[i]!=b.rgb[i];assert(changed>0&&a.texmat>0&&b.texmat>0);
 auto q0=audit(n,blocked,eye,a),q1=audit(n,clear,eye,b);
 for(auto [name,q]:{std::pair<const char*,Audit>{"blocked",q0},{"revealed",q1}})printf("%s native_pixel_depth_probes=%llu all_matches_2mm=%llu missing_bvh=%llu missing_raster=%llu differing_depth=%llu max_matched_surface_depth_difference_m=%.8g stable_surface_probes=%llu stable_matches=%llu stable_max_error_m=%.8g\n",name,(unsigned long long)q.total,(unsigned long long)q.depthMatch,(unsigned long long)q.expectedMiss,(unsigned long long)q.rasterMiss,(unsigned long long)q.wrongDepth,q.maxError,(unsigned long long)q.stable,(unsigned long long)q.stableMatch,q.stableError);
 printf("source_opaque_triangles=%zu moving_panel_triangles=%zu stage_floor_triangles=2 raster_submissions_before=%llu after=%llu target_source_face_samples_before=%u after=%u native_rgb_changed_pixels=%llu texmat_samples_before=%llu after=%llu luminar_rays_before=%llu blocked=%llu after=%llu blocked=%llu replay_rgb_depth_exact=1\n",f.station->triangles().size(),f.panel->triangles().size(),(unsigned long long)a.tris,(unsigned long long)b.tris,count(before,f.target),count(after,f.target),(unsigned long long)changed,(unsigned long long)a.texmat,(unsigned long long)b.texmat,(unsigned long long)a.rays,(unsigned long long)a.blocked,(unsigned long long)b.rays,(unsigned long long)b.blocked);
 // Existing source native image RGB8, before review captions; state and
 // delta transport exact. No image pixels inferred from ray colors.
 auto raw=[](auto&r){retina::Bytes out;out.resize(r.rgb.size()*3);for(size_t i=0;i<r.rgb.size();i++){out[3*i]=r.rgb[i];out[3*i+1]=r.rgb[i]>>8;out[3*i+2]=r.rgb[i]>>16;}return out;};
 auto ar=raw(a),bk=raw(b);auto ar1=retina::imageRGB(1280,720,ar),bk1=retina::imageRGB(1280,720,bk);auto delta=retina::delta(ar1,bk1);assert(retina::imagePixels(retina::applyDelta(ar1,delta),1280,720)==bk);printf("native_rgb_input_exact_bytes=%zu delta_bytes=%zu exact=1\n",ar.size()+bk.size(),delta.size());
 std::vector<unsigned char>review(1280*720*3);copyHalf(review,a,0);copyHalf(review,b,1);evidence(review,before,0);evidence(review,after,1);
 FILE*out=popen("ffmpeg -v error -y -f rawvideo -pix_fmt rgb24 -s 1280x720 -i - -frames:v 1 -vf \"drawbox=x=0:y=0:w=iw:h=44:c=0x182932:t=fill,drawtext=text='RETINA 0.2  /  NATIVE SOURCE MESH':fontsize=23:x=24:y=10:fontcolor=white,drawtext=text='BEFORE  /  source housing occludes':fontsize=20:x=24:y=330:fontcolor=white:box=1:boxcolor=0x182932@0.94:boxborderw=7,drawtext=text='AFTER  /  same housing moved aside':fontsize=20:x=660:y=330:fontcolor=white:box=1:boxcolor=0x182932@0.94:boxborderw=7,drawtext=text='311 actual ray returns  /  unsampled gaps remain dark':fontsize=18:x=24:y=384:fontcolor=white,drawtext=text='Source geometry only - unresolved glazing excluded from this fixture':fontsize=16:x=24:y=687:fontcolor=0xc0e4da\" -q:v 3 -threads 1 RUGID-Retina-Mesh-Review.jpg","w");assert(out&&fwrite(review.data(),1,review.size(),out)==review.size()&&pclose(out)==0);
}
