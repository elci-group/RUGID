#include "render.hpp"
#include <cassert>
#include <fstream>
#include <zlib.h>
#include <chrono>
double now(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
struct Vertex{float x,y,z,nx,ny,nz,u,v,ou,ov;};struct Triangle{uint32_t slot,fixed;Vertex v[3];};static_assert(sizeof(Triangle)==128);
struct Adoption{uint32_t face;float uv[6];};static_assert(sizeof(Adoption)==28);
uint64_t h(const void*p,size_t n){uint64_t a=1469598103934665603ull;auto b=(const unsigned char*)p;for(size_t i=0;i<n;i++)a=(a^b[i])*1099511628211ull;return a;}
void ppm(Frame&f,const std::string&path){gzFile o=gzopen(path.c_str(),"wb6");assert(o);std::string hdr="P6\n"+std::to_string(f.width)+" "+std::to_string(f.height)+"\n255\n";assert(gzwrite(o,hdr.data(),hdr.size())==int(hdr.size()));std::vector<unsigned char> row(f.width*3);for(int y=0;y<f.height;y++){for(int x=0;x<f.width;x++){auto q=f.image[y*f.width+x];row[x*3]=q;row[x*3+1]=q>>8;row[x*3+2]=q>>16;}assert(gzwrite(o,row.data(),row.size())==int(row.size()));}assert(gzclose(o)==Z_OK);}
struct Result{std::vector<unsigned> rgb;std::vector<float> depth;std::vector<uint8_t> mask;uint64_t samples,skin;size_t bins;};
struct View{const char* name; V target, direction;};
int main(int argc,char**argv){
 assert(argc==4);constexpr unsigned who=5;assert(teef_human::load());gzFile in=gzopen(argv[1],"rb");assert(in);char m[8];uint32_t nl;assert(gzread(in,m,8)==8&&!memcmp(m,"CHRUV002",8)&&gzread(in,&nl,4)==4&&nl==3);
 std::vector<Triangle> tt[3];for(unsigned l=0;l<3;l++){uint32_t n;assert(gzread(in,&n,4)==4&&n==(std::array<unsigned,3>{26465,6215,1771}[l]));tt[l].resize(n);assert(gzread(in,tt[l].data(),n*sizeof(Triangle))==int(n*sizeof(Triangle)));}
 char end;assert(gzread(in,&end,1)==0&&gzclose(in)==Z_OK);
 std::ifstream side(argv[2],std::ios::binary);uint32_t count=0;side.read(m,8);side.read((char*)&count,4);assert(!memcmp(m,"H06UV007",8)&&count>0&&count<489);
 std::vector<Adoption> aa(count);side.read((char*)aa.data(),count*sizeof(Adoption));assert(side.good()&&side.peek()==std::char_traits<char>::eof());
 std::vector<int> choose(tt[0].size(),-1);
 for(size_t j=0;j<aa.size();j++){const auto&a=aa[j];assert(a.face<choose.size()&&choose[a.face]<0);choose[a.face]=j;const auto&t=tt[0][a.face];assert(t.fixed&&t.slot==8);
  const float d=(a.uv[2]-a.uv[0])*(a.uv[5]-a.uv[1])-(a.uv[3]-a.uv[1])*(a.uv[4]-a.uv[0]);assert(std::isfinite(d)&&fabsf(d)>=.000001f);
  for(unsigned k=0;k<3;k++){assert(nearbyintf(a.uv[2*k]*2048.f)==t.v[k].u*2048.f);assert(nearbyintf(a.uv[2*k+1]*2048.f)==t.v[k].v*2048.f);}
 }
 const auto&p=teef_human::population[who];assert(p.mats[8].n==1024);
 auto world=std::make_unique<Park>();auto f=std::make_unique<Frame>(*world,Frame::DistrictProbeTag{});f->resolution(1);
 const auto bg=std::vector<unsigned>(f->width*f->height,pack({34,41,55}));
 const View views[]={
  {"face",{0,1.475f,.085f},{.065f,.015f,.42f}},
  {"ear",{-.074f,1.475f,.038f},{-.36f,.02f,.09f}},
  {"right",{-.462f,.89f,.285f},{-.20f,.12f,.19f}},
  {"left",{.462f,.89f,.285f},{.20f,.12f,.19f}},
  {"lod1",{0,.78f,.105f},{.17f,.02f,3.4f}},
  {"lod2",{0,.78f,.105f},{.17f,.02f,9.f}},
 };
 enum Mode{Packed,Projection,Authored,MaskCheck};
 size_t total=0;
 for(unsigned k=0;k<std::size(views);k++){
  const auto&v=views[k];unsigned l=k<4?0:k-3;
  f->eye=v.target+v.direction;f->forward=(v.target-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=650;f->t=12;f->wet=0;f->fogRamp=0;f->brixtonMode=false;f->useCharacterShadows=false;
  V light=v.target+v.direction*.7f+V{.22f,.42f,.38f};f->regionalLights.clear();f->regionalLights.push_back({light,8.f});
  auto render=[&](bool on,bool luminar,Mode mode){
   f->tris.clear();for(auto&b:f->bins)b.clear();f->image=bg;f->depth.assign(bg.size(),0);f->characterUVProbeMask.assign(bg.size(),0);for(auto&b:f->humanSamples)b.fill(0);for(auto&b:f->humanLayerReads)b.fill(0);
   f->useLuminar=luminar;assert(f->enableHumanTexmat(on));
   for(size_t j=0;j<tt[l].size();j++){const auto&t=tt[l][j];const int a=l==0?choose[j]:-1;
    auto point=[&](int i){const auto&x=t.v[i];V pos{x.x,x.y,x.z};V normal=V{x.nx,x.ny,x.nz}.normal();float illum=.58f+.42f*clamp(normal.dot((light-pos).normal()));auto col=p.mats[t.slot].tint*illum;bool active=mode==MaskCheck?a>=0:mode!=Packed&&t.fixed;const bool admitted=mode==Authored&&a>=0;
     return Point{f->camera(pos),x.u,x.v,col,admitted?aa[a].uv[2*i]:x.ou,admitted?aa[a].uv[2*i+1]:x.ov,active};};
    f->tri(point(0),point(1),point(2),teef_human::TEX+who*128+t.slot);
   }
   size_t submitted=f->tris.size();f->raster();uint64_t samples=0,skin=0;for(unsigned r=0;r<human_texmat::Count;r++){uint64_t a=0,b=0;for(auto&x:f->humanSamples)a+=x[r];for(auto&x:f->humanLayerReads)b+=x[r];assert(b==2*a);samples+=a;if(r==human_texmat::Skin)skin=a;}
   return Result{f->image,f->depth,f->characterUVProbeMask,samples,skin,submitted};
  };
  auto raw=render(true,true,Packed),old=render(true,true,Projection),fix=render(true,true,Authored),again=render(true,true,Authored),mask=render(true,true,MaskCheck),off=render(false,true,Projection),offFix=render(false,true,Authored),lumOff=render(true,false,Authored);
  assert(raw.depth==old.depth&&fix.depth==old.depth&&fix.depth==mask.depth&&off.depth==fix.depth&&offFix.depth==fix.depth&&lumOff.depth==fix.depth&&again.depth==fix.depth);
  assert(fix.rgb==again.rgb&&off.rgb==offFix.rgb&&off.rgb==lumOff.rgb&&off.samples==0&&offFix.samples==0&&lumOff.samples==0&&fix.samples>0&&old.samples==fix.samples&&mask.samples==fix.samples&&raw.samples==fix.samples);
  size_t selected=0,changed=0,packed=0,lit=0,maxDelta=0;uint64_t absDelta=0;
  for(size_t i=0;i<bg.size();i++){if(mask.mask[i]){++selected;assert(fix.depth[i]>0);}if(fix.rgb[i]!=old.rgb[i]){assert(mask.mask[i]);++changed;for(unsigned cc=0;cc<3;cc++){unsigned d=abs(int((fix.rgb[i]>>(cc*8))&255u)-int((old.rgb[i]>>(cc*8))&255u));maxDelta=std::max(maxDelta,size_t(d));absDelta+=d;}}if(fix.rgb[i]!=off.rgb[i]){assert(fix.depth[i]>0);++lit;}if(mask.mask[i]&&raw.rgb[i]!=fix.rgb[i])++packed;}
  if(l>0)assert(selected==0&&changed==0);total+=changed;
  printf("view=%s lod=%u submitted=%zu selected=%zu projection_to_authored=%zu packed_to_authored_selected=%zu texmat_delta=%zu texmat_samples=%llu skin_samples=%llu max_channel_delta=%zu sum_abs_channel_delta=%llu depth=%016llx rgb=%016llx off_repeat=exact luminar_off=exact repeat=exact non_target=exact\n",v.name,l,fix.bins,selected,changed,packed,lit,(unsigned long long)fix.samples,(unsigned long long)fix.skin,maxDelta,(unsigned long long)absDelta,(unsigned long long)h(fix.depth.data(),fix.depth.size()*4),(unsigned long long)h(fix.rgb.data(),fix.rgb.size()*4));
  if(l==0&&changed>0){auto prefix=std::string(argv[3])+"-"+v.name;f->image=fix.rgb;ppm(*f,prefix+"-authored.ppm.gz");for(size_t i=0;i<bg.size();i++)f->image[i]=fix.rgb[i]!=old.rgb[i]?pack({245,181,49}):pack(pix(fix.rgb[i])*.38f);ppm(*f,prefix+"-delta.ppm.gz");}
 }
 assert(total>0);printf("PASS admitted_faces=%u total_native_delta=%zu\n",count,total);
}
