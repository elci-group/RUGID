#pragma once
#include "cooked_npc.hpp"

struct ResidentActors {
 static constexpr size_t route_count=sizeof(cooked_npc::kinds)/sizeof(unsigned);
 static constexpr unsigned recording_frames=sizeof(cooked_npc::poses)/sizeof(*cooked_npc::poses);
 static_assert(route_count>0&&route_count<=24&&recording_frames<=360);
 struct Mesh{GLuint vb=0,ib=0;GLsizei count=0;float radius=0,ymin=0,ymax=0;};
 Probe& p;
 Mesh meshes[3]{};
 GLuint palette=0;
 size_t uploaded=0;
 explicit ResidentActors(Probe& probe):p(probe){}
 ResidentActors(const ResidentActors&)=delete;
 ResidentActors& operator=(const ResidentActors&)=delete;
 ~ResidentActors(){close();}
 void close(){
   auto&d=p.d;
   for(auto&m:meshes){
      if(m.vb)d.glDeleteBuffers(1,&m.vb);
      if(m.ib)d.glDeleteBuffers(1,&m.ib);
      m={};
   }
   if(palette){d.glDeleteTextures(1,&palette);palette=0;}
 }
 template<size_t V,size_t N> bool upload(unsigned kind,const Vertex(&v)[V],const uint16_t(&i)[N]){
   static_assert(V<=65535&&N<=3*65535);
   if(rt_validate_mesh(reinterpret_cast<const uint8_t*>(v),sizeof(v),
      reinterpret_cast<const uint8_t*>(i),sizeof(i))!=RT_OK)return false;
   auto& d=p.d;auto& m=meshes[kind];
   for(const auto& q:v){
      m.radius=std::max(m.radius,sqrtf(q.x*q.x+q.z*q.z));
      m.ymin=std::min(m.ymin,q.y);m.ymax=std::max(m.ymax,q.y);
   }
   d.glGenBuffers(1,&m.vb);d.glBindBuffer(GL_ARRAY_BUFFER,m.vb);
   d.glBufferData(GL_ARRAY_BUFFER,sizeof(v),v,GL_STATIC_DRAW);
   d.glGenBuffers(1,&m.ib);d.glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,m.ib);
   d.glBufferData(GL_ELEMENT_ARRAY_BUFFER,sizeof(i),i,GL_STATIC_DRAW);
   m.count=GLsizei(N);uploaded+=sizeof(v)+sizeof(i);
   return m.vb&&m.ib&&d.glGetError()==GL_NO_ERROR;
 }
 bool init(){
   using namespace cooked_npc;
   for(unsigned k:kinds)if(k>=3)return false;
   for(const auto& frame:poses)for(const auto& q:frame){
      const float len=q.dx*q.dx+q.dz*q.dz;
      if(!std::isfinite(q.x)||!std::isfinite(q.y)||!std::isfinite(q.z)||
         std::fabs(q.x)>192.f||std::fabs(q.z)>192.f||!(len>.99f&&len<1.01f))return false;
   }
   if(!upload(0,mesh0,index0)||!upload(1,mesh1,index1)||!upload(2,mesh2,index2))return false;
   auto&d=p.d;
   d.glGenTextures(1,&palette);d.glBindTexture(GL_TEXTURE_2D,palette);
   d.glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
   d.glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
   d.glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
   d.glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
   d.glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,8,8,0,GL_RGBA,GL_UNSIGNED_BYTE,cooked_npc::palette);
   uploaded+=sizeof(cooked_npc::palette);
   return palette&&d.glGetError()==GL_NO_ERROR;
 }
 static size_t by_kind(unsigned kind){
   for(size_t i=0;i<route_count;i++)if(cooked_npc::kinds[i]==kind)return i;
   return route_count;
 }
 Mat camera(unsigned frame,size_t focus=0)const{
   const auto& q=cooked_npc::poses[frame%recording_frames][focus];
   const XYZ at{q.x,q.y+.81f,q.z};
   // Deterministic, fixed-axis external camera, not a gameplay camera.
   XYZ eye{at.x+7.3f,at.y+3.3f,at.z+5.2f};
   const XYZ fw=unit(eye-at),r=unit(cross3({0,1,0},fw)),u=cross3(fw,r);
   Mat v=identity();
   v.v[0]=r.x;v.v[4]=r.y;v.v[8]=r.z;v.v[12]=-dot(r,eye);
   v.v[1]=u.x;v.v[5]=u.y;v.v[9]=u.z;v.v[13]=-dot(u,eye);
   v.v[2]=fw.x;v.v[6]=fw.y;v.v[10]=fw.z;v.v[14]=-dot(fw,eye);
   Mat pr;
   const float aspect=float(p.d.width)/p.d.height,zn=.45f,zf=130.f;
   pr.v[0]=1.65f/aspect;pr.v[5]=1.65f;pr.v[10]=(zf+zn)/(zn-zf);pr.v[11]=-1;
   pr.v[14]=2*zn*zf/(zn-zf);
   return mul(pr,v);
 }
 WorkCount draw(const Mat& camera,unsigned frame,bool cull=true,float elevation=0)const{
   auto&d=p.d;WorkCount count;
   d.glBindTexture(GL_TEXTURE_2D,palette);d.glUniform4f(p.tint,1,1,1,1);
   const auto& poses=cooked_npc::poses[frame%recording_frames];
   for(size_t k=0;k<route_count;k++){
      const auto& q=poses[k];const float y=q.y+elevation;
      const auto& mesh=meshes[cooked_npc::kinds[k]];
      // A radius computed from all vertices encloses every yaw. The
      // admitted direction length may grow up to sqrt(1.01).
      const float r=mesh.radius*1.006f+.025f;
      const float lo[]={q.x-r,y+mesh.ymin-.025f,q.z-r},hi[]={q.x+r,y+mesh.ymax+.025f,q.z+r};
      if(cull&&outside(camera,lo,hi)){++count.cull;continue;}
      Mat m=translate(q.x,y,q.z);
      m.v[0]=q.dx;m.v[2]=q.dz;m.v[8]=-q.dz;m.v[10]=q.dx;
      const auto mvp=mul(camera,m);
      d.glUniformMatrix4fv(p.mvp,1,GL_FALSE,mvp.v);
      d.glBindBuffer(GL_ARRAY_BUFFER,mesh.vb);d.glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,mesh.ib);
      d.glVertexAttribPointer(GLuint(p.xyz),3,GL_FLOAT,GL_FALSE,20,nullptr);
      d.glVertexAttribPointer(GLuint(p.uv),2,GL_FLOAT,GL_FALSE,20,reinterpret_cast<const void*>(uintptr_t(12)));
      d.glDrawElements(GL_TRIANGLES,mesh.count,GL_UNSIGNED_SHORT,nullptr);
      ++count.drawn;count.triangles+=mesh.count/3;
   }
   return count;
 }
 bool check(StaticCells& world){
   auto& d=p.d;
   const size_t n=size_t(d.width)*d.height;
   std::vector<Pixel> on(n),off(n),alt(n);
   auto pixels=[&](std::vector<Pixel>& out){d.glReadPixels(0,0,d.width,d.height,GL_RGBA,GL_UNSIGNED_BYTE,out.data());};
   auto different=[](const auto& a,const auto& b){
      return std::inner_product(a.begin(),a.end(),b.begin(),size_t(0),std::plus<size_t>(),[](Pixel x,Pixel y){return size_t(x!=y);});};
   for(unsigned type=0;type<3;type++){
     const auto focus=by_kind(type);
     if(focus==route_count)return false;
     for(unsigned step:{0u,25u,70u,115u}){
      const auto v=camera(step,focus);
      p.clear();world.draw(v,true);pixels(off);
      p.clear();world.draw(v,true);const auto a=draw(v,step);pixels(on);
      p.clear();draw(v,step,false);world.draw(v,true);pixels(alt);
      const auto painted=different(on,off), mismatch=different(on,alt);
      const bool occluded_fixture=type==2&&step==115;
      if(!a.drawn||(!occluded_fixture&&painted<12)||mismatch||d.glGetError()!=GL_NO_ERROR){
         std::fprintf(stderr,"actor_frame_fail=%u painted=%zu reorder_diff=%zu draws=%llu\n",step,painted,mismatch,
            (unsigned long long)a.drawn);return false;
      }
      std::printf("actor_type=%u actor_frame=%u changed_pixels=%zu depth_reorder_diff=%zu drawn=%llu culled=%llu\n",type,step,painted,mismatch,
                     (unsigned long long)a.drawn,(unsigned long long)a.cull);
      if(occluded_fixture){
         // This camera sees no traffic through the static world, yet the
         // same actors project visibly when that depth layer is withheld.
         p.clear();draw(v,step);pixels(alt);
         const auto visible=std::count_if(alt.begin(),alt.end(),[](Pixel x){return x!=Pixel{9,14,23,255};});
         if(painted!=0||visible<100)return false;
         std::printf("actor_occlusion_fixture=PASS without_world_pixels=%zu with_world_pixels=%zu\n",size_t(visible),painted);
         continue;
      }
      p.clear();world.draw(v,true);draw(v,step+7);pixels(alt);
      if(different(on,alt)<12)return false; // Same camera, different actor poses.
     }
   }
   return d.glGetError()==GL_NO_ERROR;
 }
 bool sweep(StaticCells& world,int frames,const char* capture,unsigned type){
   using Clock=std::chrono::steady_clock;
   WorkCount actors,world_count;
   auto& d=p.d;
   const auto focus=by_kind(type);if(focus==route_count)return false;
   const auto start=Clock::now();
   for(int i=0;i<frames;i++){
      const auto frame=unsigned(i)%recording_frames;
      const auto v=camera(frame,focus);
      p.clear();world_count.add(world.draw(v,true));actors.add(draw(v,frame));p.marker(frame);
      if(!d.eglSwapBuffers(d.display,d.surface))return false;
   }
   d.glFinish();
   const double ms=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
   std::printf("recorded_actors=%zu pose_samples_per_actor=%u one_time_actor_geometry_and_palette_bytes=%zu pose_table_cpu_bytes=%zu frames=%d actor_draws=%llu actor_triangles=%llu actor_culls=%llu world_draws=%llu per_frame_geometry_upload_bytes=0 per_frame_texture_upload_bytes=0 actor_transform_uniform_bytes_total=%llu wall_plus_drain_ms=%.3f\n",
     route_count,recording_frames,uploaded,sizeof(cooked_npc::poses),frames,(unsigned long long)actors.drawn,
     (unsigned long long)actors.triangles,(unsigned long long)actors.cull,(unsigned long long)world_count.drawn,
     (unsigned long long)actors.drawn*64,ms);
   if(capture){
      const auto v=camera(25,focus);
      p.clear();world.draw(v,true);draw(v,25);
      if(!p.capture(capture))return false;
   }
   return d.glGetError()==GL_NO_ERROR;
 }
};
