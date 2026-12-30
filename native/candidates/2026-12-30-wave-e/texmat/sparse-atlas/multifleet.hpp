#pragma once
#include <unordered_map>
#include <zlib.h>
struct FleetMesh {
 struct Tri{uint8_t role,r,g,b,wheel,lamp,pad[2];float p[3][5];};static_assert(sizeof(Tri)==68);
 struct Pivot {V c{};float rad=0;int count=0;};
 bool spSourceVerified=false; std::string name;std::vector<Tri> faces;std::vector<uint8_t> paint;V extent{},head[2]{};int headCount[2]{};Pivot wh[4]{};bool two=false;
 static bool load(FleetMesh&f,const std::string&name,V dim,const std::array<Pivot,4>&p,bool tw){f.spSourceVerified=false;f.name=name;f.extent=dim*.5f;f.wh[0]=p[0];f.wh[1]=p[1];f.wh[2]=p[2];f.wh[3]=p[3];f.two=tw;
  std::vector<unsigned char>b;if(!FleetDraw::raw((name+".meshz").c_str(),b)||b.size()<20||memcmp(b.data(),"VFLEET1",7))return false;unsigned n=FleetDraw::u(b.data()+8),len=FleetDraw::u(b.data()+12),crc=FleetDraw::u(b.data()+16);
  if(name=="Sprinter"&&(n!=48004u||len!=3264272u||crc!=2079786822u))return false;
  std::vector<unsigned char>raw;if(!FleetDraw::inflateBlob(b,20,len,crc,raw)||len!=n*sizeof(Tri))return false;f.faces.resize(n);memcpy(f.faces.data(),raw.data(),raw.size());
  // Sidecar references exact cooked mesh CRC and count; missing masks fail closed.
  std::vector<unsigned char> mask;const char* side=getenv("TEEF_VEHICLE_PAINT_MASKS");
  if(side&&FleetDraw::raw((std::string(side)+"/"+name+".paint").c_str(),mask)){
   if(mask.size()!=20+n||memcmp(mask.data(),"VPAINT1",7)||FleetDraw::u(mask.data()+8)!=n||FleetDraw::u(mask.data()+12)!=crc||crc32(0,mask.data()+20,n)!=FleetDraw::u(mask.data()+16))return false;
   for(unsigned j=0;j<n;j++)if(mask[20+j]>3||(mask[20+j]&&((f.faces[j].role!=78&&f.faces[j].role!=82)||f.faces[j].lamp||f.faces[j].wheel)))return false;
   if(name=="Sprinter"&&FleetDraw::u(mask.data()+16)!=820411195u)return false;
   f.paint.assign(mask.begin()+20,mask.end());
  }
  for(auto&t:f.faces)if(t.lamp==2||t.lamp==3){unsigned k=t.lamp-2;for(auto&v:t.p)f.head[k]=f.head[k]+V{v[0],v[1],v[2]};f.headCount[k]+=3;}
  for(int i=0;i<2;i++)if(f.headCount[i])f.head[i]=f.head[i]/f.headCount[i];
  for(int k=0;k<4;k++)if(f.wh[k].rad<.07f||f.wh[k].rad>.55f||(!tw&&fabsf(f.wh[k].c.z)<f.extent.z*.38f)||fabsf(f.wh[k].c.y-f.wh[k].rad)>.06f)f.wh[k].rad=0;
  if(tw){f.wh[2]=f.wh[0];f.wh[3]=f.wh[1];f.wh[0].c.z=f.wh[1].c.z=f.wh[2].c.z=f.wh[3].c.z=0;}
  if(name=="Sprinter"&&f.paint.size()!=n)return false;f.spSourceVerified=(name=="Sprinter");return true;
 }
 void draw(Frame&f,V at,float yaw,float dist,const teef_lamps::Input&ctl,teef_lamps::State st,uint64_t tick)const{
  const float c=cosf(yaw),s=sinf(yaw);
  struct Rotation{float c,s;V pivot;};Rotation spins[4];for(int i=0;i<4;i++){float a=wh[i].rad>0?dist/wh[i].rad:0;spins[i]={cosf(a),sinf(a),wh[i].c};}
  for(const auto&t:faces){if(f.spSkipGlass&&spSourceVerified&&name=="Sprinter"&&t.pad[0]&&t.role==79)continue;if(spSourceVerified&&f.spNoCover&&(t.pad[1]&64))continue;V p[3];for(int j=0;j<3;j++){V a={t.p[j][0],t.p[j][1],t.p[j][2]};if(t.wheel>=1&&t.wheel<=4&&wh[t.wheel-1].rad>0){auto w=spins[t.wheel-1];V q=a-w.pivot;a=w.pivot+V{q.x*w.c+q.y*w.s,-q.x*w.s+q.y*w.c,q.z};}if(spSourceVerified&&f.spSourceAxes)a.z=-a.z;p[j]=at+V{a.x*c-a.z*s,a.y,a.x*s+a.z*c};}
   V n=cross(p[1]-p[0],p[2]-p[0]).normal();if(spSourceVerified&&f.spSourceAxes)n=n*-1.f;V base{float(t.r),float(t.g),float(t.b)};
   V col=base*(.65f+.35f*clamp(n.y));int tex=Frame::CAR_FIRST+int(std::clamp<int>(t.role,78,90))-78;
   if(spSourceVerified&&f.spCovers&&(t.pad[1]&64))tex=164;
   if(spSourceVerified&&f.spMarkerLamps&&(t.pad[1]&32))col={248,12,211};
   if(t.role==79)tex=Frame::VEHICLE_OPAQUE_GLASS;
   if(spSourceVerified&&name=="Sprinter"&&f.spGlass&&t.role==79&&(t.pad[0]==1||t.pad[0]==2))tex=t.pad[0]==1?Frame::SPRINTER_LAMINATED:Frame::SPRINTER_TEMPERED;
   if(spSourceVerified&&name=="Sprinter"&&f.spCabinMarker&&(t.pad[1]&128))col={251,4,192};
   if(t.lamp>=2&&t.lamp<=9){float e=teef_lamps::output(teef_lamps::Lens(t.lamp/2),t.lamp%2,ctl,st,tick);if(e>.15f){V radiance=t.lamp/2==teef_lamps::Red?V{255,25,12}:t.lamp/2==teef_lamps::Amber?V{255,150,12}:V{248,251,255};col=base*.10f+radiance*(1.5f*e);tex=Frame::CAR_LAMP;}}
   if(f.usePaintLayers&&f.texmatActive()&&!paint.empty()){
    unsigned tag=paint[size_t(&t-faces.data())];
    if(tag){tex=tag==2||f.forceMattePaint?Frame::CAR_PAINT_MATTE:tag==3?Frame::CAR_PAINT_SOLID:Frame::CAR_PAINT_GLOSS;col=base;}
   }
   auto q=[&](int j){return Point{f.camera(p[j]),t.p[j][3],t.p[j][4],col};};const float det=(t.p[1][3]-t.p[0][3])*(t.p[2][4]-t.p[0][4])-(t.p[1][4]-t.p[0][4])*(t.p[2][3]-t.p[0][3]);
   bool tyre=spSourceVerified&&name=="Sprinter"&&t.role==80&&t.wheel>=1&&t.wheel<=4&&!t.lamp&&!t.pad[0]&&!t.pad[1]&&fabsf(det)>=1e-6f&&f.spTyreActive();
   if(spSourceVerified&&f.spSourceAxes)f.tri(q(0),q(2),q(1),tex,.03f,tyre?Frame::SP_TYRE_TAG:-1);else f.tri(q(0),q(1),q(2),tex,.03f);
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
