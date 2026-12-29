#pragma once
// TEEF 3. Packed MakeHuman-derived runtime meshes. Explicit, bounded, fail-closed admission.
// No fallback characters; all ten files must be admitted.
namespace teef_human {
struct Segment{V a,b;};
struct Material{std::string name;V tint;uint16_t n=0;std::vector<uint32_t> tex;};
struct Vertex{V p,n; std::array<uint8_t,4> joint,weight;float u,v;};
struct Face{uint32_t i[3];uint8_t mat;};
struct Lod{std::vector<Vertex> v;std::vector<Face> f;};
struct Person{std::array<Segment,43> seg;std::vector<Material> mats;std::array<Lod,3> lod;};
inline std::array<Person,10> population;
inline bool readOne(FILE*fp,Person&p){
 auto read=[&](void*v,size_t n){return fread(v,1,n,fp)==n;};
 char magic[8];uint32_t header[3];if(!read(magic,8)||memcmp(magic,"THUMV003",8)||!read(header,12)||header[0]!=43||!header[1]||header[1]>128||header[2]!=3)return false;
 for(auto&s:p.seg){if(!read(&s,24))return false;for(V v:{s.a,s.b})if(!std::isfinite(v.x)||!std::isfinite(v.y)||!std::isfinite(v.z)||fabsf(v.x)>2.5f||v.y<-.25f||v.y>2.6f||fabsf(v.z)>1.5f)return false;}
 p.mats.resize(header[1]);for(auto&m:p.mats){uint8_t len=0,t[3];if(!read(&len,1)||!len)return false;m.name.resize(len);if(!read(&m.name[0],len)||!read(t,3)||!read(&m.n,2)||(m.n&&m.n!=256&&m.n!=1024))return false;
 m.tint={float(t[0]),float(t[1]),float(t[2])};m.tex.resize(m.n*m.n);if(m.n&&!read(m.tex.data(),m.tex.size()*4))return false;}
 for(auto&lod:p.lod){uint32_t nv,nf;if(!read(&nv,4)||!read(&nf,4)||!nv||!nf||nv>150000||nf>180000)return false;lod.v.resize(nv);lod.f.resize(nf);
 for(auto&v:lod.v){int16_t pt[3],uv[2];int8_t n[3];if(!read(pt,6)||!read(n,3)||!read(v.joint.data(),4)||!read(v.weight.data(),4)||!read(uv,4))return false;
 int sum=0;for(int j=0;j<4;j++){if(v.joint[j]>=header[0])return false;sum+=v.weight[j];}if(sum!=255)return false;
 v.p={pt[0]*.0001f,pt[1]*.0001f,pt[2]*.0001f};v.n={n[0]/127.f,n[1]/127.f,n[2]/127.f};v.u=uv[0]/2048.f;v.v=uv[1]/2048.f;}
 for(auto&f:lod.f){if(!read(f.i,12)||!read(&f.mat,1)||f.mat>=header[1]||f.i[0]>=nv||f.i[1]>=nv||f.i[2]>=nv)return false;}}
 return fgetc(fp)==EOF;
}
inline bool load(){
 static int state=0;if(state)return state>0;state=-1;
#ifdef POLLO_PS4
 const char*root="/app0/assets/misc";
#else
 const char*root=getenv("TEEF_HUMAN_BANK");if(!root)root="assets";
#endif
 for(int i=0;i<10;i++){char path[768];snprintf(path,sizeof(path),"%s/human-%02d.thm",root,i+1);FILE*fp=fopen(path,"rb");if(!fp){fprintf(stderr,"HUMAN BANK MISSING %s\n",path);return false;}bool ok=readOne(fp,population[i]);fclose(fp);if(!ok){fprintf(stderr,"HUMAN BANK INVALID %s\n",path);return false;}
 auto&p=population[i];fprintf(stderr,"HUMAN %02d levels=%zu,%zu,%zu material_slots=%zu\n",i+1,p.lod[0].f.size(),p.lod[1].f.size(),p.lod[2].f.size(),p.mats.size());}
 state=1;return true;
}
constexpr int TEX=4096;
inline bool surface(int tex){return tex>=TEX&&tex<TEX+10*128;}
inline uint32_t sample(int tex,float u,float v){
 const auto&m=population[(tex-TEX)/128].mats[(tex-TEX)%128];const int mask=m.n-1;
 float fx=(u-floorf(u))*m.n-.5f,fy=(v-floorf(v))*m.n-.5f;int x=int(floorf(fx)),y=int(floorf(fy));float a=fx-x,b=fy-y;
 uint32_t px[4]={m.tex[(y&mask)*m.n+(x&mask)],m.tex[(y&mask)*m.n+((x+1)&mask)],m.tex[((y+1)&mask)*m.n+(x&mask)],m.tex[((y+1)&mask)*m.n+((x+1)&mask)]};
 float w[4]={(1-a)*(1-b),a*(1-b),(1-a)*b,a*b};uint32_t out=0;
 for(int ch=0;ch<4;++ch){float v=0;for(int k=0;k<4;k++)v+=w[k]*((px[k]>>(ch*8))&255);out|=uint32_t(v+.5f)<<(ch*8);}return out;
}
}
