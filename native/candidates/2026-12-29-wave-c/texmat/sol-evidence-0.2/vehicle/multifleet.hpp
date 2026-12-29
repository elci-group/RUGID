#pragma once
#include <unordered_map>
#include <zlib.h>
#include "sol-lens-owners.hpp"
#include "mustang-front-optic.hpp"
struct FleetMesh {
 struct Tri{uint8_t role,r,g,b,wheel,lamp,pad[2];float p[3][5];};static_assert(sizeof(Tri)==68);
 struct Pivot {V c{};float rad=0;int count=0;};
 std::string name;const sol_lens::Owner* lensOwner=nullptr;bool lensRepair=true;bool mustangFrontTrusted=false,mustangFrontOptic=false;
#ifdef MUSTANG_PROBE
 bool omitFrontProbe=false;
#endif
std::vector<Tri> faces;V extent{},head[2]{};int headCount[2]{};Pivot wh[4]{};bool two=false;
 static bool load(FleetMesh&f,const std::string&name,V dim,const std::array<Pivot,4>&p,bool tw){f.name=name;f.extent=dim*.5f;f.wh[0]=p[0];f.wh[1]=p[1];f.wh[2]=p[2];f.wh[3]=p[3];f.two=tw;
  std::vector<unsigned char>b;if(!FleetDraw::raw((name+".meshz").c_str(),b)||b.size()<20||memcmp(b.data(),"VFLEET1",7))return false;unsigned n=FleetDraw::u(b.data()+8),len=FleetDraw::u(b.data()+12),crc=FleetDraw::u(b.data()+16);
  std::vector<unsigned char>raw;if(!FleetDraw::inflateBlob(b,20,len,crc,raw)||len!=n*sizeof(Tri))return false;f.faces.resize(n);memcpy(f.faces.data(),raw.data(),raw.size());
  for(const auto&t:f.faces){if(t.role<78||t.role>90||t.wheel>4||t.lamp>9)return false;if(t.role==79&&(t.wheel||t.lamp))return false;}
  f.mustangFrontTrusted=name=="Mustang"&&mustang_front::validate(f.faces,crc);f.mustangFrontOptic=mustang_front::enabled()&&f.mustangFrontTrusted;
  f.lensOwner=sol_lens::find(name);f.lensRepair=sol_lens::enabled();
  if(f.lensRepair&&!sol_lens::validate(f.lensOwner,f.faces.data(),f.faces.size(),crc))return false;
  for(auto&t:f.faces)if(t.lamp==2||t.lamp==3){unsigned k=t.lamp-2;for(auto&v:t.p)f.head[k]=f.head[k]+V{v[0],v[1],v[2]};f.headCount[k]+=3;}
  for(int i=0;i<2;i++)if(f.headCount[i])f.head[i]=f.head[i]/f.headCount[i];
  for(int k=0;k<4;k++)if(f.wh[k].rad<.07f||f.wh[k].rad>.55f||(!tw&&fabsf(f.wh[k].c.z)<f.extent.z*.38f)||fabsf(f.wh[k].c.y-f.wh[k].rad)>.06f)f.wh[k].rad=0;
  if(tw){f.wh[2]=f.wh[0];f.wh[3]=f.wh[1];f.wh[0].c.z=f.wh[1].c.z=f.wh[2].c.z=f.wh[3].c.z=0;}
  return true;
 }
 void draw(Frame&f,V at,float yaw,float dist,const teef_lamps::Input&ctl,teef_lamps::State st,uint64_t tick)const{
  const float c=cosf(yaw),s=sinf(yaw);
  struct Rotation{float c,s;V pivot;};Rotation spins[4];for(int i=0;i<4;i++){float a=wh[i].rad>0?dist/wh[i].rad:0;spins[i]={cosf(a),sinf(a),wh[i].c};}
  for(uint32_t faceIndex=0;faceIndex<faces.size();++faceIndex){const auto&t=faces[faceIndex];V p[3];for(int j=0;j<3;j++){V a={t.p[j][0],t.p[j][1],t.p[j][2]};if(t.wheel>=1&&t.wheel<=4&&wh[t.wheel-1].rad>0){auto w=spins[t.wheel-1];V q=a-w.pivot;a=w.pivot+V{q.x*w.c+q.y*w.s,-q.x*w.s+q.y*w.c,q.z};}p[j]=at+V{a.x*c-a.z*s,a.y,a.x*s+a.z*c};}
   V n=cross(p[1]-p[0],p[2]-p[0]).normal();V base{float(t.r),float(t.g),float(t.b)};
   V col=base*(.65f+.35f*clamp(n.y));int tex=Frame::CAR_FIRST+int(std::clamp<int>(t.role,78,90))-78;
   const bool activeFront=mustangFrontTrusted&&mustangFrontOptic&&f.vehicleGlassEnabled&&mustang_front::contains(faceIndex);
#ifdef MUSTANG_PROBE
   if(activeFront&&omitFrontProbe)continue;
#endif
   if(activeFront)tex=Frame::vehicleGlassTex(vehicle_texmat::Profile::LampMustang);
   else if(lensRepair&&f.vehicleGlassEnabled&&sol_lens::contains(lensOwner,faceIndex))tex=Frame::vehicleGlassTex(vehicle_texmat::Profile(lensOwner->profile));
   else if(t.role==79&&t.lamp==0&&f.vehicleGlassEnabled){V mid=(p[0]+p[1]+p[2])*(1.f/3);float localX=(mid.x-at.x)*c+(mid.z-at.z)*s;float localNx=n.x*c+n.z*s;vehicle_texmat::Profile front=vehicle_texmat::Profile::Laminated;if(name=="TX"||name=="TX4"||name=="BMW")front=vehicle_texmat::Profile::TaxiMPV;else if(name=="Truck"||name=="Van")front=vehicle_texmat::Profile::Commercial;else if(name=="Mustang"||name=="Beetle")front=vehicle_texmat::Profile::Classic;tex=Frame::vehicleGlassTex(vehicle_texmat::classify(localX,localNx,extent.x,two,f.vehicleRearPrivacy&&(name=="Tesla"||name=="Patrol"),name=="Bus",false,front));}
   if(!activeFront&&t.lamp>=2&&t.lamp<=9){float e=teef_lamps::output(teef_lamps::Lens(t.lamp/2),t.lamp%2,ctl,st,tick);if(e>.15f){V radiance=t.lamp/2==teef_lamps::Red?V{255,25,12}:t.lamp/2==teef_lamps::Amber?V{255,150,12}:V{248,251,255};col=base*.10f+radiance*(1.5f*e);tex=Frame::CAR_LAMP;}}
   auto q=[&](int j){return Point{f.camera(p[j]),t.p[j][3],t.p[j][4],col};};f.tri(q(0),q(1),q(2),tex,.03f);
  }
 }
};
inline void drawRider(Frame&f,const FleetMesh&m,V at,float yaw,float travel,unsigned id){
 if(!m.two)return;
 V a{cosf(yaw),0,sinf(yaw)},r=a.side();bool sco=m.name.find("Scooter")!=std::string::npos;bool moto=m.name.find("Moto")!=std::string::npos;
 float y=sco?1.03f:moto?.85f:.94f;float xx=sco?-.08f:moto?-.22f:-.17f;V hip=at+a*xx+Y*y;
 V chest=hip+Y*(sco?.42f:.37f)+a*(sco?.04f:moto?.21f:.18f);
 teef_char::BodyPose p{};p.root=at;p.centre=hip;p.pelvis=hip;p.chest=chest;p.neck=chest+Y*.16f;p.up=(chest-hip).normal();p.forward=a;p.right=r;p.handClose=.75f;p.exposure=1;
 const float barX=sco?m.extent.x*.66f:moto?.43f:m.extent.x*.51f,barY=sco?m.extent.y*1.87f:moto?1.06f:m.extent.y*1.86f;
 for(int k=0;k<2;k++){float side=k?1:-1;V shoulder=chest+r*(side*.17f),hand=at+a*barX+Y*barY+r*(side*.27f);p.arms[k][0]=shoulder;p.arms[k][1]=(shoulder+hand)*.5f+r*(side*.03f)-Y*.09f;p.arms[k][2]=hand;float ph=travel/0.32f+k*3.14159f;V foot=at+r*(side*(sco?.065f:.12f))+a*(sco?-.12f+side*.115f:moto?-.05f:.1f*cosf(ph))+Y*(sco?.17f:moto?.28f:.33f+.105f*sinf(ph));p.legs[k][0]=hip+r*side*.095f;p.legs[k][1]=(hip+foot)*.5f+a*.14f+r*side*.04f;p.legs[k][2]=foot;}
 teef_human::draw(f,p,id%10,true);
}
