#include "render.hpp"
#include "tissue-texmat.hpp"
#include <fstream>
#include <cassert>
#include <memory>
#include <cstdio>
double now(){return 0;}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
struct Edge{int a,b,kind;float uniform,offset;};
V colmap(float a,float max){float t=sqrtf(std::clamp(fabsf(a)/max,0.f,1.f));return t<.5f?lerp(V{47,112,177},V{77,206,189},t*2):lerp(V{77,206,189},V{250,180,45},(t-.5f)*2);}
struct Art{Frame&f;uint64_t samples=0;
 Point p(V a,V n,V c,float u,float v,bool cooked){float rough=.55f;if(cooked){auto s=texmat::tissue::CookedBank::sample(texmat::tissue::Bone,unsigned(u*127),unsigned(v*127),0);n=(n+V{(s.nx-128)/650.f,0,(s.ny-128)/650.f}).normal();rough=s.rough/255.f;c=c*(.75f+.25f*s.ao/255.f);samples++;}
 V k=V{-.5f,.85f,.5f}.normal(),j=V{.6f,.3f,.75f}.normal();float d=.36f+.68f*std::max(0.f,n.dot(k))+.30f*std::max(0.f,n.dot(j));float sp=powf(std::max(0.f,n.dot((k+(f.eye-a).normal()).normal())),8+40*(1-rough));return {f.camera(a),u,v,c*d+V{18,19,24}*sp};}
 void bar(V a,V b,float r,V col,bool cooked){V e=(b-a).normal();V t=cross(e,fabsf(e.y)>.9f?V{1,0,0}:V{0,1,0}).normal(),s=cross(e,t).normal();constexpr int N=10;
 for(int i=0;i<N;i++){float x=6.2831853f*i/N,z=6.2831853f*(i+1)/N;V n=t*cosf(x)+s*sinf(x),m=t*cosf(z)+s*sinf(z);auto A=p(a+n*r,n,col,i/float(N),0,cooked),B=p(a+m*r,m,col,(i+1)/float(N),0,cooked),C=p(b+m*r,m,col,(i+1)/float(N),1,cooked),D=p(b+n*r,n,col,i/float(N),1,cooked);f.tri(A,B,C,Frame::SOLID,.01f);f.tri(A,C,D,Frame::SOLID,.01f);}
 }
};
int main(int argc,char**argv){assert(argc==3);int only=atoi(argv[2]);assert(only>=0&&only<3);std::ifstream in(argv[1]);int nn,ne;in>>nn>>ne;std::vector<V> v(nn);std::vector<Edge> es(ne);for(auto&x:v)in>>x.x>>x.y>>x.z;float max=0;for(auto&e:es){in>>e.a>>e.b>>e.kind>>e.uniform>>e.offset;max=std::max({max,fabsf(e.uniform),fabsf(e.offset)});}assert(in&&nn==190&&ne==969&&max>0);
 auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});f->resolution(2);f->useLuminar=true;f->brixtonMode=true;f->brixtonTransport=true;f->fogRamp=0;f->useCharacterShadows=false;assert(f->texmatActive());
 auto&field=f->brixtonField;field.step=.65f;field.lamps.push_back({{-2,3.4f,2.3f},{1.f,.91f,.76f},8,2.3f,false});field.lamps.push_back({{2,2.8f,1.8f},{.53f,.78f,1.f},8,2.1f,false});field.add({-4,0,-3},{4,0,-3},{4,4,-3});field.add({-4,0,-3},{4,4,-3},{-4,4,-3});field.bake();
 f->eye={2.0f,3.1f,4.0f};V target{0,.68f,0};f->forward=(target-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=1800;f->cx=960;f->cy=540;
 f->image.resize(f->width*f->height);for(int y=0;y<f->height;y++){auto c=lerp(V{17,28,42},V{47,61,75},y/float(f->height));std::fill_n(f->image.begin()+size_t(y)*f->width,f->width,pack(c));}
 f->depth.assign(f->image.size(),0);f->brixtonEmission.assign(f->image.size(),0);f->tris.clear();for(auto&b:f->bins)b.clear();f->texmatShaded.fill(0);f->brixtonLit.fill(0);
 Art a{*f};
 for(int panel=only;panel<=only;panel++){V o{0,.18f,0};for(auto&e:es){float r=e.kind==2?.021f:e.kind==3?.015f:.018f;V c=panel==0?V{218,201,164}:colmap(panel==1?e.uniform:e.offset,max);a.bar(v[e.a]*.92f+o,v[e.b]*.92f+o,r,c,panel==0);}}
 f->raster();fprintf(stderr,"nodes=%d members=%d submitted=%zu cooked_Bone_samples=%llu native_scene_material_writes=%llu Luminar_rays=%llu\n",nn,ne,f->tris.size(),(unsigned long long)a.samples,(unsigned long long)f->texmatPixels(),(unsigned long long)field.rays);assert(only!=0||a.samples>0);
 std::vector<unsigned char> row(f->width*3);for(int y=0;y<f->height;y++){for(int x=0;x<f->width;x++){auto q=f->image[y*f->width+x];row[3*x]=q;row[3*x+1]=q>>8;row[3*x+2]=q>>16;}assert(fwrite(row.data(),1,row.size(),stdout)==row.size());}
}
