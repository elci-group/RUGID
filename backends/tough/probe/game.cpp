#include "platform.hpp"
#include <cstdlib>
#include "fixture.hpp"
#include "../core/tough.h"
#include <array>
#include <chrono>
#include <climits>
#include <cstdlib>
#include <vector>

constexpr const char* vertex_source=R"(
attribute vec3 a_xyz; attribute vec2 a_uv;
uniform mat4 u_mvp; varying mediump vec2 uv;
void main(){ gl_Position=u_mvp*vec4(a_xyz,1.0); uv=a_uv; }
)";
constexpr const char* fragment_source=R"(
precision mediump float;
varying mediump vec2 uv; uniform sampler2D u_image; uniform vec4 u_tint;
void main(){ gl_FragColor=texture2D(u_image,uv)*u_tint; }
)";
using Pixel=std::array<uint8_t,4>;
constexpr Pixel texel(int x,int y){
 if(x==0&&y==0)return {255,255,255,255};
 const int dim=(x+y)&1?2:1;
 const Pixel palette[]={{222,66,38,255},{33,197,85,255},{42,86,225,255},{226,183,33,255}};
 const auto c=palette[(y>=4)*2+(x>=4)];
 return {uint8_t(c[0]/dim),uint8_t(c[1]/dim),uint8_t(c[2]/dim),255};
}
inline bool near(Pixel a,Pixel b,int e=2){
 for(int i=0;i<3;i++)if(std::abs(int(a[i])-int(b[i]))>e)return false;
 return true;
}
struct ShaderProvider {
 GLenum format=0;const char* paths[2]{};
};
struct Probe {
 Device& d;
 GLuint program=0,mesh=0,index=0,texture=0;
 GLint xyz=-1,uv=-1,mvp=-1,tint=-1,sampler=-1;
 size_t mesh_bytes=0,texture_bytes=0,draw_calls=0,transform_updates=0,swaps=0;
 const char* stage="resource initialization";
 explicit Probe(Device& device):d(device){}
 Probe(const Probe&)=delete;
 Probe& operator=(const Probe&)=delete;
 ~Probe(){close();}
 bool close(){
   if(mesh){d.glDeleteBuffers(1,&mesh);mesh=0;}
   if(index){d.glDeleteBuffers(1,&index);index=0;}
   if(texture){d.glDeleteTextures(1,&texture);texture=0;}
   if(program){d.glUseProgram(0);d.glDeleteProgram(program);program=0;}
   return !d.current||d.glGetError()==GL_NO_ERROR;
 }
 bool stage_shader(GLuint sh,int slot,const ShaderProvider& provider){
   if(provider.format){
     if(!d.glShaderBinary)return false;
     FILE *f=std::fopen(provider.paths[slot],"rb");if(!f)return false;
     bool ok=std::fseek(f,0,SEEK_END)==0;
     const long n=ok?std::ftell(f):-1;
     if(n<=0||n>1048576||std::fseek(f,0,SEEK_SET)!=0){std::fclose(f);return false;}
     std::vector<uint8_t> bytes(size_t(n),0);
     ok=std::fread(bytes.data(),1,bytes.size(),f)==bytes.size();
     std::fclose(f);if(!ok)return false;
     d.glShaderBinary(1,&sh,provider.format,bytes.data(),GLsizei(n));
   }else{
     if(!d.glShaderSource||!d.glCompileShader)return false;
     GLboolean compiler=GL_FALSE;d.glGetBooleanv(GL_SHADER_COMPILER,&compiler);if(!compiler)return false;
     const char*src=slot?fragment_source:vertex_source;
     d.glShaderSource(sh,1,&src,nullptr);d.glCompileShader(sh);
   }
   GLint compiled=0;d.glGetShaderiv(sh,GL_COMPILE_STATUS,&compiled);
   if(compiled!=GL_TRUE){char info[512]{};d.glGetShaderInfoLog(sh,sizeof(info),nullptr,info);std::fprintf(stderr,"shader=%s\n",info);}
   return compiled==GL_TRUE&&d.glGetError()==GL_NO_ERROR;
 }
 Failure init(const ShaderProvider& provider,bool missing_shader=false,bool allocation=false){
   stage="GLES2 shader compile or approved shader binary";
   if(missing_shader){stage="injected missing shader";return Failure::Shader;}
   GLint units=0,attribs=0,uniforms=0,extent=0;
   d.glGetIntegerv(GL_MAX_TEXTURE_IMAGE_UNITS,&units);d.glGetIntegerv(GL_MAX_VERTEX_ATTRIBS,&attribs);
   d.glGetIntegerv(GL_MAX_VERTEX_UNIFORM_VECTORS,&uniforms);d.glGetIntegerv(GL_MAX_TEXTURE_SIZE,&extent);
   std::printf("limits texture_units=%d vertex_attribs=%d vertex_uniform_vectors=%d max_texture_size=%d\n",units,attribs,uniforms,extent);
   if(units<1||attribs<2||uniforms<4||extent<8)return Failure::Shader;
   if(provider.format){
     GLint count=0;d.glGetIntegerv(GL_NUM_SHADER_BINARY_FORMATS,&count);
     if(count<=0||count>64)return Failure::Shader;
     GLint formats[64]{};d.glGetIntegerv(GL_SHADER_BINARY_FORMATS,formats);
     bool found=false;for(int i=0;i<count;i++)found|=GLenum(formats[i])==provider.format;
     if(!found)return Failure::Shader;
   }
   GLuint sh[]={d.glCreateShader(GL_VERTEX_SHADER),d.glCreateShader(GL_FRAGMENT_SHADER)};
   const bool loaded=sh[0]&&sh[1]&&stage_shader(sh[0],0,provider)&&stage_shader(sh[1],1,provider);
   if(loaded){
      program=d.glCreateProgram();
      if(program){for(auto shader:sh)d.glAttachShader(program,shader);d.glLinkProgram(program);}
   }
   for(auto shader:sh)if(shader)d.glDeleteShader(shader);
   GLint linked=0;if(program)d.glGetProgramiv(program,GL_LINK_STATUS,&linked);
   if(!linked){
      if(program){char buf[512]{};d.glGetProgramInfoLog(program,sizeof(buf),nullptr,buf);std::fprintf(stderr,"link=%s\n",buf);}
      return Failure::Shader;
   }
   stage="required XYZ, UV, MVP, sampler, tint bindings";
   xyz=d.glGetAttribLocation(program,"a_xyz");uv=d.glGetAttribLocation(program,"a_uv");
   mvp=d.glGetUniformLocation(program,"u_mvp");tint=d.glGetUniformLocation(program,"u_tint");
   sampler=d.glGetUniformLocation(program,"u_image");
   if(xyz<0||uv<0||xyz==uv||mvp<0||tint<0||sampler<0)return Failure::Shader;
   stage="immutable indexed buffer and texture allocation";
   if(rt_abi_version()!=RT_ABI_V1||
      rt_validate_mesh(reinterpret_cast<const uint8_t*>(verts),sizeof(verts),
                       reinterpret_cast<const uint8_t*>(indices),sizeof(indices))!=RT_OK)return Failure::Raster;
   d.glGenBuffers(1,&mesh);d.glBindBuffer(GL_ARRAY_BUFFER,mesh);
   d.glBufferData(GL_ARRAY_BUFFER,sizeof(verts),verts,GL_STATIC_DRAW);
   if(allocation){stage="injected allocation after owned vertex buffer";return Failure::Allocation;}
   d.glGenBuffers(1,&index);d.glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,index);
   d.glBufferData(GL_ELEMENT_ARRAY_BUFFER,sizeof(indices),indices,GL_STATIC_DRAW);
   d.glGenTextures(1,&texture);d.glActiveTexture(GL_TEXTURE0);d.glBindTexture(GL_TEXTURE_2D,texture);
   d.glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);d.glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
   d.glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);d.glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
   std::array<Pixel,64> tex{};for(int y=0;y<8;y++)for(int x=0;x<8;x++)tex[y*8+x]=texel(x,y);
   d.glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,8,8,0,GL_RGBA,GL_UNSIGNED_BYTE,tex.data());
   if(!mesh||!index||!texture||d.glGetError()!=GL_NO_ERROR)return Failure::Allocation;
   mesh_bytes=sizeof(verts)+sizeof(indices);texture_bytes=sizeof(tex);
   d.glUseProgram(program);d.glUniform1i(sampler,0);
   d.glEnableVertexAttribArray(GLuint(xyz));d.glEnableVertexAttribArray(GLuint(uv));
   d.glVertexAttribPointer(GLuint(xyz),3,GL_FLOAT,GL_FALSE,sizeof(Vertex),nullptr);
   d.glVertexAttribPointer(GLuint(uv),2,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<const void*>(offsetof(Vertex,u)));
   d.glDisable(GL_DITHER);d.glClearDepthf(1);d.glDepthFunc(GL_LESS);
   d.glFrontFace(GL_CCW);d.glCullFace(GL_BACK);
   return d.glGetError()==GL_NO_ERROR?Failure::None:Failure::Shader;
 }
 void clear(){
   d.glDisable(GL_BLEND);d.glDisable(GL_SCISSOR_TEST);d.glDisable(GL_CULL_FACE);d.glEnable(GL_DEPTH_TEST);
   d.glDepthMask(GL_TRUE);d.glClearColor(9.f/255,14.f/255,23.f/255,1);d.glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
 }
 void draw(unsigned start,GLsizei count,const Mat& m,float r=1,float g=1,float b=1,float a=1){
   d.glUniformMatrix4fv(mvp,1,GL_FALSE,m.v);++transform_updates;
   d.glUniform4f(tint,r,g,b,a);
   d.glDrawElements(GL_TRIANGLES,count,GL_UNSIGNED_SHORT,reinterpret_cast<const void*>(uintptr_t(start*sizeof(uint16_t))));
   ++draw_calls;
 }
 Pixel sample(float ndc_x,float ndc_y){
   Pixel p{};
   const int x=int((ndc_x+1)*.5f*d.width),y=int((ndc_y+1)*.5f*d.height);
   d.glReadPixels(x,y,1,1,GL_RGBA,GL_UNSIGNED_BYTE,p.data());return p;
 }
 bool calibration(){
   const auto id=identity();const auto view=perspective(float(d.width)/float(d.height));
   constexpr Pixel bg{9,14,23,255},red{255,0,0,255},green{0,255,0,255};
   auto pair=[&](bool reverse,bool enabled){
      clear();if(!enabled)d.glDisable(GL_DEPTH_TEST);
      auto a=[&]{draw(Red,3,id,1,0,0);};
      auto b=[&]{draw(Green,3,id,0,1,0);};
      if(reverse){b();a();}else{a();b();}
      return std::array<Pixel,2>{sample(-.32f,-.26f),sample(.32f,-.26f)};
   };
   stage="intersecting depth winners and disabled-depth negative control";
   const auto a=pair(false,true),b=pair(true,true),c=pair(false,false),e=pair(true,false);
   if(!near(a[0],red)||!near(a[1],green)||a!=b||c==e||!near(c[0],green)||!near(e[1],red))return false;
   stage="asymmetric RGBA texture and UV orientation";
   clear();draw(Square,6,id);
   for(int j:{-1,1})for(int i:{-1,1}){
      const auto p=sample(.32f*i,.32f*j),wanted=texel(i<0?1:6,j<0?1:6);
      if(!near(p,wanted)){
         std::fprintf(stderr,"uv landmark (%d,%d) sampled %u,%u,%u wanted %u,%u,%u\n",
                      i,j,p[0],p[1],p[2],wanted[0],wanted[1],wanted[2]);
         return false;
      }
   }
   stage="depth-only transform changes footprint";
   const float x=.48f/float(d.width)*d.height;
   clear();draw(Square,6,mul(view,translate(0,0,-1.10f)));
   if(near(sample(x,0),bg))return false;
   clear();draw(Square,6,mul(view,translate(0,0,-3.2f)));
   if(!near(sample(x,0),bg)||near(sample(0,0),bg))return false;
   stage="near-plane checkerboard survives clipping";
   clear();draw(Board,6,view);
   if(near(sample(-.58f,0),bg)||!near(sample(.2f,0),bg))return false;
   stage="blending";
   clear();d.glEnable(GL_BLEND);d.glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
   draw(Red,3,id,1,0,0,.5f);
   if(!near(sample(0,-.15f),{132,7,12,255},3))return false;
   stage="mesh withheld negative control";
   frame(0,false);
   if(!near(sample(.10f,0),bg))return false;
   frame(0,true);
   if(near(sample(.10f,0),bg))return false;
   // An orbit must change the actual scene, not just the visible frame marker.
   stage="GPU orbit changes the central picture outside marker";
   std::array<Pixel,256> f0{}, f1{};
   d.glReadPixels(d.width/2-8,d.height/2-8,16,16,GL_RGBA,GL_UNSIGNED_BYTE,f0.data());
   frame(57,true);
   d.glReadPixels(d.width/2-8,d.height/2-8,16,16,GL_RGBA,GL_UNSIGNED_BYTE,f1.data());
   return f0!=f1&&d.glGetError()==GL_NO_ERROR;
 }
 void marker(unsigned id){
   // 12 bits encode all 3600 samples, plus a fixed locator panel.
   d.glEnable(GL_SCISSOR_TEST);
   const int unit=d.width>=640?9:4;
   d.glScissor(4,4,14*unit,2*unit);d.glClearColor(0,0,0,1);d.glClear(GL_COLOR_BUFFER_BIT);
   for(unsigned j=0;j<12;j++){
     const bool bit=(id>>j)&1;
     d.glScissor(4+int(j+1)*unit,4,unit,2*unit);
     d.glClearColor(bit?1.f:.10f,bit?.92f:.19f,bit?.36f:.32f,1);d.glClear(GL_COLOR_BUFFER_BIT);
   }
   d.glDisable(GL_SCISSOR_TEST);
 }
 void frame(unsigned id,bool with_mesh){
   clear();
   const float a=float(id)*.019f;
   const auto v=perspective(float(d.width)/d.height);
   draw(Board,6,v);
   if(with_mesh){
     d.glEnable(GL_CULL_FACE);
     draw(Cube,36,mul(v,mul(translate(.34f,.10f,-4.3f),orbit(a))));
     d.glDisable(GL_CULL_FACE);
   }
   marker(id);
 }
 bool capture(const char* name){
   std::vector<Pixel> pixels(size_t(d.width)*size_t(d.height));
   d.glReadPixels(0,0,d.width,d.height,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
   if(d.glGetError()!=GL_NO_ERROR)return false;
   FILE*f=std::fopen(name,"wb");if(!f)return false;
   bool ok=std::fprintf(f,"P6\n%d %d\n255\n",d.width,d.height)>0;
   for(int y=d.height-1;y>=0&&ok;--y)for(int x=0;x<d.width&&ok;++x)
      ok=std::fwrite(pixels[size_t(y)*d.width+x].data(),1,3,f)==3;
   return std::fclose(f)==0&&ok;
 }
};

