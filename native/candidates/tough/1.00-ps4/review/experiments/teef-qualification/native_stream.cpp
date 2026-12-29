#ifndef TOUGH_EMBED_STREAM
// Reusable Tough Device qualification player, never a retail renderer.
// Actual original-camera triangles, exact offline u16 index packets.
#include "platform.hpp"
#endif
#include <vector>
#include <array>
#include <chrono>
#include <cmath>
#include <memory>
#include <cstdlib>
#include <cinttypes>
#include <algorithm>
using Vertex=std::array<float,6>;
using Pixel=std::array<uint8_t,4>;
static_assert(sizeof(Vertex)==24);
using Clock=std::chrono::steady_clock;
static double ms(Clock::time_point t){return std::chrono::duration<double,std::milli>(Clock::now()-t).count();}
struct Batch{std::vector<Vertex> v;std::vector<uint16_t> i;};
struct Native{
 Device&d;GLuint program=0,vbo=0,ibo=0;GLint pos=-1,col=-1,mvp=-1;
 explicit Native(Device&dev):d(dev){}
 ~Native(){if(program)d.glDeleteProgram(program);if(vbo)d.glDeleteBuffers(1,&vbo);if(ibo)d.glDeleteBuffers(1,&ibo);}
 bool init(){
  // Refuse unsupported shader compilers rather than falling back to CPU.
  GLboolean compiler=GL_FALSE;d.glGetBooleanv(GL_SHADER_COMPILER,&compiler);
  if(!compiler||!d.glShaderSource||!d.glCompileShader)return false;
  const char* src[]={"attribute vec3 xyz;attribute vec3 rgb;uniform mat4 projection;varying mediump vec3 colour;void main(){gl_Position=projection*vec4(xyz,1.);colour=rgb;}",
    "precision mediump float;varying mediump vec3 colour;void main(){gl_FragColor=vec4(colour,1.);}"};
  GLuint sh[2]={d.glCreateShader(GL_VERTEX_SHADER),d.glCreateShader(GL_FRAGMENT_SHADER)};bool ok=sh[0]&&sh[1];
  for(int i=0;i<2&&ok;i++){d.glShaderSource(sh[i],1,&src[i],nullptr);d.glCompileShader(sh[i]);GLint c=0;d.glGetShaderiv(sh[i],GL_COMPILE_STATUS,&c);ok=c==GL_TRUE;if(!ok){char log[1024]{};d.glGetShaderInfoLog(sh[i],sizeof(log),nullptr,log);fprintf(stderr,"shader: %s\n",log);}}
  if(ok){program=d.glCreateProgram();if(program){d.glAttachShader(program,sh[0]);d.glAttachShader(program,sh[1]);d.glLinkProgram(program);GLint l=0;d.glGetProgramiv(program,GL_LINK_STATUS,&l);ok=l==GL_TRUE;}else ok=false;}
  for(auto s:sh)if(s)d.glDeleteShader(s);
  if(!ok)return false;
  d.glUseProgram(program);pos=d.glGetAttribLocation(program,"xyz");col=d.glGetAttribLocation(program,"rgb");mvp=d.glGetUniformLocation(program,"projection");
  if(pos<0||col<0||mvp<0||pos==col)return false;
  const float n=.148f,f=500.f;
  const float matrix[]={1.58f,0,0,0,0,-1.58f*d.width/d.height,0,0,0,0,(f+n)/(f-n),1,0,0,-2*f*n/(f-n),0};
  d.glUniformMatrix4fv(mvp,1,GL_FALSE,matrix);
  d.glGenBuffers(1,&vbo);d.glGenBuffers(1,&ibo);
  d.glBindBuffer(GL_ARRAY_BUFFER,vbo);d.glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,ibo);
  d.glEnableVertexAttribArray(pos);d.glEnableVertexAttribArray(col);
  d.glVertexAttribPointer(pos,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),nullptr);
  d.glVertexAttribPointer(col,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(12));
  d.glEnable(GL_DEPTH_TEST);d.glDepthFunc(GL_LESS);d.glClearDepthf(1);d.glClearColor(0,0,0,1);
  return vbo&&ibo&&d.glGetError()==GL_NO_ERROR;
 }
 void clear(){d.glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);}
 bool draw(const Batch&b){
  d.glBufferData(GL_ARRAY_BUFFER,b.v.size()*sizeof(Vertex),b.v.data(),GL_STREAM_DRAW);
  d.glBufferData(GL_ELEMENT_ARRAY_BUFFER,b.i.size()*sizeof(uint16_t),b.i.data(),GL_STREAM_DRAW);
  d.glDrawElements(GL_TRIANGLES,static_cast<GLsizei>(b.i.size()),GL_UNSIGNED_SHORT,nullptr);
  return d.glGetError()==GL_NO_ERROR;
 }
 Pixel centre(){Pixel p{};d.glReadPixels(d.width/2,d.height/2,1,1,GL_RGBA,GL_UNSIGNED_BYTE,p.data());return p;}
 bool depth_control(){
  auto make=[](float z,float r,float g){Batch b;b.v={{{-.5f*z,-.5f*z,z,r,g,0}},{{.5f*z,-.5f*z,z,r,g,0}},{{0,.5f*z,z,r,g,0}}};b.i={0,1,2};return b;};
  const auto a=make(2,1,0),b=make(3,0,1);
  clear();if(!draw(a)||!draw(b))return false;auto x=centre();
  clear();if(!draw(b)||!draw(a))return false;auto y=centre();
  return x==y&&x[0]>=254&&x[1]<=1&&x[2]<=1&&d.glGetError()==GL_NO_ERROR;
 }
};
static int next(FILE*f,std::vector<Batch>&bs,size_t&bytes,size_t&indices){
 uint32_t n=0;size_t got=fread(&n,1,4,f);if(!got&&feof(f)&&!ferror(f))return 0;
 if(got!=4||n==0||n>20)return -1;
 bs.clear();bs.resize(n);bytes=indices=0;
 for(auto&b:bs){
  uint32_t nv=0,ni=0;if(fread(&nv,4,1,f)!=1||fread(&ni,4,1,f)!=1||!nv||nv>65535||!ni||ni%3||ni>900000||indices+ni>900000)return -1;
  b.v.resize(nv);b.i.resize(ni);
  if(fread(b.v.data(),sizeof(Vertex),nv,f)!=nv||fread(b.i.data(),2,ni,f)!=ni)return -1;
  for(const auto&v:b.v)for(float q:v)if(!std::isfinite(q))return -1;
  for(auto i:b.i)if(i>=nv)return -1;
  bytes+=nv*sizeof(Vertex)+ni*2;indices+=ni;
 }
 return 1;
}
#ifndef TOUGH_EMBED_STREAM
int main(int argc,char**argv){
#ifdef POLLO_PS4
 const char*path=argc>=2?argv[1]:"/app0/assets/misc/junction.indexed";
#else
 if(argc<2)return 2;
 const char*path=argv[1];
#endif
 int w=argc>2?atoi(argv[2]):1280;if(w!=1280&&w!=1920)return 2;
 FILE*file=fopen(path,"rb");if(!file){perror("geometry stream");return 3;}
 auto closer=[](FILE*f){if(f)fclose(f);};
 std::unique_ptr<FILE,decltype(closer)> input(file,closer);
 Device dev;auto e=dev.open(w,w*9/16);if(e!=Failure::None){fprintf(stderr,"Tough device unavailable: %s %s\n",result(e),dev.stage);return 4;}
 Native n(dev);if(!n.init()||!n.depth_control()){fprintf(stderr,"Tough qualification refused: native shader/depth control\n");return 5;}
 fprintf(stderr,"renderer=%s version=%s depth=%d size=%dx%d depth_order=PASS\n",dev.glGetString(GL_RENDERER),dev.glGetString(GL_VERSION),dev.depth,dev.width,dev.height);
#ifdef POLLO_PS4
 // A distinct file for the console run, so the host/CPU trace is not overwritten.
 FILE* report=fopen("/data/TEEF00004-native-stream.csv","wx");if(!report)return 6;
#else
 FILE*report=stdout;
#endif
 fputs("frame,width,height,batches,indices,logical_upload_bytes,cpu_world_framebuffer_upload_bytes,draw_finish_wall_ms,swap_wall_ms\n",report);
 std::vector<Batch> b;size_t bytes=0,indices=0;unsigned frame=0;int state;
 while((state=next(file,b,bytes,indices))>0){
  if(frame>=600)return 7;
  auto t=Clock::now();n.clear();for(auto&batch:b)if(!n.draw(batch))return 8;
  dev.glFinish();double draw=ms(t);t=Clock::now();
  if(!dev.eglSwapBuffers(dev.display,dev.surface)||dev.glGetError()!=GL_NO_ERROR)return 9;
  fprintf(report,"%u,%d,%d,%zu,%zu,%zu,0,%.6f,%.6f\n",frame++,dev.width,dev.height,b.size(),indices,bytes,draw,ms(t));
  if(fflush(report)!=0)return 10;
 }
#ifdef POLLO_PS4
 if(fclose(report)!=0)return 10;
#endif
 return state==0&&frame>0?0:11;
}
#endif
