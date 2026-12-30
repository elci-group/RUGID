#include <render.hpp>
#include "literacy.hpp"
#include <cassert>
#include <cstdio>
#include <memory>
#include <chrono>
using namespace literacy;
namespace mr=meshret;namespace rt=retina;
double now(){return 0;}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
V fv(Vec p){return{float(p.x),float(p.y),float(p.z)};}
constexpr uint32_t paper=10040,pad=910001;constexpr Vec boardShift{-1.40,-.12,-.24};constexpr double signZ=.3968;
const char*pattern(char c){
 switch(c){
  case 'M':return "10001""11011""10101""10101""10001""10001""10001";
  case 'O':return "01110""10001""10001""10001""10001""10001""01110";
  case 'V':return "10001""10001""10001""10001""10001""01010""00100";
  case 'E':return "11111""10000""10000""11110""10000""10000""11111";
  case 'W':return "10001""10001""10001""10101""10101""11011""10001";
  case 'A':return "01110""10001""10001""11111""10001""10001""10001";
  case 'I':return "11111""00100""00100""00100""00100""00100""11111";
  case 'T':return "11111""00100""00100""00100""00100""00100""00100";
  case 'N':return "10001""11001""10101""10011""10001""10001""10001";
  default:throw std::invalid_argument("test glyph");
 }
}
Rect glyphRect(int i){return {paper,{.32+i*.22,1.53,signZ},{1,0,0},{0,1,0},{0,0,-1},.184,.315};}
Rect signField(){return {paper,{.65,1.53,signZ},{1,0,0},{0,1,0},{0,0,-1},.974,.740};}
Rect matRect(){return {pad,{.65+boardShift.x,1.53+boardShift.y,.405+boardShift.z},{1,0,0},{0,1,0},{0,0,-1},.74,.53};}
std::shared_ptr<const mr::Mesh> station(const mr::Asset&a,std::string word,bool ink=true){
 assert(word.size()==4);auto tris=a.triangles;uint32_t id=1200000;
 Color base{};for(auto t:tris)if(t.surface==paper){base=t.rgb;break;}assert(base.r>80);
 for(int i=0;i<4;i++){auto r=glyphRect(i);const char*g=pattern(word[i]);
  for(int y=0;y<7;y++)for(int x=0;x<5;x++)if(g[y*5+x]=='1'){
   double u=(x+.5)/5.-.5,v=.5-(y+.5)/7.;double hx=.45/5,hy=.45/7;
   Vec a=r.point(u-hx,v-hy),b=r.point(u+hx,v-hy),c=r.point(u+hx,v+hy),d=r.point(u-hx,v+hy);a.z=b.z=c.z=d.z=signZ-.0015;
   Color color=ink?Color{25,31,36}:base;
   auto tri=[&](Vec a,Vec b,Vec c){mr::Triangle t;t.a=a;t.b=b;t.c=c;t.primitive=++id;t.surface=paper;t.role=11;t.rgb=color;t.uv={0,0,1,0,1,1};tris.push_back(t);};
   tri(a,b,c);tri(a,c,d);
  }}
 return std::make_shared<const mr::Mesh>(std::move(tris));
}
std::shared_ptr<const mr::Mesh> materialBoard(const mr::Asset&a,uint16_t role){
 std::vector<mr::Triangle>t;for(auto p:a.triangles)if(p.object==11){p.primitive=910000+uint32_t(t.size()+1);p.surface=pad;p.role=role;p.flag=0;p.rgb={151,151,151};t.push_back(p);}
 assert(t.size()==108);return std::make_shared<const mr::Mesh>(std::move(t));
}
Sign sign(uint64_t gen,std::string word,std::shared_ptr<const mr::Mesh>owner){Sign a;a.generation=gen;a.owner=owner;a.field=signField();uint32_t id=1200000;for(int i=0;i<4;i++){auto g=pattern(word[i]);unsigned n=0;for(int k=0;k<35;k++)n+=g[k]=='1';a.regions.push_back({glyphRect(i),word[i],id+1,id+n*2});id+=n*2;}a.validate();return a;}
struct LD{long double x,y,z;LD operator+(LD q)const{return{x+q.x,y+q.y,z+q.z};}LD operator-(LD q)const{return{x-q.x,y-q.y,z-q.z};}LD operator*(long double v)const{return{x*v,y*v,z*v};}long double dot(LD q)const{return x*q.x+y*q.y+z*q.z;}};
inline LD ld(Vec v){return{v.x,v.y,v.z};}inline LD cp(LD a,LD b){return{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
struct OracleAudit{uint64_t rays=0,depthWitness=0;double residual=0;};
void oracleRegion(const Snapshot&s,const View&v,const Rect&r,int nx,int ny,OracleAudit&stats){
 std::set<unsigned>pixels;for(int j=0;j<ny;j++)for(int i=0;i<nx;i++){auto world=r.point((i+.5)/nx-.5,(j+.5)/ny-.5);auto q=v.project(world);
  if(q.first<0||q.second<0||q.first>=v.w||q.second>=v.h)continue;unsigned x=unsigned(q.first),y=unsigned(q.second),id=y*v.w+x;if(!pixels.insert(id).second)continue;
  auto d=v.ray(x,y);mr::Hit ref;for(auto&inst:s.instances())for(auto&t:inst.mesh->triangles()){
   auto a=ld(t.a+inst.offset),b=ld(t.b+inst.offset),c=ld(t.c+inst.offset),p=ld(v.eye.p),D=ld(d);auto n=cp(b-a,c-a);long double normal=n.dot(n),den=n.dot(D);if(fabsl(den)<1e-25L)continue;long double z=n.dot(a-p)/den;if(z<rt::nearClip||z>rt::maxRange)continue;auto u=p+D*z;long double eps=normal*1e-10L;if(cp(b-a,u-a).dot(n)<-eps||cp(c-b,u-b).dot(n)<-eps||cp(a-c,u-c).dot(n)<-eps)continue;mr::Hit h;h.distance=double(z);h.primitive=t.primitive;h.surface=t.surface;if(mr::better(h,ref))ref=h;}
  Count tmp;auto actual=s.nearest(v.eye.p,d,tmp,s.generation());assert(actual.primitive==ref.primitive&&actual.surface==ref.surface);if(ref.primitive){stats.residual=std::max(stats.residual,fabs(ref.distance-actual.distance));assert(fabs(ref.distance-actual.distance)<2e-8);if(v.depth[id]>0&&fabs(1./v.depth[id]-actual.distance*d.dot(v.eye.f))<.004)stats.depthWitness++;}stats.rays++;
 }
}
struct Native{
 std::unique_ptr<Park>pk=std::make_unique<Park>();std::unique_ptr<Frame>f=std::make_unique<Frame>(*pk,Frame::DistrictProbeTag{});
 uint64_t texmatTotal=0,frames=0;
 Native(){f->resolution(1);assert(f->texmatBank.enabled());f->focus=640/tan(52*rt::deg);f->cx=640;f->cy=360;}
 View draw(const Snapshot&s,Eye eye){
  f->eye=fv(eye.p);f->forward=fv(eye.f).normal();f->right=fv(eye.r).normal();f->up=fv(eye.u).normal();f->fogRamp=0;f->tris.clear();for(auto&b:f->bins)b.clear();f->image.assign(1280*720,pack({43,55,65}));f->depth.assign(f->image.size(),0);f->brixtonEmission.assign(f->image.size(),0);f->texmatShaded.fill(0);f->brixtonLit.fill(0);
  f->brixtonMode=true;f->brixtonTransport=false;f->highburyDay=true;f->routeDusk=false;f->useLuminar=true;f->municipal4Texmat=true;
  f->regionalLights={{V{-1.7f,2.8f,-2.0f},6.2f},{V{2.f,3.f,-1.f},5.f}};
  for(auto inst:s.instances())for(auto&t:inst.mesh->triangles()){
   assert(!t.unresolved);V col{float(t.rgb.r),float(t.rgb.g),float(t.rgb.b)};
   auto point=[&](Vec p,int i){return Point{f->camera(fv(p+inst.offset)),t.uv[i*2],t.uv[i*2+1],col};};
   int tex=t.flag==0&&municipal4::page(t.role)>=0?Frame::MUNICIPAL4_MAT_FIRST+t.role:Frame::SOLID;
   f->tri(point(t.a,0),point(t.b,1),point(t.c,2),tex,.03f);
  }f->raster();for(auto n:f->texmatShaded)texmatTotal+=n;frames++;
  View v(Eye({f->eye.x,f->eye.y,f->eye.z},{f->forward.x,f->forward.y,f->forward.z},{f->up.x,f->up.y,f->up.z}),s.generation(),1280,720,f->focus,f->cx,f->cy);v.rgb=f->image;v.depth=f->depth;return v;
 }
};
std::shared_ptr<const mr::Mesh> floorMesh(){mr::Triangle a{{-4,0,-5},{4,0,-5},{4,0,3},950001,950001,{135,141,144},0,0,0,false},b{{-4,0,-5},{4,0,3},{-4,0,3},950002,950001,{135,141,144},0,0,0,false};return std::make_shared<const mr::Mesh>(std::vector<mr::Triangle>{a,b});}
struct Case{
 std::string name;std::shared_ptr<const Snapshot> scene;std::string word;bool metadata=true;Eye eye;Case(std::string n,std::shared_ptr<const Snapshot>s,std::string w,bool md,Eye e):name(n),scene(std::move(s)),word(w),metadata(md),eye(e){}
};
struct Result{Packet packet;Bytes encoded;View image;Evidence mat;Result(Packet p,Bytes o,View v,Evidence e):packet(std::move(p)),encoded(std::move(o)),image(std::move(v)),mat(std::move(e)){}};
void save(std::string fn,const Bytes&b){std::ofstream out(fn,std::ios::binary);out.write((const char*)b.data(),b.size());}
void jpegPanel(std::vector<unsigned char>&out,const View&v,int col,int row){for(int y=0;y<360;y++)for(int x=0;x<640;x++){unsigned i=((row*360+y)*1280+col*640+x)*3;auto z=v.rgb[size_t(y*2)*1280+x*2];out[i]=z;out[i+1]=z>>8;out[i+2]=z>>16;}}
int main(int ac,char**av){
 assert(ac==2);auto source=mr::readShelters(av[1],mr::Import::OpaqueOnly);auto f=mr::fixture(source[0]);auto floor=floorMesh();auto move=station(source[0],"MOVE"),wait=station(source[0],"WAIT"),mutate=station(source[0],"MOVN"),blank=station(source[0],"MOVE",false);
 auto wood=materialBoard(source[0],15),brushed=materialBoard(source[0],2),coat=materialBoard(source[0],8),coatAlias=materialBoard(source[0],9),polymer=materialBoard(source[0],12),plain=materialBoard(source[0],7);
 auto scene=[&](uint64_t tick,std::shared_ptr<const mr::Mesh>txt,std::shared_ptr<const mr::Mesh>mat,double x){return std::make_shared<const Snapshot>(tick,std::vector<std::pair<std::shared_ptr<const mr::Mesh>,Vec>>{{txt,{}},{f.panel,{x,0,-1.4}},{mat,boardShift},{floor,{}}});};
 Eye eye({0,1.53,-2.9},{.12,0,1});Native native;Count stats;OracleAudit oracle;std::vector<Template>lib;
 for(auto [cls,board]:{std::pair<Appearance,std::shared_ptr<const mr::Mesh>>{Appearance::WoodLike,wood},{Appearance::BrushedLike,brushed},{Appearance::CoatedLike,coat},{Appearance::PolymerLike,polymer}}){
  auto s=scene(1,move,board,2.35);auto img=native.draw(*s,eye);auto e=probe(*s,img,matRect(),13,9,stats);assert(e.visible==117);lib.push_back({cls,std::move(e.colors)});
 }
 for(size_t i=0;i<lib.size();i++){Evidence e;e.nx=13;e.ny=9;e.visible=117;e.colors=lib[i].raster;e.lum.resize(117);for(size_t k=0;k<117;k++)e.lum[k]=int(luma(e.colors[k])*255);
  printf("template %s",name(lib[i].cls));for(auto&t:lib)printf(" %.4f",distance(e,t));puts("");}
 auto observeCase=[&](const Case&c,bool report=true){
  auto img=native.draw(*c.scene,c.eye);auto base=mr::observe(*c.scene,img.eye,0,c.scene->generation(),1),base4=mr::observe(*c.scene,img.eye,0,c.scene->generation(),4);assert(rt::canonical(base)==rt::canonical(base4));
  auto metadata=sign(c.scene->generation(),c.word,c.scene->instances()[0].mesh);Packet p;p.geometry=rt::canonical(base);p.text=readText(*c.scene,base,img,c.metadata?&metadata:nullptr,stats);
  if(c.metadata&&discovered(base,paper)){auto evidence=probe(*c.scene,img,metadata.field,5,5,stats);if(evidence.visible==25&&evidence.facing>=.5&&evidence.angleW>3&&evidence.angleH>3)p.visibleCompleteField=paper;}
  p.material=readMaterials(*c.scene,base,img,{matRect()},lib,stats);auto bytes=encode(p);auto parsed=decode(bytes);assert(encode(parsed)==bytes&&infPacket(parsed)==infPacket(p));auto patch=rt::delta({},bytes);assert(rt::applyDelta({},patch)==bytes);
  auto e=probe(*c.scene,img,matRect(),13,9,stats);
  if(report){if(c.metadata&&discovered(base,paper)){for(auto&g:metadata.regions)oracleRegion(*c.scene,img,g.rect,5,7,oracle);oracleRegion(*c.scene,img,metadata.field,5,5,oracle);}if(discovered(base,pad))oracleRegion(*c.scene,img,matRect(),13,9,oracle);printf("%s observed='%s' field=%u decision=%s glyphs=%zu",c.name.c_str(),observedWord(parsed).c_str(),p.visibleCompleteField,decision(parsed),p.text.size());for(auto q:p.text)printf(" [%c cov%u conf%u contrast%u dark%u light%u]",q.value?char(q.value):'?',q.coverage,q.confidence,q.contrast,q.ink,q.background);if(p.material.empty())printf(" mat=UNOBSERVED");else{auto q=p.material[0];printf(" mat=%s cov%u conf%u rms=%.3f margin=%.3f",name(q.cls),q.coverage,q.confidence,q.distance100/100.,q.margin100/100.);}puts("");save(c.name+".rlt",bytes);std::ofstream(c.name+".json")<<infPacket(parsed)<<'\n';}
  return Result(std::move(parsed),std::move(bytes),std::move(img),std::move(e));
 };
 auto mk=[&](std::string n,std::shared_ptr<const mr::Mesh>t,std::shared_ptr<const mr::Mesh>m,double x,std::string w,bool md=true,Eye e=Eye({0,1.53,-2.9},{.12,0,1})){return Case(n,scene(10,t,m,x),w,md,e);};
 // Render the actual same source station, with an explicitly authored region
 // layer on the visible information face. The panel is a translated source mesh.
 auto block=observeCase(mk("blocked",move,wood,-.27,"MOVE"));
 auto hide=observeCase(mk("hidden-mutation",wait,wood,-.27,"WAIT"));
 auto clear=observeCase(mk("readable-move",move,wood,2.35,"MOVE"));
 auto stop=observeCase(mk("readable-wait",wait,wood,2.35,"WAIT"));
 auto low=observeCase(mk("low-contrast",blank,wood,2.35,"MOVE"));
 auto absent=observeCase(mk("no-metadata",move,wood,2.35,"MOVE",false));
 auto metal=observeCase(mk("brushed-swap",move,brushed,2.35,"MOVE"));
 auto co=observeCase(mk("coated-appearance",move,coat,2.35,"MOVE"));
 auto alias=observeCase(mk("coated-hidden-substrate",move,coatAlias,2.35,"MOVE"));
 auto testPlain=observeCase(mk("flat-decoy",move,plain,2.35,"MOVE"));
 auto polymerSwap=observeCase(mk("polymer-swap",move,polymer,2.35,"MOVE"));
 assert(polymerSwap.packet.material.size()==1&&polymerSwap.packet.material[0].cls==Appearance::PolymerLike&&strcmp(decision(polymerSwap.packet),"MOVE_TO_MARKED_PAD"));
 auto coveredMat=observeCase(mk("material-blocked",move,wood,-1.12,"MOVE"));
 auto coveredSwap=observeCase(mk("material-blocked-swap",move,brushed,-1.12,"MOVE"));
 assert(coveredMat.packet.material.empty()&&coveredSwap.packet.material.empty()&&coveredMat.encoded==coveredSwap.encoded&&coveredMat.image.rgb==coveredSwap.image.rgb&&coveredMat.image.depth==coveredSwap.image.depth&&strcmp(decision(coveredMat.packet),"MOVE_TO_MARKED_PAD"));
 assert(clear.packet.text.size()==4);assert(observedWord(clear.packet)=="MOVE"&&observedWord(stop.packet)=="WAIT");
 assert(!strcmp(decision(clear.packet),"MOVE_TO_MARKED_PAD")&&!strcmp(decision(stop.packet),"WAIT_SIGN"));
 assert(block.packet.text.empty()&&hide.packet.text.empty()&&block.encoded==hide.encoded&&block.image.rgb==hide.image.rgb&&block.image.depth==hide.image.depth);
 assert(low.packet.text.size()==4&&observedWord(low.packet)=="????"&&!strcmp(decision(low.packet),"HOLD_UNREADABLE"));
 assert(absent.packet.text.empty()&&!absent.packet.visibleCompleteField&&!strcmp(decision(absent.packet),"HOLD_UNREADABLE"));
 assert(co.encoded==alias.encoded&&co.image.rgb==alias.image.rgb&&co.image.depth==alias.image.depth);
 assert(strcmp(decision(metal.packet),"MOVE_TO_MARKED_PAD")&&strcmp(decision(co.packet),"MOVE_TO_MARKED_PAD")&&strcmp(decision(testPlain.packet),"MOVE_TO_MARKED_PAD"));
 // Find a controlled partial reveal using same actual casing, with no state
 // authored from the result. These positions are just a test fixture sweep.
 std::unique_ptr<Result> partial;double chosen=0;
 for(double x:{.0,.22,.44,.66,.88,1.10,1.32,1.54,1.76}){auto z=observeCase(mk("sweep",move,wood,x,"MOVE"),false);auto text=observedWord(z.packet);printf("partial x=%.2f observed=%s field=%u\n",x,text.c_str(),z.packet.visibleCompleteField);
  if(text.find('?')!=std::string::npos&&text.find_first_not_of('?')!=std::string::npos&&z.packet.text.size()<4&&!partial){chosen=x;partial=std::make_unique<Result>(std::move(z));}}
 if(!partial){for(double x:{.30,.75,1.20,1.65}){auto z=observeCase(mk("sweep",move,wood,x,"MOVE"),false);auto text=observedWord(z.packet);if(text.find('?')!=std::string::npos&&text.find_first_not_of('?')!=std::string::npos){chosen=x;partial=std::make_unique<Result>(std::move(z));break;}}}
 assert(partial);auto partialFinal=observeCase(mk("partial",move,wood,chosen,"MOVE"));assert(partialFinal.encoded==partial->encoded&&strcmp(decision(partialFinal.packet),"MOVE_TO_MARKED_PAD"));
 // A previously hidden character value must not appear in data. If the first
 // source region is wholly hidden, change both its authored glyph and geometry.
 bool lastSeen=false;for(auto r:partialFinal.packet.text)lastSeen|=abs(r.xMM-980)<90;
 assert(!lastSeen);auto mut=observeCase(mk("partial-hidden-mutation",mutate,wood,chosen,"MOVN"));assert(mut.encoded==partialFinal.encoded&&mut.image.rgb==partialFinal.image.rgb&&mut.image.depth==partialFinal.image.depth);
 auto far=observeCase(mk("too-far",move,wood,2.35,"MOVE",true,Eye({0,1.53,-16},{.04,0,1})));assert(strcmp(decision(far.packet),"MOVE_TO_MARKED_PAD"));
 auto tilt=observeCase(mk("oblique",move,wood,2.35,"MOVE",true,Eye({-5,1.53,-1},{1,0,.25})));assert(strcmp(decision(tilt.packet),"MOVE_TO_MARKED_PAD"));
 auto copyLib=lib;copyLib.push_back({Appearance::BrushedLike,lib[0].raster});auto amb=classify(clear.mat,matRect(),copyLib);assert(amb.cls==Appearance::Ambiguous);
 // Held-out view displacement from template camera, report rather than
 // claiming broad recognition if no candidate has sufficient evidence.
 auto hold=observeCase(mk("held-out-camera",move,wood,2.35,"MOVE",true,Eye({.025,1.55,-2.91},{.12,0,1})));
 unsigned exact=0;Bytes prev;for(auto*r:{&block,&clear,&stop,&partialFinal,&low,&metal,&co,&alias,&testPlain,&polymerSwap,&coveredMat,&coveredSwap,&far,&tilt,&hold}){auto dt=rt::delta(prev,r->encoded);auto out=rt::applyDelta(prev,dt);assert(out==r->encoded&&infPacket(decode(out))==infPacket(r->packet));prev=std::move(out);exact++;}
 assert(rt::canonical(mr::observe(*scene(10,move,wood,2.35),eye,0,10,1))==rt::canonical(mr::observe(*scene(10,move,wood,2.35),eye,0,10,4)));
 unsigned denied=0;auto deny=[&](auto fn){try{fn();assert(false);}catch(std::invalid_argument const&){denied++;}};
 auto sc=scene(40,move,wood,2.35);auto coarse=mr::observe(*sc,eye,0,40,1);Count extra;
 auto stale=sign(39,"MOVE",move);deny([&]{readText(*sc,coarse,clear.image,&stale,extra);});auto wrong=sign(40,"WAIT",wait);deny([&]{readText(*sc,coarse,clear.image,&wrong,extra);});auto current=sign(40,"MOVE",move);deny([&]{readText(*sc,coarse,clear.image,&current,extra);});
 auto duplicate=sign(40,"MOVE",move);duplicate.regions.push_back(duplicate.regions[0]);deny([&]{duplicate.validate();});auto bad=clear.encoded;bad.pop_back();deny([&]{decode(bad);});auto wrongBase=rt::delta(clear.encoded,stop.encoded);deny([&]{rt::applyDelta(block.encoded,wrongBase);});
 printf("independent_region_oracle_rays=%llu native_depth_witnesses=%llu max_ray_residual_m=%.12g invalid_or_stale_rejected=%u partial_hidden_mutation_exact=1 occluded_material_swap_exact=1\n",(unsigned long long)oracle.rays,(unsigned long long)oracle.depthWitness,oracle.residual,denied);
 printf("native_frames=%llu actual_texmat_pixel_samples=%llu region_triangle_tests=%llu delta_replay_cases=%u appearance_equivalent_exact=1 hidden_text_exact=1 duplicate_appearance_ambiguous=1 partial_offset=%.3f\n",(unsigned long long)native.frames,(unsigned long long)native.texmatTotal,(unsigned long long)stats.tri,exact,chosen);
 // Native screenshots, 4 panels with actual geometry/renderer pixels, not fake text.
 std::vector<unsigned char>review(1280*720*3);jpegPanel(review,block.image,0,0);jpegPanel(review,partialFinal.image,1,0);jpegPanel(review,clear.image,0,1);jpegPanel(review,metal.image,1,1);
 FILE*out=popen("ffmpeg -v error -y -f rawvideo -pix_fmt rgb24 -s 1280x720 -i - -frames:v 1 -vf \"drawbox=x=0:y=0:w=iw:h=39:c=0x172830:t=fill,drawtext=text='RETINA 0.3   /   SOURCE-REGION LITERACY AND MATERIAL APPEARANCE':fontsize=22:x=20:y=8:fontcolor=white,drawtext=text='BLOCKED TEXT  /  unknown':fontsize=19:x=18:y=328:fontcolor=white:box=1:boxcolor=0x172830@0.95:boxborderw=7,drawtext=text='PARTIAL TEXT  /  abstain':fontsize=19:x=657:y=328:fontcolor=white:box=1:boxcolor=0x172830@0.95:boxborderw=7,drawtext=text='MOVE + wood-effect appearance  /  goal allowed':fontsize=18:x=18:y=686:fontcolor=white:box=1:boxcolor=0x172830@0.95:boxborderw=7,drawtext=text='MOVE + brushed appearance  /  hold':fontsize=18:x=658:y=686:fontcolor=white:box=1:boxcolor=0x172830@0.95:boxborderw=7\" -q:v 3 -threads 1 RUGID-Retina-0.3-Review.jpg","w");assert(out&&fwrite(review.data(),1,review.size(),out)==review.size()&&pclose(out)==0);
}
