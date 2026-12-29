#pragma once
// Exact DCE original terrain triangles (4294 valid exported, first object's 4295 source faces).
// Root flare surfaces are opt-in derived render geometry, canonical IDs and control points untouched.
struct RootSupport{
 struct Ground{V a,b,c;};
 std::vector<Ground> g;
 uint64_t uvEdges=0,chartSeams=0;float uvEdgeError=0,uvAxisError=0,chartResetM=0;uint64_t groundSamples=0,miss=0,rootRings=0,collarRings=0,rootVertices=0;
 float maxContactError=0,maxRadiusRatio=0,maxCollarRatio=0;
 void load(const char* path){
  std::ifstream f(path,std::ios::binary);char head[8];uint32_t n;f.read(head,8);f.read((char*)&n,4);assert(n==106566);
  for(unsigned i=0;i<4294;i++){struct Raw{unsigned char role,r,g,b;float p[15];}r;static_assert(sizeof r==64);f.read((char*)&r,sizeof r);assert(f&& (r.role==69||r.role==71||r.role==74));auto v=[&](int j){return V{r.p[5*j],r.p[5*j+1],r.p[5*j+2]};};g.push_back({v(0),v(1),v(2)});}
 }
 float ground(float x,float z,float fallback){
  groundSamples++;for(auto&t:g){V a=t.a,b=t.b,c=t.c;float den=(b.z-c.z)*(a.x-c.x)+(c.x-b.x)*(a.z-c.z);if(fabsf(den)<1e-10)continue;float u=((b.z-c.z)*(x-c.x)+(c.x-b.x)*(z-c.z))/den,v=((c.z-a.z)*(x-c.x)+(a.x-c.x)*(z-c.z))/den,w=1-u-v;
   if(min(u,min(v,w))>=-1e-5f)return a.y*u+b.y*v+c.y*w;}
  miss++;return fallback;
 }
 V ring(const C::CubicBranch& b,const T::State&t,V a,uint16_t at,unsigned i,unsigned R,unsigned ordinal){
  unsigned j=(i%R)*32/R,j2=(j+1)&31;float f=float(((i%R)*32)%R)/R;
  V s0=vu(C::surface_um(b,at,j)),s1=vu(C::surface_um(b,at,j2));
  V p=a+s0*(1-f)+s1*f,center=a+vu(C::point_um(b,at)),off=p-center;
  float rad=b.radius_um0*1e-6f,dist=(center-(a+vu(b.start_um))).length();
  if(b.depth==0){
   // True basal crown with asymmetric narrow buttress toes; each root has unique
   // angular centre, width, axial height and reach, fading into trunk without a rotational skirt.
   float h=dist,extent=max(.19f,rad*2.0f),k=clamp(1-h/extent);
   if(k>0){
    uint64_t seed=T::mix(t.seed^b.id);unsigned lobes=5+seed%2;float theta=atan2f(off.z,off.x),phase=float((seed>>16)&65535)*2*pi/65536;
    float gain=1+.04f*k,rootProfile=0;
    for(unsigned r=0;r<lobes;r++){
     auto hash=T::mix(seed^uint64_t(r+1)*0x9e3779b97f4a7c15ull);
     float random=float(hash&65535)/65535.f,random2=float((hash>>16)&65535)/65535.f,random3=float((hash>>32)&65535)/65535.f;
     float ht=extent*(.45f+.55f*random2);float q=clamp(1-sqrtf(h/max(.025f,ht)));
     float yaw=phase+r*2*pi/lobes+(random-.5f)*.42f+.15f*(random3-.5f)*(1-q);
     float width=.14f+.09f*random3;float delta=wrap(theta-yaw);
     float shape=expf(-sq(delta/width));float toe=(1.0f+2.0f*random)*shape*q*q;
     gain+=toe;rootProfile=max(rootProfile,shape*q);
    }
    p.x=center.x+off.x*gain;p.z=center.z+off.z*gain;
    maxRadiusRatio=max(maxRadiusRatio,gain);rootVertices++;
    float terrain=ground(p.x,p.z,a.y);float blend=at==0?1.f:max(k*k,rootProfile);float target=terrain-.012f+h;
    p.y=mix(p.y,target,blend);
    if(at==0){maxContactError=max(maxContactError,fabsf(p.y-(terrain-.012f)));assert(fabsf(p.y-(terrain-.012f))<.0001f);}
   }
  }else if(!ordinal&&b.depth<=2&&rad>.025f){
   // Collar is integrated into the branch ring, no detached overlapping torus; exact start and endpoint retained.
   float k=dist/max(.035f,rad*2.6f);if(k<1){float gain=1+.25f*sinf(pi*k);p=center+off*gain;maxCollarRatio=max(maxCollarRatio,gain);collarRings++;}
  }
  return p;
 }
};
