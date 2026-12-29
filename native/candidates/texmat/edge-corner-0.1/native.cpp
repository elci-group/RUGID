#include "render.hpp"
#include "fixture.hpp"
#include <chrono>
#include <cassert>
#include <cstdio>
#include <fstream>
double now(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
namespace e=texmat_edges;
V native(e::P p){return {float(p.x),float(p.y),float(p.z)};}
void dump(Frame&f,const char*path){FILE*o=fopen(path,"wb");assert(o);fprintf(o,"P6\n%d %d\n255\n",f.width,f.height);for(auto q:f.image){unsigned char c[3]={(unsigned char)q,(unsigned char)(q>>8),(unsigned char)(q>>16)};fwrite(c,1,3,o);}fclose(o);}
int main(int argc,char**argv){
 assert(argc==2);int material=atoi(argv[1]);assert(material==0||material==1);
 auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});f->resolution(1);
 f->useLuminar=true;assert(f->texmatActive()&&f->texmatBank.tile(77)&&f->texmatBank.tile(78)&&f->texmatBank.tile(79));f->t=12;f->wet=0;f->fogRamp=0;f->useCharacterShadows=false;f->haze={32,40,50};
 V target=material?V{0,.065f,0}:V{0,.077f,0};
 f->eye=target+(material?V{-.23f,.16f,.33f}:V{-.28f,.19f,.55f});f->forward=(target-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=f->width*(material?1.03f:.90f);
 e::Light lamp{{-.36,.42,.37},.92};
 f->regionalLights.push_back({native(lamp.p),1.f});
 std::vector<unsigned> base,improved;
 for(int pass=0;pass<4;pass++){
  bool bevel=pass>0;f->useLuminar=pass!=3;auto mesh=material?e::metal(bevel):e::brickWall(bevel);e::RayTree rays(mesh);
  f->tris.clear();for(auto&b:f->bins)b.clear();f->image.assign(f->width*f->height,pack(V{37,43,50}));f->depth.assign(f->image.size(),0);f->texmatShaded.fill(0);
  unsigned back=0,blocked=0,reflected=0;double leakage=0;auto start=now();std::map<std::array<int64_t,4>,e::Exposure> vertexCache;
  for(unsigned i=0;i<mesh.f.size();i++){auto&t=mesh.f[i];auto normal=e::normal(mesh,i);auto center=e::centre(mesh,i);auto exposure=e::evaluate(rays,center,normal,i,lamp);
   back+=exposure.back;blocked+=exposure.blocked;reflected+=exposure.reflect>0;
   if(exposure.back||exposure.blocked)leakage=std::max(leakage,exposure.direct);
   V colour=t.material==e::Material::Brick?V{207,115,72}:t.material==e::Material::Steel?V{189,205,215}:t.material==e::Material::Mortar?V{174,170,156}:V{153,159,164};
   if(t.material==e::Material::Brick){float k=.9f+.15f*float(e::rand01(e::hash(t.object)));colour=colour*k;}
   auto point=[&](int j){auto p=mesh.v[t.i[j]].p;auto v=t.uv[j];
    // Shared geometric vertices receive their own physically occluded source sample.
    // Flat adjacent triangles therefore interpolate the same point values.
    std::array<int64_t,4> key{int64_t(t.i[j]),int64_t(llround(normal.x*1e9)),int64_t(llround(normal.y*1e9)),int64_t(llround(normal.z*1e9))};auto it=vertexCache.find(key);if(it==vertexCache.end())it=vertexCache.emplace(key,e::evaluate(rays,p,normal,~0u,lamp)).first;auto vertexExposure=it->second;if(vertexExposure.back||vertexExposure.blocked)leakage=std::max(leakage,vertexExposure.direct);
    double spec=0;
    if(t.material==e::Material::Steel){
      e::P view=e::unit(e::P{f->eye.x,f->eye.y,f->eye.z}-p);
      double cosNV=normal.dot(view);
      if(cosNV>0){
        e::P refl=e::unit(normal*(2*cosNV)-view);
        auto h=rays.trace(p+normal*2e-6,refl,1.2,i);
        if(h.hit&&h.normal.dot(refl*-1)>0){
          bool ob=false;double reflectedLight=e::directAt(rays,h.p,h.normal,h.face,lamp,ob);
          double fresnel=.58+.42*pow(1-e::clamp(cosNV,0,1),5);
          spec=e::clamp(reflectedLight*e::descriptor(mesh.f[h.face].material).reflectance*fresnel*.42/(1+h.distance*h.distance),0,1-vertexExposure.direct-vertexExposure.reflect);
        }
      }
    }
    double diffuse=.14+.92*vertexExposure.direct+.8*vertexExposure.reflect+spec;
    if(t.material==e::Material::Brick)diffuse*=1+.035*sin(290*p.x+130*p.y+110*p.z)*cos(195*p.x-236*p.y+43*p.z);
    return Point{f->camera(native(p)),float(v[0]),float(v[1]),colour*float(diffuse)};};
   auto n0=f->tris.size();unsigned page=e::descriptor(t.material).page;
   f->tri(point(0),point(1),point(2),Frame::DIESEL_FIRST+page-66,.025f);
   // True outward normal, geometric tangent basis, and ray visibility are authoritative.
   // Native raster remains unchanged; replace only fixture's source terms after clipping.
   TexMatTerms terms{};
   if(exposure.direct>0){e::P p=mesh.v[t.i[0]].p,q=mesh.v[t.i[1]].p,r=mesh.v[t.i[2]].p;
    auto uv0=t.uv[0],uv1=t.uv[1],uv2=t.uv[2];double du1=uv1[0]-uv0[0],dv1=uv1[1]-uv0[1],du2=uv2[0]-uv0[0],dv2=uv2[1]-uv0[1],det=du1*dv2-dv1*du2;
    if(fabs(det)>1e-14){e::P tangent=e::unit(((q-p)*dv2-(r-p)*dv1)/det);tangent=e::unit(tangent-normal*normal.dot(tangent));e::P bi=e::unit(e::cross(normal,tangent));
     e::P bv=((r-p)*du1-(q-p)*du2)/det;if(bi.dot(bv)<0)bi=bi*-1;
     e::P view=e::unit(e::P{f->eye.x,f->eye.y,f->eye.z}-center),half=e::unit(view+exposure.incoming);
     auto frame=[&](e::P v){return V{float(v.dot(tangent)),float(v.dot(bi)),float(v.dot(normal))};};
     terms={frame(exposure.incoming),frame(half),float(exposure.direct)};
    }
   }
   for(size_t j=n0;j<f->tris.size();j++){f->tris[j].material=terms;f->tris[j].normal=native(normal);}
  }
  f->raster();uint64_t hash=14695981039346656037ull;size_t pixels=0,diff=0;for(size_t i=0;i<f->image.size();i++){auto q=f->image[i];hash=(hash^q)*1099511628211ull;pixels+=q!=pack(V{37,43,50});if(pass)diff+=q!=base[i];}
  if(pass==0){base=f->image;dump(*f,material?"steel-sharp.ppm":"brick-sharp.ppm");}else if(pass==1){improved=f->image;assert(diff>100);dump(*f,material?"steel-rounded.ppm":"brick-rounded.ppm");}else if(pass==2){assert(improved==f->image);}else{assert(improved!=f->image);assert(f->texmatPixels()==0);}
  assert(leakage==0);
  printf("NATIVE material=%d pass=%d resolution=%dx%d Luminar=%d tris=%zu visible=%zu changed=%zu texmatSamples=%llu back=%u blocked=%u bounce=%u sourceLeak=%.9f hash=%016llx ms=%.2f\n",material,pass,f->width,f->height,f->useLuminar,f->tris.size(),pixels,diff,(unsigned long long)f->texmatPixels(),back,blocked,reflected,leakage,(unsigned long long)hash,1000*(now()-start));
 }
}
