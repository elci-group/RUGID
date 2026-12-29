#pragma once
// Include after Park (Bike, posed) and tough_geo_cache.hpp. Only data from
// completed mesh-bank reads or a constructed closed family fallback enters.
namespace teef_east::vehicle_contact {
using namespace rugid_tough;
struct Hull {
 V lo{},hi{}; float radius=0,mass=0;
 bool valid=false,fallback=false;
};
constexpr std::array<float,Families> kg{1190,1460,1570,1720,1940,2380,10200,11900};
constexpr std::array<V,Families> fallbackSize{{
 {1.75f,1.49f,3.84f},{1.82f,1.50f,4.55f},{1.83f,1.53f,4.68f},{1.90f,1.69f,4.48f},
 {1.93f,1.78f,5.08f},{1.99f,2.45f,5.48f},{2.46f,3.54f,8.16f},{2.54f,3.18f,10.95f}
}};
inline Mesh fallbackMesh(Family f){
 // A complete closed 28-triangle hull: bevel across the front and rear
 // ends, side/body faces and end caps. Also drawable by normal Mesh path.
 Mesh m;
 if(unsigned(f)>=Families)return m;
 const V d=fallbackSize[f];const float x=d.x*.5f,z=d.z*.5f,bevel=.14f;
 const V ring[]={{-x+bevel,0,-z},{x-bevel,0,-z},{x,0,-z+bevel},{x,0,z-bevel},
                 {x-bevel,0,z},{-x+bevel,0,z},{-x,0,z-bevel},{-x,0,-z+bevel}};
 for(int layer=0;layer<2;layer++)for(V v:ring)m.vertices.push_back({v.x,layer?d.y:.09f,v.z});
 auto add=[&](int a,int b,int c,int mat){m.triangles.push_back({uint16_t(a),uint16_t(b),uint16_t(c),uint8_t(mat),0});};
 for(int i=0;i<8;i++){int j=(i+1)%8;add(i,j,j+8,0);add(i,j+8,i+8,0);}
 for(int i=1;i<7;i++){add(0,i+1,i,1);add(8,8+i,9+i,0);}
 return m;
}
inline Hull fromMesh(const Mesh& mesh,Family f,bool fallback=false){
 if(unsigned(f)>=Families||mesh.vertices.size()<8||mesh.vertices.size()>1024||
    mesh.triangles.size()<12||mesh.triangles.size()>1024)return {};
 V lo{1e9f,1e9f,1e9f},hi=lo*-1; std::array<bool,1024> used{};
 for(const auto&t:mesh.triangles){
    if(t.a>=mesh.vertices.size()||t.b>=mesh.vertices.size()||t.c>=mesh.vertices.size()||
       t.a==t.b||t.a==t.c||t.b==t.c)return {};
    used[t.a]=used[t.b]=used[t.c]=true;
 }
 for(size_t i=0;i<mesh.vertices.size();i++)if(used[i]){
    auto v=mesh.vertices[i];
    if(!(fabsf(v.x)<=4&&v.y>=-.03f&&v.y<=7&&fabsf(v.z)<=12))return {};
    lo={min(lo.x,v.x),min(lo.y,v.y),min(lo.z,v.z)};
    hi={max(hi.x,v.x),max(hi.y,v.y),max(hi.z,v.z)};
 }
 if(!(hi.x-lo.x>.7f&&hi.y-lo.y>.4f&&hi.z-lo.z>1.5f))return {};
 const V extent{max(fabsf(hi.x),fabsf(lo.x)),0,max(fabsf(hi.z),fabsf(lo.z))};
 return {lo,hi,extent.span(),kg[f],true,fallback};
}
struct Catalog {
 std::array<Hull,Count> cooked{};
 std::array<Hull,Families> estimates{};
 std::array<Mesh,Families> fallback{};
 size_t complete=0;
 explicit Catalog(const char* path){
    for(unsigned f=0;f<Families;f++){
       const auto family=Family(f);fallback[f]=fallbackMesh(family);
       estimates[f]=fromMesh(fallback[f],family,true);
    }
    Bank bank;if(!path||!bank.open(path))return;
    for(unsigned id=1;id<=Count;id++){
       Mesh m;
       if(!bank.read(id,0,m))continue;
       const Family f=Family((id-1)/PerFamily);
       cooked[id-1]=fromMesh(m,f);
       complete+=size_t(cooked[id-1].valid);
    }
 }
 const Hull* get(unsigned id,Family family)const{
    if(unsigned(family)>=Families)return nullptr;
    if(id>0&&id<=Count&&(id-1)/PerFamily==unsigned(family)&&cooked[id-1].valid)
       return &cooked[id-1];
    return estimates[family].valid?&estimates[family]:nullptr;
 }
 const Mesh* fallbackFor(Family family)const{return unsigned(family)<Families?&fallback[family]:nullptr;}
};
struct VehicleMotion{
 uint64_t token=0;
 unsigned model=0;Family family=Compact;
 V from{},to{},frontFrom{1,0,0},frontTo{1,0,0},velocity{};
};
struct Report{
 bool contact=false,fallback=false;
 size_t slot=0;
 uint64_t token=0;
 unsigned model=0;
 float toi=1,impulse=0,overlap=0;
 V normal{},npcDeltaV{};
 float closing=0,reducedMass=0;V localPoint{},localNormal{};
};
struct Sweep {bool hit=false;float t=1,penetration=0;V normal{};};
inline float component(V p,int i){return i==0?p.x:i==1?p.y:p.z;}
inline Sweep slab(V p,V q,V lo,V hi){
 float near=0,far=1;V normal{};
 const V dirs[]={{1,0,0},{0,1,0},{0,0,1}};float depth=1e6f;V push{};
 bool inside=true;
 for(int i=0;i<3;i++){
    const float a=component(p,i),d=component(q-p,i),l=component(lo,i),h=component(hi,i);
    if(a<l||a>h)inside=false;
    const float A=a-l,B=h-a;
    if(A<depth){depth=A;push=dirs[i]*-1;}
    if(B<depth){depth=B;push=dirs[i];}
    if(fabsf(d)<1e-8f){if(a<l||a>h)return {};continue;}
    float t0=(l-a)/d,t1=(h-a)/d;const V n=dirs[i]*(d>0?-1.f:1.f);
    if(t0>t1)std::swap(t0,t1);
    if(t0>=near){near=t0;normal=n;}
    far=min(far,t1);if(near>far)return {};
 }
 if(inside)return {true,0,max(0.f,depth),push};
 return near>=0&&near<=1&&far>=near?Sweep{true,near,0,normal}:Sweep{};
}
inline Sweep sphere(V p,V q,float sphereR,const VehicleMotion& m,const Hull& hull){
 const auto a=m.frontFrom,b=m.frontTo;
 if(!(a.span()>.1f&&b.span()>.1f))return {};
 const float yaw0=atan2f(a.z,a.x),delta=wrap(atan2f(b.z,b.x)-yaw0);
 const int slices=max(1,min(8,int(ceilf(fabsf(delta)/.065f))));
 // Finite segment uses relative vehicle translation at both interval
 // ends. Rotating extents are enclosed around the mid-angle, preventing
 // corner tunnelling (with explicitly conservative boundary contacts).
 for(int k=0;k<slices;k++){
    const float t0=float(k)/slices,t1=float(k+1)/slices;
    const V f=dir(yaw0+delta*(t0+t1)*.5f),s=f.side();
    const auto local=[&](float t){const V d=(p+(q-p)*t)-(m.from+(m.to-m.from)*t);return V{d.dot(s),d.y,d.dot(f)};};
    const float pad=2.f*hull.radius*sinf(fabsf(delta)*.25f/slices)+.003f;
    const V expand{sphereR+pad,sphereR,sphereR+pad};
    Sweep r=slab(local(t0),local(t1),hull.lo-expand,hull.hi+expand);
    if(!r.hit)continue;
    r.t=mix(t0,t1,r.t);
    r.normal=s*r.normal.x+Y*r.normal.y+f*r.normal.z;
    return r;
 }
 return {};
}
inline bool poseValid(V p){return fabsf(p.x)<1e5f&&fabsf(p.z)<1e5f&&fabsf(p.y)<1e4f;}
inline Report resolve(Bike& bike,const Bike& before,VehicleMotion* actors,size_t n,const Catalog& cat){
 // At most 128 simulated identities, stable-token tie break. A camera
 // position, visible flag or render residency never enters this function.
 if(!actors||n>128||!poseValid(bike.p)||!poseValid(before.p))return {};
 struct Limb{V centre;float radius;int group;};
 const Limb limb[]={{{0,.345f,-.676f},.315f,2},{{0,.345f,.676f},.315f,1},
                    {{0,.81f,.04f},.30f,4},{{0,1.18f,.08f},.315f,4},{{0,1.48f,.06f},.20f,5}};
 V start[5],end[5];
 for(int i=0;i<5;i++){
    start[i]=posed(before,limb[i].centre,limb[i].group,before.clock,false,false);
    end[i]=posed(bike,limb[i].centre,limb[i].group,bike.clock,false,false);
 }
 Sweep first;const Hull* body=nullptr;size_t index=0;int selectedLimb=0;
 for(size_t a=0;a<n;a++){
    const auto& m=actors[a];
    if(!m.token||!poseValid(m.from)||!poseValid(m.to))continue;
    const Hull* c=cat.get(m.model,m.family);if(!c)continue;
    const V base=before.p-m.from,rel=(bike.p-before.p)-(m.to-m.from);
    const float tf=clamp(-(base.x*rel.x+base.z*rel.z)/max(1e-7f,rel.x*rel.x+rel.z*rel.z));
    if((base+rel*tf).span()>c->radius+1.6f)continue;
    for(int i=0;i<5;i++){
       const Sweep hit=sphere(start[i],end[i],limb[i].radius,m,*c);
       if(!hit.hit)continue;
       if(!first.hit||hit.t<first.t-1e-6f||
          (fabsf(hit.t-first.t)<=1e-6f&&(m.token<actors[index].token||
           (m.token==actors[index].token&&hit.penetration>first.penetration)))){ first=hit;index=a;body=c;selectedLimb=i; }
    }
 }
 if(!first.hit)return {};
 auto& vehicle=actors[index];
 const V nrm=first.normal;
 const float bikeKg=clamp(bike.massKg+78.f,95.f,315.f),vehKg=body->mass;
 const float closing=max(0.f,-(bike.v-vehicle.velocity).dot(nrm));
 const float J=min(7500.f,(1.04f*closing)/(1.f/bikeKg+1.f/vehKg));
 const V npcDelta=nrm*(-J/vehKg);
 // Bounded depenetration and pose backtracking; remainders are discarded
 // conservatively rather than allowing a later surface crossing this tick.
 bike.p=before.p+(bike.p-before.p)*max(0.f,first.t-.001f)+nrm*(.0025f+min(.24f,first.penetration));
 bike.yaw=wrap(before.yaw+wrap(bike.yaw-before.yaw)*first.t);
 bike.travel=mix(before.travel,bike.travel,first.t);bike.spin=bike.travel/.345f;
 bike.v=bike.v+nrm*(J/bikeKg);
 vehicle.velocity=vehicle.velocity+npcDelta;
 bike.hit=max(bike.hit,clamp(closing*.088f));bike.brace=max(bike.brace,bike.hit);
 bike.struck=WALL;
 const float rotation0=atan2f(vehicle.frontFrom.z,vehicle.frontFrom.x);
 const auto heading=dir(rotation0+wrap(atan2f(vehicle.frontTo.z,vehicle.frontTo.x)-rotation0)*first.t);
 const auto side=heading.side();
 const V rel=(start[selectedLimb]+(end[selectedLimb]-start[selectedLimb])*first.t)-nrm*limb[selectedLimb].radius
             -(vehicle.from+(vehicle.to-vehicle.from)*first.t);
 Report out{true,body->fallback,index,vehicle.token,vehicle.model,first.t,J,first.penetration,nrm,npcDelta};
 out.closing=closing;out.reducedMass=1.f/(1.f/bikeKg+1.f/vehKg);
 out.localPoint={rel.dot(side),rel.y,rel.dot(heading)};
 out.localNormal={nrm.dot(side),nrm.y,nrm.dot(heading)};
 return out;
}
}