#include "static_cells.hpp"
#include "resident_actors.hpp"

struct Args {
#ifdef POLLO_PS4
 int w=1920,h=1080,frames=3600,cycles=20;
#else
 int w=192,h=144,frames=3600,cycles=20;
#endif
 const char* capture=nullptr;
 const char* scene=nullptr;
 const char* compare=nullptr;
 bool actors=false;
 int actor_focus=0;
 ShaderProvider shaders{};
};
bool number(const char* s,long min,long max,int&value){
 char* end=nullptr;long n=std::strtol(s,&end,10);
 if(end==s||*end||n<min||n>max)return false;
 value=int(n);return true;
}
bool parse(int argc,char**argv,Args&args){
 for(int i=1;i<argc;i++){
   const char* k=argv[i];
   if(!std::strcmp(k,"--frames")&&i+1<argc){if(!number(argv[++i],1,3600,args.frames))return false;}
   else if(!std::strcmp(k,"--cycles")&&i+1<argc){if(!number(argv[++i],1,20,args.cycles))return false;}
   else if(!std::strcmp(k,"--size")&&i+2<argc){if(!number(argv[++i],96,1920,args.w)||!number(argv[++i],96,1080,args.h))return false;}
   else if(!std::strcmp(k,"--capture")&&i+1<argc)args.capture=argv[++i];
   else if(!std::strcmp(k,"--scene")&&i+1<argc)args.scene=argv[++i];
   else if(!std::strcmp(k,"--compare-scene")&&i+1<argc)args.compare=argv[++i];
   else if(!std::strcmp(k,"--actors"))args.actors=true;
   else if(!std::strcmp(k,"--actor-focus")&&i+1<argc){if(!number(argv[++i],0,2,args.actor_focus))return false;}
   else if(!std::strcmp(k,"--approved-shader-binaries")&&i+3<argc){
      char* end=nullptr;auto f=std::strtoul(argv[++i],&end,0);
      if(!end||*end||!f||f>UINT32_MAX)return false;
      args.shaders.format=GLenum(f);args.shaders.paths[0]=argv[++i];args.shaders.paths[1]=argv[++i];
   }else return false;
 }
 return true;
}
int fail(Device& d,Failure f,const char* stage){
   std::fprintf(stderr,"status=%s stage=%s egl=0x%x\n",result(f),stage,
                d.eglGetError?unsigned(d.eglGetError()):0u);
   return 1;
}
bool fault_tests(const Args& a){
 for(int fault=0;fault<4;fault++){
   Device d;
   auto f=d.open(a.w,a.h,fault==0,fault==1);
   if(fault<2){
      if(f!=(fault==0?Failure::Symbol:Failure::Surface)||!d.close())return false;
   }else{
      if(f!=Failure::None)return false;
      Probe p(d);f=p.init(a.shaders,fault==2,fault==3);
      if(f!=(fault==2?Failure::Shader:Failure::Allocation)||!p.close()||p.mesh||p.index||p.program||p.texture||!d.close())return false;
   }
 }
 return true;
}
int main(int argc,char** argv){
 Args a;
 if(!parse(argc,argv,a)||((a.compare||a.actors)&&!a.scene)||(a.actors&&a.compare)){
    std::fputs("usage: tough-probe [--size W H] [--frames N] [--cycles N] [--capture out.ppm] [--scene plaza.rts [--compare-scene baseline.rts | --actors [--actor-focus 0..2]]] [--approved-shader-binaries FORMAT VERT FRAG]\n",stderr);
    return 2;
 }
 using Clock=std::chrono::steady_clock;
 for(int i=0;i<a.cycles;i++){
   Device d;auto f=d.open(a.w,a.h);
   if(f!=Failure::None)return fail(d,f,d.stage);
   Probe p(d);f=p.init(a.shaders);
   if(f!=Failure::None)return fail(d,f,p.stage);
   if(!p.calibration())return fail(d,Failure::Raster,p.stage);
   if(i==0){
      std::printf("renderer=%s gl=%s surface=%dx%d rgba=%d/%d/%d/%d depth=%d shader_path=%s\n",
         reinterpret_cast<const char*>(d.glGetString(GL_RENDERER)),reinterpret_cast<const char*>(d.glGetString(GL_VERSION)),
         d.width,d.height,d.rgba[0],d.rgba[1],d.rgba[2],d.rgba[3],d.depth,a.shaders.format?"approved_binary":"runtime_glsl");
      // Active ES2 context limits; extension names alone do not qualify a feature.
      auto advertised=[&](const char* needle){
         const char* s=reinterpret_cast<const char*>(d.glGetString(GL_EXTENSIONS));
         const size_t len=std::strlen(needle);
         if(!s)return false;
         for(const char* at=s;(at=std::strstr(at,needle))!=nullptr;at+=len)
            if((at==s||at[-1]==' ')&&(at[len]==0||at[len]==' '))return true;
         return false;
      };
      GLint vp[2]{},vertex_tex=0,vary=0,binaries=0,samples=0,stencil=0;
      GLboolean compiler=GL_FALSE;
      d.glGetIntegerv(GL_MAX_VIEWPORT_DIMS,vp);d.glGetIntegerv(GL_MAX_VERTEX_TEXTURE_IMAGE_UNITS,&vertex_tex);
      d.glGetIntegerv(GL_MAX_VARYING_VECTORS,&vary);d.glGetIntegerv(GL_NUM_SHADER_BINARY_FORMATS,&binaries);
      d.glGetIntegerv(GL_SAMPLES,&samples);d.glGetIntegerv(GL_STENCIL_BITS,&stencil);
      d.glGetBooleanv(GL_SHADER_COMPILER,&compiler);
      std::printf("es2_caps shader_compiler=%d shader_binary_formats=%d viewport=%dx%d vertex_texture_units=%d varying_vec4=%d samples=%d stencil=%d\n",
                  int(compiler),binaries,vp[0],vp[1],vertex_tex,vary,samples,stencil);
      std::printf("advertised_not_qualified uint_indices=%d timer_query=%d owned_depth24=%d instanced_arrays=%d npot=%d\n",
          int(advertised("GL_OES_element_index_uint")),int(advertised("GL_EXT_disjoint_timer_query")),
          int(advertised("GL_OES_depth24")),int(advertised("GL_EXT_instanced_arrays")||advertised("GL_ANGLE_instanced_arrays")),
          int(advertised("GL_OES_texture_npot")));
      if(d.glGetError()!=GL_NO_ERROR)return fail(d,Failure::Platform,"ES2 capability queries");
      if(a.scene){
         StaticCells scene(p),baseline(p);
         try{
            if(!scene.load(a.scene)){std::fprintf(stderr,"status=STATIC_SCENE_REJECTED reason=%s\n",scene.error);return 1;}
            std::printf("static_batches=%zu static_vertices=%zu static_triangles=%zu one_time_mesh_upload_bytes=%zu per_frame_mesh_upload_bytes=0 per_frame_colour_upload_bytes=0\n",
               scene.batches.size(),scene.vertices,scene.triangles,scene.mesh_bytes);
            if(a.compare&&(!baseline.load(a.compare)||baseline.packed||!scene.packed||
                baseline.triangles!=scene.triangles||baseline.vertices!=scene.vertices)){
               std::fprintf(stderr,"status=STATIC_BASELINE_REJECTED reason=%s\n",baseline.error?baseline.error:"scene mismatch");return 1;
            }
            if(a.actors){
               ResidentActors actors(p);
               if(!scene.packed)return fail(d,Failure::Raster,"actor workload requires RTS2");
               if(!actors.init())return fail(d,Failure::Allocation,"resident actor meshes");
               if(!actors.check(scene)||!actors.sweep(scene,a.frames,a.capture,unsigned(a.actor_focus)))return fail(d,Failure::Raster,"actor workload comparison");
               actors.close();scene.close();
               if(d.glGetError()!=GL_NO_ERROR||!p.close()||!d.close())return 1;
               std::puts("status=ACTOR_REHEARSAL_PASSED independent_presentation=NOT_VERIFIED gate_G1=OPEN");
               return 0;
            }
            if(!scene.matched()||(a.compare&&!scene.matched(&baseline))||
                !scene.sweep(a.frames,a.compare?&baseline:nullptr))return fail(d,Failure::Raster,"static chunk comparison");
            if(a.capture){scene.render(27,true,true);if(!p.capture(a.capture))return fail(d,Failure::Raster,"static diagnostic still");}
         }catch(const std::bad_alloc&){return fail(d,Failure::Allocation,"static scene staging");}
         baseline.close();scene.close();
         if(d.glGetError()!=GL_NO_ERROR||!p.close()||!d.close())return 1;
         std::puts("status=STATIC_REHEARSAL_PASSED independent_presentation=NOT_VERIFIED gate_G1=OPEN");
         return 0;
      }
      const auto before=p.draw_calls;const auto start=Clock::now();
      for(int j=0;j<a.frames;j++){
        p.frame(unsigned(j),true);
        if(!d.eglSwapBuffers(d.display,d.surface))return fail(d,Failure::Present,"buffer swap");
        ++p.swaps;
      }
      d.glFinish();
      if(d.glGetError()!=GL_NO_ERROR)return fail(d,Failure::Raster,"frame loop GL error");
      const auto elapsed=std::chrono::duration<double>(Clock::now()-start).count();
      std::printf("swaps_accepted=%zu indexed_draws=%zu static_upload_bytes=%zu per_frame_mesh_bytes=0 per_frame_colour_upload_bytes=0 wall_seconds=%.3f\n",
                  p.swaps,p.draw_calls-before,p.mesh_bytes+p.texture_bytes,elapsed);
      if(a.capture){p.frame(41,true);if(!p.capture(a.capture))return fail(d,Failure::Raster,"diagnostic still");}
   }else{p.frame(0,true);if(!d.eglSwapBuffers(d.display,d.surface))return fail(d,Failure::Present,"re-create swap");}
   if(!p.close()||p.mesh||p.index||p.texture||p.program||!d.close())return fail(d,Failure::Cleanup,"resource teardown");
 }
 if(!fault_tests(a)){std::fprintf(stderr,"status=%s stage=injected_faults\n",result(Failure::Cleanup));return 1;}
#ifdef POLLO_PS4
 constexpr const char* platform="PS4";
#else
 constexpr const char* platform="HOST";
#endif
 std::printf("status=PROBE_PASSED platform=%s lifecycle_cycles=%d injected_faults=4 independent_presentation=NOT_VERIFIED gate_G1=OPEN\n",
             platform,a.cycles);
 return 0;
}
