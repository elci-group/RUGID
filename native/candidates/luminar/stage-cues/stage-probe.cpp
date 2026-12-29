#include "render.hpp"
#include <fstream>
#include <cassert>
#include <map>
#include <tuple>
#include <chrono>
#include <zlib.h>
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
struct Vertex{float x,y,z,u,v;};struct Triangle{unsigned char role,r,g,b;Vertex pts[3];};static_assert(sizeof(Triangle)==64);
V vert(const Triangle&t,int i){auto&v=t.pts[i];return {v.x,v.y,v.z};}
V normal(const Triangle&t){return cross(vert(t,1)-vert(t,0),vert(t,2)-vert(t,0)).normal();}
V centre(const Triangle&t){return (vert(t,0)+vert(t,1)+vert(t,2))*(1.f/3.f);}
V cueColour(const Triangle&t,float cue){V q{float(t.r),float(t.g),float(t.b)};V warm{.78f*q.x+.36f*q.z,.66f*q.y+.16f*q.x,.30f*q.z+.13f*q.y};return lerp(q,warm,cue);}
V linear(V x){return {powf(clamp(x.x/255.f),2.2f),powf(clamp(x.y/255.f),2.2f),powf(clamp(x.z/255.f),2.2f)};}
bool emits(const Triangle&t){auto n=normal(t);return (t.role==74&&n.z>.95f)||(t.role==79&&n.y<-.85f&&n.z>.12f);}
struct Acc{V p{},n{};V col[3]{};double a=0;unsigned count=0;};
void ppm(Frame&f,const std::string&name){gzFile out=gzopen(name.c_str(),"wb6");assert(out);std::string hdr="P6\n"+std::to_string(f.width)+" "+std::to_string(f.height)+"\n255\n";assert(gzwrite(out,hdr.data(),hdr.size())==int(hdr.size()));std::vector<unsigned char> row(f.width*3);for(int y=0;y<f.height;y++){for(int x=0;x<f.width;x++){auto q=f.image[y*f.width+x];row[3*x]=q;row[3*x+1]=q>>8;row[3*x+2]=q>>16;}assert(gzwrite(out,row.data(),row.size())==int(row.size()));}assert(gzclose(out)==Z_OK);}
bool same(V a,V b){return a.x==b.x&&a.y==b.y&&a.z==b.z;}
int main(int argc,char**argv){
 assert(argc==3);std::ifstream in(argv[1],std::ios::binary);char magic[8];uint32_t n;in.read(magic,8);assert(!memcmp(magic,"WLTRI01\0",8));in.read((char*)&n,4);assert(n==44220);std::vector<Triangle> t(n);in.read((char*)t.data(),sizeof(Triangle)*n);assert(in.good()&&in.peek()==EOF);
 int sh=atoi(argv[2]);assert(sh==0||sh==1);
 auto p=std::make_unique<Park>();auto f=std::make_unique<Frame>(*p,Frame::DistrictProbeTag{});f->resolution(1);f->useLuminar=true;assert(f->texmatActive());for(unsigned i=66;i<83;i++)for(unsigned m=0;m<7;m++)assert(f->texmatBank.tile(i,m));
 f->eye=sh?V{10.8f,4.8f,14.5f}:V{0.f,3.6f,20.f};V look=sh?V{0.f,4.0f,0.f}:V{0,3.9f,0};f->forward=(look-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=f->width*.83f;f->t=12;f->wet=0;f->fogRamp=0;
 V sun={-15,38,40};f->regionalLights.clear();f->regionalLights.push_back({sun,110.f});
 std::map<std::tuple<int,int,int,int>,Acc> clusters;unsigned faceEmit=0,lensEmit=0,lensTris=0;
 for(auto&tr:t){V a=vert(tr,0),b=vert(tr,1),c=vert(tr,2),q=centre(tr),nn=normal(tr);double area=.5*cross(b-a,c-a).length();
  int lensID=tr.role==79?lensTris++/60:-1;
  if(emits(tr)){
    bool screen=tr.role==74;faceEmit+=screen;lensEmit+=!screen;
    auto id=screen?std::make_tuple(0,int(floorf((q.x+10.f)/2.2f)),int(floorf(q.y/1.4f)),int(roundf(q.z*4))):std::make_tuple(1,lensID,0,0);
    auto &m=clusters[id];m.p=m.p+q*float(area);m.n=m.n+nn*float(area);for(int i=0;i<3;i++)m.col[i]=m.col[i]+linear(cueColour(tr,i*.5f))*float(area);m.a+=area;m.count++;
  }else f->brixtonField.add(a,b,c);
 }
 assert(faceEmit==1260&&lensTris==1620&&lensEmit==378);
 f->brixtonField.step=.85f;std::array<std::vector<V>,3> cue;
 for(auto&[id,m]:clusters){V nn=m.n.normal(),q=m.p*float(1./m.a)+nn*.06f;bool screen=std::get<0>(id)==0;float power=screen?float(m.a)*.65f:float(m.a)*22.f;
    assert(m.a>0&&nn.length()>.99f);for(int i=0;i<3;i++)cue[i].push_back(m.col[i]*float(1./m.a));
    f->brixtonField.lamps.push_back({q,cue[0].back(),screen?5.2f:7.2f,power,false,nn});
 }
 auto& field=f->brixtonField;
 brixton::Field original=field;field.bake(true);
 assert(field.rays>0&&field.blocked>0&&field.links.size()==field.lit&&field.cacheReady);
 fprintf(stderr,"sources=%zu screen_faces=%u lens_faces=%u rays=%llu blocked=%llu cells=%zu links=%zu cache_bytes=%zu\n",clusters.size(),faceEmit,lensEmit,(unsigned long long)field.rays,(unsigned long long)field.blocked,field.cells.size(),field.links.size(),field.links.capacity()*sizeof(brixton::Field::Link));
 auto rr=field.rays,bb=field.blocked;size_t checks=0;double freshMillis=0;unsigned freshCount=0;std::array<std::vector<brixton::Field::Cell>,3> reference;
 auto compare=[&](const std::vector<V>& colors){
   brixton::Field test=original;for(size_t i=0;i<colors.size();i++)test.lamps[i].col=colors[i];auto start=std::chrono::steady_clock::now();test.bake();freshMillis+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();++freshCount;assert(test.rays==rr&&test.blocked==bb);
   assert(field.setCue(colors)&&field.rays==rr&&field.blocked==bb);
   assert(field.cells.size()==test.cells.size());for(size_t j=0;j<field.cells.size();j++)for(int k=0;k<6;k++){assert(same(field.cells[j].c[k],test.cells[j].c[k]));checks+=3;}
 };
 // Cue validity is checked before mutating state; geometry and direction edits invalidate.
 auto invalid=cue[0];invalid[0].x=-1;assert(!field.setCue(invalid));invalid[0].x=NAN;assert(!field.setCue(invalid));auto lp=field.lamps[0].p;field.lamps[0].p.x+=.02f;assert(!field.setCue(cue[0]));field.lamps[0].p=lp;
 auto fp=field.faces[0].a;field.faces[0].a.x+=.02f;assert(!field.setCue(cue[0]));field.faces[0].a=fp;
 brixton::Field test;test.step=.5f;test.lamps.push_back({{0,0,0},{1,1,1},2.f,2.f,false,{0,0,1}});test.bake();assert(test.sample({0,0,-1},{0,0,1},true).span()==0.f&&test.sample({0,0,1},{0,0,-1},true).span()>0.f);
 brixton::Field limited;limited.step=.5f;limited.lamps.push_back({{0,0,0},{1,1,1},2.f,2.f,false,{0,0,1}});bool failed=false;try{limited.bake(true,1);}catch(const std::runtime_error&){failed=true;}assert(failed&&!limited.cacheReady&&limited.cells.empty()&&limited.links.empty());
 struct Img{std::vector<unsigned> rgb;std::vector<float> dep;std::vector<uint8_t> emit;};
 auto render=[&](int code,int ci,bool save){bool legacy=code<2,on=code!=0;float c=ci*.5f;
   V sky=legacy?V{103,123,149}:V{14,20,34};std::vector<unsigned> bg(f->width*f->height,pack(sky));f->image=bg;f->depth.assign(bg.size(),0.f);f->tris.clear();for(auto&bin:f->bins)bin.clear();f->texmatShaded.fill(0);for(auto&a:f->wheelSamples)a.fill(0);f->useLuminar=on;f->festivalMode=legacy?0:code==2?1:2;f->festivalMask.assign(bg.size(),0);f->brixtonLit.fill(0);
   for(auto&tr:t){V a=vert(tr,0),b=vert(tr,1),c0=vert(tr,2),nn=normal(tr);bool emit=!legacy&&emits(tr);
      V tint=emit?cueColour(tr,c):V{float(tr.r),float(tr.g),float(tr.b)}*(.55f+.45f*clamp(nn.dot((sun-(a+b+c0)*(1.f/3)).normal())));
      auto q=[&](int i){return Point{f->camera(vert(tr,i)),tr.pts[i].u,tr.pts[i].v,tint};};f->tri(q(0),q(1),q(2),Frame::DIESEL_FIRST+tr.role-66,.03f,emit);
   }
   f->raster();size_t epi=0;for(auto i:f->festivalMask)epi+=i!=0;
   if(code==0)assert(!f->texmatPixels());if(code>=2)assert(epi>1000&&f->texmatPixels()>1000);
   if(save)ppm(*f,"view"+std::to_string(sh)+"-cue"+std::to_string(ci)+"-mode"+std::to_string(code)+".ppm.gz");
   return Img{f->image,f->depth,f->festivalMask};
 };
 // Legacy exact disable against historical archive; no RGB cue alters the depth mask.
 render(0,0,true);render(1,0,true);std::vector<unsigned> last,first,firstAmbient;std::vector<float> fixedDepth;std::vector<uint8_t> fixedMask;
 for(int ci=0;ci<3;ci++){
  compare(cue[ci]);reference[ci]=field.cells;auto off=render(2,ci,true),on=render(3,ci,true);assert(off.dep==on.dep&&off.emit==on.emit);
  if(ci==0){fixedDepth=on.dep;fixedMask=on.emit;first=on.rgb;firstAmbient=off.rgb;}else assert(on.dep==fixedDepth&&on.emit==fixedMask);
  size_t changed=0,emitterChanged=0,backgroundChanged=0,cueChanged=0,cueNonemit=0;
  for(size_t j=0;j<on.rgb.size();j++){
   if(off.rgb[j]!=on.rgb[j]){++changed;emitterChanged+=on.emit[j]!=0;backgroundChanged+=on.dep[j]==0;}
   if(!last.empty()&&last[j]!=on.rgb[j]){++cueChanged;cueNonemit+=!on.emit[j]&&on.dep[j]>0;}
  }
  assert(changed>1000&&emitterChanged==0&&backgroundChanged==0&&f->brixtonLitPixels()>0);if(ci>0)assert(cueChanged>1000&&cueNonemit>1000);
  auto repeat=render(3,ci,false);assert(on.rgb==repeat.rgb&&on.dep==repeat.dep&&on.emit==repeat.emit);
  printf("view=%d cue=%d direct_changed=%zu emitter_changed=%zu bg_changed=%zu cue_changed=%zu cue_nonemitter=%zu optical_writes=%llu texmat=%llu exact_repeat yes\n",sh,ci,changed,emitterChanged,backgroundChanged,cueChanged,cueNonemit,(unsigned long long)f->brixtonLitPixels(),(unsigned long long)f->texmatPixels());last=on.rgb;
 }
 std::vector<V> black(cue[0].size());compare(black);for(auto&c:field.cells)for(auto v:c.c)assert(v.span()==0);
 auto dark=render(3,0,false);assert(dark.rgb==firstAmbient&&dark.dep==fixedDepth&&dark.emit==fixedMask);compare(cue[0]);auto restored=render(3,0,false);assert(restored.rgb==first&&restored.dep==fixedDepth&&restored.emit==fixedMask);
 double cachedMillis=0;for(unsigned step=0;step<120;step++){unsigned i=(step*7+step/6)%3;auto start=std::chrono::steady_clock::now();assert(field.setCue(cue[i]));cachedMillis+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();assert(field.rays==rr&&field.blocked==bb);for(size_t j=0;j<field.cells.size();j++)for(int k=0;k<6;k++){assert(same(field.cells[j].c[k],reference[i][j].c[k]));checks+=3;}}
 fprintf(stderr,"perf fresh_bake_mean_ms=%.3f cached_cue_mean_ms=%.3f (fixture only, exclude comparison/render)\n",freshMillis/freshCount,cachedMillis/120.);
 printf("native_cells_channels_exact=%zu cues=%llu ray_counts_unchanged=%llu/%llu source_mask_depth_exact black_recue_exact_geometry_budget_rejection yes\n",checks,(unsigned long long)field.cueUpdates,(unsigned long long)rr,(unsigned long long)bb);
}
