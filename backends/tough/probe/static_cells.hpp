#pragma once
// Included after Probe: reuses the same admitted ES2 program, white texel and device.
#include <algorithm>
#include <cstddef>
#include <limits>
#include <numeric>

struct XYZ { float x,y,z; };
inline XYZ operator-(XYZ a,XYZ b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline float dot(XYZ a,XYZ b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline XYZ cross3(XYZ a,XYZ b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline XYZ unit(XYZ a){const float v=1/sqrtf(dot(a,a));return {a.x*v,a.y*v,a.z*v};}
inline Mat plaza_view(unsigned frame,int width,int height){
   const float theta=float(frame%360)*.01745329252f;
   XYZ p{148.f*cosf(theta),54.f+15.f*sinf(theta*2.f),148.f*sinf(theta)};
   const XYZ focus{0,10,0},fw=unit(p-focus),r=unit(cross3({0,1,0},fw)),u=cross3(fw,r);
   Mat v=identity();
   v.v[0]=r.x;v.v[4]=r.y;v.v[8]=r.z;v.v[12]=-dot(r,p);
   v.v[1]=u.x;v.v[5]=u.y;v.v[9]=u.z;v.v[13]=-dot(u,p);
   v.v[2]=fw.x;v.v[6]=fw.y;v.v[10]=fw.z;v.v[14]=-dot(fw,p);
   Mat pr;
   const float aspect=float(width)/height,zn=.8f,zf=235;
   pr.v[0]=1.65f/aspect;pr.v[5]=1.65f;pr.v[10]=(zf+zn)/(zn-zf);pr.v[11]=-1;
   pr.v[14]=2*zn*zf/(zn-zf);
   return mul(pr,v);
}
inline bool outside(const Mat&p,const float lo[3],const float hi[3]){
   // Reject only when ALL eight corners are outside the SAME homogeneous
   // plane. A conservative margin keeps near-edge and fp-sensitive cells.
   unsigned mask=63;
   for(unsigned j=0;j<8;j++){
      float xyz[3];for(unsigned k=0;k<3;k++)xyz[k]=(j&(1u<<k))?hi[k]:lo[k];
      float t[4];for(int k=0;k<4;k++)t[k]=p.v[k]*xyz[0]+p.v[4+k]*xyz[1]+p.v[8+k]*xyz[2]+p.v[12+k];
      const float edge=.025f+std::fabs(t[3])*.0001f;
      unsigned m=0;
      for(int k=0;k<3;k++){
         if(t[3]+t[k]<-edge)m|=1u<<(2*k);
         if(t[3]-t[k]<-edge)m|=2u<<(2*k);
      }
      mask&=m;if(!mask)return false;
   }
   return mask!=0;
}
struct WorkCount {
 uint64_t drawn=0,cull=0,triangles=0;
 void add(const WorkCount& q){drawn+=q.drawn;cull+=q.cull;triangles+=q.triangles;}
};
struct StaticCells{
 struct Batch{Pixel col{};uint32_t vertices=0,indices=0;size_t vo=0,io=0;float lo[3]{},hi[3]{};};
 Probe&p;GLuint vbo=0,ibo=0,palette_texture=0;
 std::vector<Batch> batches;
 size_t mesh_bytes=0,vertices=0,triangles=0;bool packed=false;
 const char* error="uninitialized";
 explicit StaticCells(Probe& probe):p(probe){}
 StaticCells(const StaticCells&)=delete;
 StaticCells& operator=(const StaticCells&)=delete;
 ~StaticCells(){close();}
 void close(){
    auto&d=p.d;if(vbo){d.glDeleteBuffers(1,&vbo);vbo=0;}if(ibo){d.glDeleteBuffers(1,&ibo);ibo=0;}
    if(palette_texture){d.glDeleteTextures(1,&palette_texture);palette_texture=0;}
 }
 static uint32_t u32(const uint8_t*a){return uint32_t(a[0])|uint32_t(a[1])<<8|uint32_t(a[2])<<16|uint32_t(a[3])<<24;}
 bool load(const char* path){
   auto&d=p.d;
   std::vector<uint8_t> file,v,i;
   constexpr size_t cap=12u<<20;
   FILE* raw=std::fopen(path,"rb");
   if(!raw){error="SCENE_FILE_OPEN";return false;}
   struct FileOwner{FILE*f;~FileOwner(){std::fclose(f);}} owner{raw};
   bool ok=std::fseek(raw,0,SEEK_END)==0;const long n=ok?std::ftell(raw):-1;
   if(n<8||size_t(n)>cap||std::fseek(raw,0,SEEK_SET)!=0){error="SCENE_SIZE_LIMIT";return false;}
   file.resize(size_t(n));
   if(std::fread(file.data(),1,file.size(),raw)!=file.size()||std::fgetc(raw)!=EOF||
      std::ferror(raw)){error="SCENE_READ";return false;}
   packed=std::memcmp(file.data(),"RTS2",4)==0;
   if(!packed&&std::memcmp(file.data(),"RTS1",4)!=0){error="SCENE_VERSION";return false;}
   if(packed){
      if(file.size()<1032){error="SCENE_TRUNCATED_PALETTE";return false;}
      for(size_t j=11;j<1032;j+=4)if(file[j]!=255){error="SCENE_BLEND_UNSUPPORTED";return false;}
   }
   const auto count=u32(file.data()+4);
   if(!count||count>4096){error="SCENE_BATCH_COUNT";return false;}
   batches.reserve(count);
   size_t at=packed?1032:8;
   for(uint32_t index=0;index<count;index++){
      if(file.size()-at<12){error="SCENE_TRUNCATED_HEADER";return false;}
      const uint8_t* head=file.data()+at;at+=12;
      Batch b;std::memcpy(b.col.data(),head,4);
      b.vertices=u32(head+4);b.indices=u32(head+8);
      if((packed&&b.col!=Pixel{255,255,255,255})||b.col[3]!=255||b.vertices<3||b.vertices>65535||b.indices<3||
         b.indices>3*65535||b.indices%3){error="SCENE_INVALID_OPAQUE_BATCH";return false;}
      const size_t vb=size_t(b.vertices)*20,ib=size_t(b.indices)*2;
      if(vb+ib>file.size()-at){error="SCENE_TRUNCATED_BATCH";return false;}
      const uint8_t* verts=file.data()+at;const uint8_t* inds=verts+vb;at+=vb+ib;
      if(rt_abi_version()!=RT_ABI_V1||rt_validate_mesh(verts,uint32_t(vb),inds,uint32_t(ib))!=RT_OK){
         error="SCENE_RUST_MESH_VALIDATION";return false;
      }
      for(int k=0;k<3;k++){b.lo[k]=std::numeric_limits<float>::infinity();b.hi[k]=-b.lo[k];}
      for(size_t j=0;j<b.vertices;j++)for(size_t k=0;k<3;k++){
         const uint32_t word=u32(verts+j*20+k*4);float value;std::memcpy(&value,&word,4);
         if(std::fabs(value)>8192){error="SCENE_LOCAL_COORDINATE_LIMIT";return false;}
         b.lo[k]=std::min(b.lo[k],value);b.hi[k]=std::max(b.hi[k],value);
      }
      b.vo=v.size();b.io=i.size();v.insert(v.end(),verts,verts+vb);i.insert(i.end(),inds,inds+ib);
      vertices+=b.vertices;triangles+=b.indices/3;batches.push_back(b);
   }
   if(at!=file.size()){error="SCENE_TRAILING_BYTES";return false;}
   d.glGenBuffers(1,&vbo);d.glBindBuffer(GL_ARRAY_BUFFER,vbo);
   d.glBufferData(GL_ARRAY_BUFFER,GLsizeiptr(v.size()),v.data(),GL_STATIC_DRAW);
   d.glGenBuffers(1,&ibo);d.glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,ibo);
   d.glBufferData(GL_ELEMENT_ARRAY_BUFFER,GLsizeiptr(i.size()),i.data(),GL_STATIC_DRAW);
   if(packed){
      d.glGenTextures(1,&palette_texture);d.glActiveTexture(GL_TEXTURE0);
      d.glBindTexture(GL_TEXTURE_2D,palette_texture);
      d.glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
      d.glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
      d.glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
      d.glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
      d.glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,16,16,0,GL_RGBA,GL_UNSIGNED_BYTE,file.data()+8);
   }
   const auto gl=d.glGetError();
   if(!vbo||!ibo||(packed&&!palette_texture)||gl!=GL_NO_ERROR){error="SCENE_GPU_BUFFER_ALLOC";return false;}
   mesh_bytes=v.size()+i.size();error=nullptr;return true;
 }
 WorkCount render(unsigned frame,bool use_culling,bool marker_enabled=false){
   p.clear();
   const auto m=plaza_view(frame,p.d.width,p.d.height);
   auto count=draw(m,use_culling);
   if(marker_enabled)p.marker(frame);
   return count;
 }
 WorkCount draw(const Mat& m,bool use_culling){
   auto&d=p.d;
   d.glUniformMatrix4fv(p.mvp,1,GL_FALSE,m.v);
   d.glBindBuffer(GL_ARRAY_BUFFER,vbo);d.glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,ibo);
   d.glBindTexture(GL_TEXTURE_2D,packed?palette_texture:p.texture);
   if(packed)d.glUniform4f(p.tint,1,1,1,1);
   WorkCount count;
   for(const auto&b:batches){
      if(use_culling&&outside(m,b.lo,b.hi)){++count.cull;continue;}
      if(!packed)d.glUniform4f(p.tint,b.col[0]/255.f,b.col[1]/255.f,b.col[2]/255.f,1);
      d.glVertexAttribPointer(GLuint(p.xyz),3,GL_FLOAT,GL_FALSE,20,reinterpret_cast<const void*>(b.vo));
      d.glVertexAttribPointer(GLuint(p.uv),2,GL_FLOAT,GL_FALSE,20,reinterpret_cast<const void*>(b.vo+12));
      d.glDrawElements(GL_TRIANGLES,GLsizei(b.indices),GL_UNSIGNED_SHORT,reinterpret_cast<const void*>(b.io));
      ++count.drawn;count.triangles+=b.indices/3;
   }
   return count;
 }
 bool matched(StaticCells* baseline=nullptr){
   const auto&d=p.d;
   const size_t n=size_t(d.width)*size_t(d.height);
   std::vector<Pixel> all(n),visible(n);
   for(unsigned frame:{0u,27u,55u,91u,129u,180u,241u,300u}){
      const auto full=(baseline?baseline:this)->render(frame,false);
      d.glReadPixels(0,0,d.width,d.height,GL_RGBA,GL_UNSIGNED_BYTE,all.data());
      const auto win=render(frame,true);
      d.glReadPixels(0,0,d.width,d.height,GL_RGBA,GL_UNSIGNED_BYTE,visible.data());
      const size_t paint=std::count_if(all.begin(),all.end(),[](Pixel p){return p!=Pixel{9,14,23,255};});
      if(all!=visible||!win.drawn||win.drawn>=full.drawn||paint<n/32||d.glGetError()!=GL_NO_ERROR){
         const size_t diff=std::inner_product(all.begin(),all.end(),visible.begin(),size_t(0),std::plus<size_t>(),[](Pixel a,Pixel b){return size_t(a!=b);});
         std::fprintf(stderr,"cull_match=FAIL camera=%u drawn=%llu all=%llu painted=%zu diff=%zu\n",frame,
            (unsigned long long)win.drawn,(unsigned long long)full.drawn,paint,diff);return false;
      }
      std::printf("cull_match=EXACT baseline=%s camera=%u pixels=%zu painted=%zu draws=%llu/%llu triangles=%llu/%llu\n",
         baseline?"split":"same",frame,n,paint,(unsigned long long)win.drawn,(unsigned long long)full.drawn,
         (unsigned long long)win.triangles,(unsigned long long)full.triangles);
   }
   return true;
 }
 bool sweep(int frames,StaticCells* baseline=nullptr){
   using Clock=std::chrono::steady_clock;
   // Present each measured frame so driver back pressure is included. Timings
   // are wall times, never reported as GPU query results or PS4 cadence.
   const int warm=12;
   for(int q=0;q<warm;q++){render(unsigned(q),true);if(!p.d.eglSwapBuffers(p.d.display,p.d.surface))return false;}
   p.d.glFinish();
   // Interleaved profiles: split/all, packed/all, packed/culled. Same camera route.
   constexpr unsigned ab[]={0,2,2,0,0,2};
   constexpr unsigned abc[]={0,1,2,2,1,0,1,0,2};
   for(unsigned run=0;run<(baseline?9u:6u);run++){
      const unsigned profile=baseline?abc[run]:ab[run];
      const bool mode=profile==2;
      StaticCells& set=baseline&&profile==0?*baseline:*this;
      WorkCount total;
      const auto start=Clock::now();
      for(int f=0;f<frames;f++){
         total.add(set.render(unsigned(f),mode,true));
         if(!p.d.eglSwapBuffers(p.d.display,p.d.surface))return false;
      }
      const auto end_submit=Clock::now();p.d.glFinish();
      const auto end=Clock::now();
      if(p.d.glGetError()!=GL_NO_ERROR)return false;
      std::printf("mode=%s run=%u frames=%d draws=%llu culled=%llu triangles=%llu cpu_plus_swap_ms=%.3f wall_plus_drain_ms=%.3f\n",
          mode?"frustum":set.packed?"packed-all":"split-all",run,frames,(unsigned long long)total.drawn,(unsigned long long)total.cull,
          (unsigned long long)total.triangles,
          std::chrono::duration<double,std::milli>(end_submit-start).count(),
          std::chrono::duration<double,std::milli>(end-start).count());
   }
   return true;
 }
};
