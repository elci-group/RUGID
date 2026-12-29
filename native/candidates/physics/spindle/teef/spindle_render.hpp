#pragma once
#ifndef POLLO_PS4
#include <limits>

namespace teef_spindle_view {
struct Weather{float wet,rain,wx,wz;};
struct Pose{Weather weather{};std::vector<V> v;};
static bool u32(FILE* f,uint32_t& out){
 unsigned char b[4];if(fread(b,1,4,f)!=4)return false;
 out=uint32_t(b[0])|uint32_t(b[1])<<8|uint32_t(b[2])<<16|uint32_t(b[3])<<24;return true;
}
static bool real(FILE* f,float& x){
 uint32_t b=0;if(!u32(f,b)||(b&0x7f800000u)==0x7f800000u)return false;memcpy(&x,&b,4);return true;
}
constexpr unsigned NX=49,NY=33,Frames=360,Hz=30;
constexpr unsigned Triangles=2*(NX-1)*(NY-1);
static bool decode(FILE* f,std::vector<Pose>& poses){
 char tag[4];uint32_t nx,ny,n,hz;
 if(fread(tag,1,4,f)!=4||memcmp(tag,"SPN1",4)||!u32(f,nx)||!u32(f,ny)||!u32(f,n)||!u32(f,hz)
    ||nx!=NX||ny!=NY||n!=Frames||hz!=Hz)return false;
 poses.resize(n);
 for(auto& pose:poses){
    auto& w=pose.weather;
    if(!real(f,w.wet)||!real(f,w.rain)||!real(f,w.wx)||!real(f,w.wz)||
       w.wet<0||w.wet>1||w.rain<0||w.rain>250||fabsf(w.wx)>100||fabsf(w.wz)>100)return false;
    pose.v.resize(nx*ny);
    for(auto& v:pose.v)
       if(!real(f,v.x)||!real(f,v.y)||!real(f,v.z)||
          fabsf(v.x)>4||fabsf(v.y)>4||fabsf(v.z)>4)return false;
 }
 return fgetc(f)==EOF&&!ferror(f);
}
static V pigment(unsigned x,unsigned y){
 const float u=float(x)/(NX-1),v=float(y)/(NY-1);
 const float a=fabsf(v-.19f-.64f*u),b=fabsf(v-.81f+.64f*u);
 if(x<=1)return {228,217,177};
 if(a<.09f||b<.09f)return {238,229,201};
 if(u>.62f&&u<.81f&&v>.37f&&v<.62f)return {219,85,59};
 return {38,123,137};
}
static bool append(Frame& f,const teef_east::TerrainLayer& t,const Pose& pose,V anchor,unsigned mode,unsigned& hits){
 const auto& w=pose.weather;hits=0;
 const V origin=f.toughOrigin;
 const teef_luminar::Projection lamp{anchor+V{-1.15f,2.65f,1.55f},19.f};
 std::vector<rugid_tough::WorldVertex> vv(NX*NY);
 V sun=V{-.3f,.65f,.73f}.normal();
 for(unsigned y=0;y<NY;y++)for(unsigned x=0;x<NX;x++){
    const unsigned k=y*NX+x;
    const auto& v=pose.v;
    const V p=anchor+v[k],vx=v[y*NX+min(x+1,NX-1)]-v[y*NX+(x?x-1:0)],
            vy=v[min(y+1,NY-1)*NX+x]-v[(y?y-1:0)*NX+x];
    V n=cross(vy,vx).normal();
    const V view=(f.eye-p).normal();
    if(n.dot(view)<0)n=n*-1;
    const V base=pigment(x,y)*(1.f-.22f*w.wet);
    V col=base*(.49f+.26f*clamp(n.dot(sun)));
    if(mode==1){
       const float inc=lamp.incident(p);
       bool block=false;
       for(unsigned i=1;i<4;i++){
          const V ray=p+(lamp.source-p)*(i*.25f);
          const auto g=t.sample(ray);
          block|=!g.valid||g.h>ray.y+.05f;
       }
       teef_luminar::Light hit;hit.add(lamp,p,block,inc);hits+=hit.direct()>0;
       const float face=clamp(n.dot(hit.moment.normal()));
       const float shine=teef_luminar::StaticCache::highlight(hit,view,n,.68f-.25f*w.wet);
       col=col+base*(hit.direct()*(.12f+.58f*face))+V{243,216,181}*(shine*(.08f+.16f*w.wet));
    }
    if(mode==2)col={255,12,241}; // Independent flag-coverage label pass.
    const V local=p-origin;
    vv[k]={local.x,local.y,local.z,0,0,min(255.f,col.x),min(255.f,col.y),min(255.f,col.z),0};
 }
 auto& d=f.toughDynamic;
 for(unsigned y=0;y<NY-1;y++)for(unsigned x=0;x<NX-1;x++){
    const unsigned a=y*NX+x,b=a+1,c=a+NX,e=c+1;
    d.add(0,vv[a],vv[c],vv[b]);d.add(0,vv[b],vv[c],vv[e]);
 }
 return !d.invalid;
}

static int benchmark(Display& d,Frame& f,Game& game,const char* path,const std::string& out){
 using namespace teef_east;
 FILE* file=fopen(path,"rb");if(!file)return 190;
 std::vector<Pose> poses;const bool valid=decode(file,poses);fclose(file);
 if(!valid)return 191;
 const auto& a=Atlas::shared();const auto& t=TerrainLayer::shared();
 const auto ground=t.sample({-1595,0,1111});
 if(!a.ready||!ground.valid)return 192;
 f.resolution(2);f.surveyCam=true;f.useLuminar=true;f.requestGpuLens=false;
 if(!d.canTough(f))return 193;
 const V site{-1595,ground.h,1111},anchor=site+V{0,2.8f,0};
 RegionalRide r;r.p=site;r.facing={0,0,-1};
 float dist=1e9f;
 for(int id:a.atlasRoads){
    const auto& road=a.shapes[id];
    if(!RegionalRide::drivable(road)||!road.bounds(site,150))continue;
    const auto near=road.nearest(site);
    if(near.distance<dist){dist=near.distance;r.road=id;r.along=near.along;}
 }
 if(r.road<0)return 194;
 f.surveyEye=anchor+V{1.22f,.22f,3.16f};f.surveyTarget=anchor+V{.66f,-.46f,0};
 game.reset(0);game.time=8.f;
 auto plan=r.worldPlan(f,a);plan.buildStatic=true;
 r.draw(f,a,game,&plan);
 // Submit pole and cloth to the same packet, not a screen-space composite.
 f.toughRecording=true;f.toughBuildingStatic=false;f.toughSurfaceBias=0;
 f.pole(site,anchor+Y*.08f,.027f,{108,103,96});f.toughRecording=false;
 auto base=f.toughDynamic;
 if(!d.toughWorld.draw(f,plan,W,H))return 195;
 plan.buildStatic=false;
 glFinish();
 const size_t pixels=size_t(W)*H;
 std::vector<U> px0(pixels),px1(pixels),background(pixels),mask(pixels);
 glReadPixels(0,0,W,H,GL_RGBA,GL_UNSIGNED_BYTE,background.data());
 if(glGetError()!=GL_NO_ERROR)return 196;
 const size_t baseTris=base.count/3;
 printf("driver=%s dims=%dx%d poses=%zu flag_tris=%u base_dynamic_tris=%zu\n",glGetString(GL_RENDERER),W,H,poses.size(),Triangles,baseTris);
 printf("frame,lit,wet,rain,wind_x,wind_z,light_hits,cloth_submit_ms,whole_es2_finish_ms,geometry_upload_bytes,total_triangles,pixels_vs_no_cloth,pixels_vs_unlit,off_flag_delta\n");
 const unsigned selected[]={15,30,45,60,75,105,120,135,150,165,195,210,225,240,255,285,300,315,330,345};
 for(unsigned j=0;j<sizeof(selected)/sizeof(selected[0]);j++){
    const unsigned index=selected[j];const auto& pose=poses[index];const auto& w=pose.weather;
    unsigned hits[2]{};double clothMs[2]{},esMs[2]{};
    size_t tri[2]{},upload[2]{},present[2]{};
    uint64_t geometry[2]{};
    for(unsigned k=0;k<2;k++){
      unsigned lit=(j+k)&1;
      f.toughDynamic=base;
      const double start=now();
      if(!append(f,t,pose,anchor,lit,hits[lit]))return 197;
      const double done=now();
      // Positions independently compared across A/B, outside timing.
      uint64_t hash=14695981039346656037ull;
      const auto& verts=f.toughDynamic.pages[0];
      for(size_t i=verts.size()-Triangles*3;i<verts.size();i++)for(float q:{verts[i].x,verts[i].y,verts[i].z}){
         uint32_t bits;memcpy(&bits,&q,4);hash=(hash^bits)*1099511628211ull;
      }
      geometry[lit]=hash;
      const double drawStart=now();
      if(f.toughDynamic.count!=base.count+Triangles*3||
         !d.toughWorld.draw(f,plan,W,H))return 198;
      glFinish();
      const double finish=now();
      clothMs[lit]=(done-start)*1000;esMs[lit]=(finish-drawStart)*1000;
      tri[lit]=d.toughWorld.stats.triangles;upload[lit]=d.toughWorld.stats.geometryUpload;
      auto& buf=lit?px1:px0;
      glReadPixels(0,0,W,H,GL_RGBA,GL_UNSIGNED_BYTE,buf.data());
      if(glGetError()!=GL_NO_ERROR)return 199;
      for(size_t i=0;i<pixels;i++)present[lit]+=background[i]!=buf[i];
    }
    f.toughDynamic=base;unsigned maskHits=0;
    if(!append(f,t,pose,anchor,2,maskHits)||!d.toughWorld.draw(f,plan,W,H))return 202;
    glReadPixels(0,0,W,H,GL_RGBA,GL_UNSIGNED_BYTE,mask.data());
    if(glGetError()!=GL_NO_ERROR)return 203;
    size_t changed=0,outside=0;
    for(size_t i=0;i<pixels;i++)if(px0[i]!=px1[i]){
       changed++;outside+=mask[i]==background[i];
    }
    if(changed<1000||outside||geometry[0]!=geometry[1]||present[0]<1000||present[1]<1000||tri[0]!=tri[1]||
       !hits[1]||hits[0])return 200;
    for(unsigned k=0;k<2;k++)
       printf("%u,%u,%.5f,%.5f,%.5f,%.5f,%u,%.4f,%.4f,%zu,%zu,%zu,%zu,%zu\n",index,k,w.wet,w.rain,w.wx,w.wz,hits[k],clothMs[k],esMs[k],upload[k],tri[k],present[k],k?changed:0,outside);
    if(j==2||j==7||j==12||j==17)for(unsigned k=0;k<2;k++){
       const auto& buf=k?px1:px0;
       for(int y=0;y<H;y++)memcpy(f.image.data()+size_t(y)*W,buf.data()+size_t(H-1-y)*W,W*sizeof(U));
       auto name=out+"/"+std::to_string(index)+(k?"-on.ppm":"-off.ppm");
       if(!writePPM(f,name.c_str()))return 201;
    }
 }
 return 0;
}
}
#endif
