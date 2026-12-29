#pragma once
#include <fstream>
struct CarVertex2{float p[3],uv[2];int16_t n[3];uint16_t ao;};
struct CarTri2{uint8_t role,r,g,b,group,flag,rough,metal;CarVertex2 v[3];};
static_assert(sizeof(CarVertex2)==28&&sizeof(CarTri2)==92);
struct CarModel {
 std::vector<CarTri2> f;size_t submitted=0;bool neutral=false; bool lampsOn=false,brakeOn=false; std::array<float,5> closures{};
 bool load(const char* p){
  std::ifstream in(p,std::ios::binary|std::ios::ate);if(!in)return false;auto total=in.tellg();if(total<20||total>8*1024*1024)return false;in.seekg(0);
  uint8_t h[20]{};if(!in.read((char*)h,20)||memcmp(h,"HATCHZ2\0",8))return false;
  uint32_t n=0,size=0,crc=0;memcpy(&n,h+8,4);memcpy(&size,h+12,4);memcpy(&crc,h+16,4);
  if(n<10000||n>150000||size!=n*sizeof(CarTri2))return false;std::vector<uint8_t>b(size_t(total)-20);if(!in.read((char*)b.data(),b.size()))return false;f.resize(n);
  uLongf dst=size;uLong used=b.size();if(uncompress2((uint8_t*)f.data(),&dst,b.data(),&used)!=Z_OK||dst!=size||used!=b.size()||crc32(0,(uint8_t*)f.data(),dst)!=crc)return false;
  std::array<unsigned,14> counts{};
  for(auto&t:f){if(t.role<73||t.role>85||t.group>13||t.flag>19||!texmat::Bank::shared().tile(t.role))return false;counts[t.group]++;if((t.flag&3)==1&&(t.role!=74||(t.rough!=31&&t.rough!=38)))return false;
    for(auto&v:t.v){for(float a:v.p)if(!std::isfinite(a))return false;for(float a:v.uv)if(!std::isfinite(a))return false;double L=sqrt(double(v.n[0])*v.n[0]+double(v.n[1])*v.n[1]+double(v.n[2])*v.n[2])/32767.;if(fabs(L-1)>.002)return false;}
  }
  for(unsigned i:{0,1,2,3,4,11,12})if(!counts[i])return false;for(unsigned i:{5,6,7,8,9,10,13})if(counts[i])return false;return true;
 }
 static V rotate(V a,float pitch,float roll){float c=cosf(pitch),s=sinf(pitch);a={a.x*c-a.y*s,a.x*s+a.y*c,a.z};c=cosf(roll);s=sinf(roll);return {a.x,a.y*c+a.z*s,-a.y*s+a.z*c};}
 static V spinSteer(V a,float spin,float steer){float c=cosf(spin),s=sinf(spin);a={a.x*c+a.y*s,-a.x*s+a.y*c,a.z};c=cosf(steer);s=sinf(steer);return {a.x*c-a.z*s,a.y,a.x*s+a.z*c};}
 static V axes(const race::Vehicle&v,V a){V f=v.heading(),l=f.side();return f*a.x+Y*a.y+l*a.z;}
 // Source GLTF pivots mapped to native X forward (+.045 origin correction), Y up, Z lateral.
 static V pivot(unsigned group){switch(group){case 9:return {.850f-float(race::MiniManualSpec::wheelbase*.04),.86817974f,0};case 10:return {-1.410f-float(race::MiniManualSpec::wheelbase*.04),1.39149463f,0};case 11:return {.737759173f-float(race::MiniManualSpec::wheelbase*.04),.719030738f,.845211565f};case 12:return {.737759173f-float(race::MiniManualSpec::wheelbase*.04),.719030797f,-.845211565f};case 13:return {.010f-float(race::MiniManualSpec::wheelbase*.04),.840f,.370f};default:return {};}}
 static V axis(unsigned group){if(group==9||group==10)return {0,0,1};if(group==11||group==12)return Y;return V{-.9396926f,.3420201f,0}.normal();}
 static V rodrigues(V p,V n,float a){float c=cosf(a),s=sinf(a);return p*c+cross(n,p)*s+n*(n.dot(p)*(1-c));}
 float angle(const race::Vehicle&v,unsigned group)const{
   if(group==9)return std::clamp(closures[0],0.f,.87f);
   if(group==10)return -std::clamp(closures[1],0.f,1.05f);
   // Y-axis cross product in native basis gives +Z for rearwards vector at positive angle.
   if(group==11)return std::clamp(closures[2],0.f,1.12f);
   if(group==12)return -std::clamp(closures[3],0.f,1.12f);
   return std::clamp(float(v.steer*14.)+closures[4],-5.f,5.f);
 }
 V point(const race::Vehicle&v,const CarTri2&t,const CarVertex2&p)const{
   V a{p.p[0]-float(race::MiniManualSpec::wheelbase*.04),p.p[1],p.p[2]};
   if(t.group>=1&&t.group<=8){int i=(t.group-1)%4;float ox=i<2?float(v.cfg.front):-float(v.cfg.rear),oz=(i%2?-1.f:1.f)*float(v.axleTrack(i)*.5);V local=a-V{ox,float(v.wheelRadius()),oz};
      local=spinSteer(local,t.group<=4?float(v.spin[i]):0.f,float(v.steerW[i]));
      return v.hub(i)+Y*float(v.Y0+v.state.q[3+i]+v.wheelRadius())+axes(v,local);
   }
   if(t.group>=9){V h=pivot(t.group);a=h+rodrigues(a-h,axis(t.group),angle(v,t.group));}
   a.y-=float(v.cfg.height);a=rotate(a,float(v.state.q[1]),float(v.state.q[2]));a.y+=float(v.cfg.height);
   return v.pos()+Y*float(v.Y0+v.state.q[0])+axes(v,a);
 }
 V normal(const race::Vehicle&v,const CarTri2&t,const CarVertex2&p)const{
   V a{p.n[0]/32767.f,p.n[1]/32767.f,p.n[2]/32767.f};
   if(t.group>=1&&t.group<=8){int i=(t.group-1)%4;a=spinSteer(a,t.group<=4?float(v.spin[i]):0.f,float(v.steerW[i]));}
   else{if(t.group>=9)a=rodrigues(a,axis(t.group),angle(v,t.group));a=rotate(a,float(v.state.q[1]),float(v.state.q[2]));}
   return axes(v,a).normal();
 }
 static float gamma(float linear){linear=clamp(linear);return 255.f*(linear<.0031308f?12.92f*linear:1.055f*powf(linear,1.f/2.4f)-.055f);}
 V shade(const Frame&frame,const CarTri2&t,const CarVertex2&p,V at,V n)const{
    V view=(frame.eye-at).normal();if(n.dot(view)<0)n=n*-1;
    float c=clamp(n.dot(view)),rough=t.rough/255.f,metal=t.metal/255.f;
    V base{t.r/255.f,t.g/255.f,t.b/255.f};if(neutral&&t.role==73){base={.105f,.125f,.15f};metal=.32f;rough=.28f;}
    const V key=V{.52f,.78f,.34f}.normal(),fill=V{-.84f,.45f,-.25f}.normal();
    const float diffuse=.50f+.49f*clamp(n.dot(key))+.19f*clamp(n.dot(fill));
    float ao=p.ao/65535.f;
    V ray=n*(2*c)-view;V env=frame.hatchEnvironment(ray)/255.f;
    float fres=powf(1.f-c,5.f);
    V F0=lerp(V{.04f,.04f,.04f},base,metal), F=F0+(V{1,1,1}-F0)*fres;
    V spec=mul(F,env)*(.5f+.5f*(1.f-rough));
    if(t.role==73){ // clearcoat uses broad source/environment, not painted highlight.
      float strip=powf(clamp(ray.dot(key)),18.f)+.38f*powf(clamp(ray.dot(fill)),12.f)+1.4f*powf(clamp(ray.dot(V{-.48f,.83f,-.28f}.normal())),28.f);
      spec=spec+V{.85f,.91f,1.0f}*(.08f+.17f*strip)*(.25f+.75f*fres)+V{.7f,.75f,.82f}*(.14f*strip);
    }
    if((t.flag&3)==3)spec=env*.79f;
    if(t.flag>>2){
      // Source texture holds base colour, not the specular lobe. Transport three
      // independent scalar optical terms through existing perspective interpolants.
      // Frame samples actual atlas and applies linear-light diffuse and neutral/tinted spec.
      float dl=diffuse*(.35f+.65f*ao);
      float envL=.2126f*env.x+.7152f*env.y+.0722f*env.z;
      float gl=(.04f+.96f*fres)*envL*(.5f+.5f*(1.f-rough));
      if(t.role==73){
        float strip=powf(clamp(ray.dot(key)),18.f)+.38f*powf(clamp(ray.dot(fill)),12.f)+1.4f*powf(clamp(ray.dot(V{-.48f,.83f,-.28f}.normal())),28.f);
        gl+=(.08f+.17f*strip)*(.25f+.75f*fres)+.14f*strip;
      }
      if((t.flag&3)==2)dl+=t.role==81?(lampsOn?.70f:.05f):(brakeOn?.76f:lampsOn?.22f:.04f);
      return {255.f*dl,255.f*gl,255.f*metal};
    }
    V col=base*(diffuse*(1.f-metal)*(.35f+.65f*ao))+spec;
    if((t.flag&3)==2){float e=t.role==81?(lampsOn?.70f:.05f):(brakeOn?.76f:lampsOn?.22f:.04f);col=col+base*e;}
    return {gamma(col.x),gamma(col.y),gamma(col.z)};
 }
 void groundShadow(Frame&frame,const race::Vehicle&v)const{
  if(!frame.useLuminar)return;
  frame.hatchShadowMask.assign(frame.image.size(),0);
  V key=V{.52f,.78f,.34f}.normal();
  for(auto&t:f)if((t.flag&3)!=1){Point a[3];for(int i=0;i<3;i++){V p=point(v,t,t.v[i]);p=p-key*((p.y-.008f)/key.y);p.y=.008f;a[i]={frame.camera(p),0,0,{1,1,1}};}frame.tri(a[0],a[1],a[2],Frame::HATCH_SHADOW);}
 }
 void draw(Frame&frame,const race::Vehicle&v){size_t before=frame.tris.size();for(auto&t:f){
    Point p[3];for(int i=0;i<3;i++){V at=point(v,t,t.v[i]),n=normal(v,t,t.v[i]);V lit=(t.flag&3)==1?V{float(t.r),float(t.g),float(t.b)}:shade(frame,t,t.v[i],at,n);p[i]={frame.camera(at),t.v[i].uv[0],t.v[i].uv[1],lit};}
    // Pinned MINI cook: M_GlassLight_Ext rough=.12=>31; window rough=.15=>38.
    // Both are still physical role 74. Preserve glass lamp's transparent optical pass.
    int optical=(t.flag&3)==1?(t.rough==31?Frame::HATCH_LAMP_GLASS:Frame::HATCH_GLASS):Frame::DIESEL_FIRST+t.role-66;
    if((t.flag&3)==1&&t.rough==38&&frame.vehicleGlassEnabled){V a{t.v[0].p[0],t.v[0].p[1],t.v[0].p[2]},b{t.v[1].p[0],t.v[1].p[1],t.v[1].p[2]},c{t.v[2].p[0],t.v[2].p[1],t.v[2].p[2]};V centroid=(a+b+c)*(1.f/3),n0=cross(b-a,c-a).normal();optical=Frame::vehicleGlassTex(vehicle_texmat::classify(centroid.x,n0.x,1.95,false,false));}
    frame.tri(p[0],p[1],p[2],optical,t.flag>>2?-float(t.flag>>2):.03f);
 }submitted=frame.tris.size()-before;}
};
