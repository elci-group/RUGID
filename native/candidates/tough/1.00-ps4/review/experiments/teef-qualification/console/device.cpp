#include "platform.hpp"
#define TOUGH_EMBED_STREAM
#include "../native_stream.cpp"
#include <cstdarg>
static FILE* report;
static void logline(const char*fmt,...){
 va_list ap;va_start(ap,fmt);vfprintf(report,fmt,ap);va_end(ap);
 fputc('\n',report);fflush(report);
}
static void notice(const char*msg){
 logline("status=%s",msg);
#ifdef POLLO_PS4
 OrbisNotificationRequest req{};req.targetId=-1;
 snprintf(req.message,sizeof(req.message),"RUGID Tough | %s",msg);
 sceKernelSendNotificationRequest(0,&req,sizeof(req),0);
#endif
}
struct V{float x,y,z;};
V operator+(V a,V b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
V operator*(V a,float k){return {a.x*k,a.y*k,a.z*k};}
struct Planes {
 Device&d;GLuint prog=0,vbo=0,ibo=0,tex=0;GLint model=-1,proj=-1,uv=-1,slot=-1;
 explicit Planes(Device&dev):d(dev){}
 ~Planes(){
  if(prog)d.glDeleteProgram(prog);
  if(vbo)d.glDeleteBuffers(1,&vbo);
  if(ibo)d.glDeleteBuffers(1,&ibo);
  if(tex)d.glDeleteTextures(1,&tex);
 }
 bool init(){
#ifdef POLLO_PS4
  struct Entry{const char* name;unsigned char hash[16];uint64_t size;unsigned char* data;};
  int lib=Device::load("libScePrecompiledShaders");void* ptr=nullptr;
  if(lib<0||sceKernelDlsym(lib,"scePrecompiledShaderEntries",&ptr)||!ptr||!d.glShaderBinary)return false;
  auto entries=static_cast<const Entry*>(ptr);
#endif
  prog=d.glCreateProgram();
  for(int i=0;i<2;i++){
   GLuint sh=d.glCreateShader(i?GL_FRAGMENT_SHADER:GL_VERTEX_SHADER);
   if(!sh)return false;
#ifdef POLLO_PS4
   const char* key=i?"texmap/f_2.frag":"texmap/v_2.vert";
   auto e=entries;
   while(e->name&&strcmp(e->name,key))++e;
   if(!e->name||!e->size||e->size>1048576||!e->data){d.glDeleteShader(sh);return false;}
   d.glShaderBinary(1,&sh,0,e->data,GLsizei(e->size));
#else
   const char*src=i?
   "precision mediump float;uniform float u_opacity;uniform sampler2D s_sampler;varying mediump vec2 t;void main(){gl_FragColor=texture2D(s_sampler,t)*u_opacity;}":
   "attribute vec4 a_vertex;uniform mat4 u_modelViewMatrix,u_projectionMatrix,u_textureSpaceMatrix;varying mediump vec2 t;void main(){gl_Position=u_projectionMatrix*u_modelViewMatrix*vec4(a_vertex.xy,0.,1.);t=(u_textureSpaceMatrix*vec4(a_vertex.zw,0.,1.)).xy;}";
   d.glShaderSource(sh,1,&src,nullptr);d.glCompileShader(sh);
#endif
   d.glAttachShader(prog,sh);d.glDeleteShader(sh);
  }
  GLint linked=0;d.glLinkProgram(prog);d.glGetProgramiv(prog,GL_LINK_STATUS,&linked);
  if(!linked)return false;
  d.glUseProgram(prog);slot=d.glGetAttribLocation(prog,"a_vertex");
  model=d.glGetUniformLocation(prog,"u_modelViewMatrix");proj=d.glGetUniformLocation(prog,"u_projectionMatrix");
  uv=d.glGetUniformLocation(prog,"u_textureSpaceMatrix");
  auto op=d.glGetUniformLocation(prog,"u_opacity"),sam=d.glGetUniformLocation(prog,"s_sampler");
  if(slot<0||model<0||proj<0||uv<0||op<0||sam<0)return false;
  d.glUniform1f(op,1);d.glUniform1i(sam,0);
  const float p[]={1.05,0,0,0,0,1.866667,0,0,0,0,1.002f,1,0,0,-.2002f,0};
  d.glUniformMatrix4fv(proj,1,GL_FALSE,p);
  const float q[]={0,0,0,0,1,0,1,0,1,1,1,1,0,1,0,1};const uint16_t ix[]={0,1,2,0,2,3};
  d.glGenBuffers(1,&vbo);d.glBindBuffer(GL_ARRAY_BUFFER,vbo);d.glBufferData(GL_ARRAY_BUFFER,sizeof q,q,0x88E4);
  d.glGenBuffers(1,&ibo);d.glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,ibo);d.glBufferData(GL_ELEMENT_ARRAY_BUFFER,sizeof ix,ix,0x88E4);
  d.glEnableVertexAttribArray(slot);d.glVertexAttribPointer(slot,4,GL_FLOAT,GL_FALSE,16,nullptr);
  d.glGenTextures(1,&tex);d.glBindTexture(0x0DE1,tex);
  d.glTexParameteri(0x0DE1,0x2800,0x2600);d.glTexParameteri(0x0DE1,0x2801,0x2600);
  Pixel atlas[64][256];
  Pixel cols[]={{255,0,0,255},{0,255,0,255},{26,43,65,255},{243,158,69,255},
   {27,185,177,255},{15,100,123,255},{236,239,221,255},{51,75,98,255}};
  for(int y=0;y<64;y++)for(int x=0;x<256;x++){
    int k=x/32;atlas[y][x]=cols[k];
    if((k==2||k==7)&&x%8>=2&&x%8<6&&y%8>=2&&y%8<6)atlas[y][x]=cols[((x/8+y/8*3)%5)<2?3:5];
  }
  d.glTexImage2D(0x0DE1,0,GL_RGBA,256,64,0,GL_RGBA,GL_UNSIGNED_BYTE,atlas);
  d.glEnable(GL_DEPTH_TEST);d.glDepthFunc(GL_LESS);d.glClearDepthf(1);
  return d.glGetError()==GL_NO_ERROR;
 }
 void face(V o,V a,V b,int material){
  const float m[]={a.x,a.y,a.z,0,b.x,b.y,b.z,0,0,0,1,0,o.x,o.y,o.z,1};
  const float t[]={31.f/256,0,0,0,0,63.f/64,0,0,0,0,1,0,(material*32+.5f)/256,.5f/64,0,1};
  d.glUniformMatrix4fv(model,1,GL_FALSE,m);d.glUniformMatrix4fv(uv,1,GL_FALSE,t);
  d.glDrawElements(GL_TRIANGLES,6,GL_UNSIGNED_SHORT,nullptr);
 }
 void clear(){d.glClearColor(.035f,.072f,.14f,1);d.glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);}
 bool check(){
  for(int j=0;j<3;j++){
   clear();
   for(int i=0;i<(j==2?1:2);i++){
    int k=j==2?1:(i^j);
    face({-.5,-.5,float(2+k)},{1,0,0},{0,1,0},k);
   }
   Pixel p{};d.glReadPixels(d.width/2,d.height/2,1,1,GL_RGBA,GL_UNSIGNED_BYTE,p.data());
   logline("depth%d=%d,%d,%d",j,p[0],p[1],p[2]);
   if(p[j==2]<245||p[j!=2]>10||d.glGetError()!=GL_NO_ERROR)return false;
  }
  return true;
 }
 void city(float time){
  clear();float c=cosf(time),s=sinf(time);
  V x{c,.42f*s,.9075f*s},y{0,.9075f,-.42f},z{-s,.42f*c,.9075f*c},o{0,-1,19};
  auto block=[&](V base,float width,float height,int k){
   V a=x*width,b=y*height,h=z*width;
   face(base,a,b,k);face(base+h,a,b,k);face(base,h,b,k==4?5:7);face(base+a,h,b,k==4?5:7);
   face(base+b,a,h,k==4?3:6);
  };
  face(o+x*(-7)+z*(-7),x*14,z*14,5);
  for(int a=-2;a<=2;a++)for(int b=-2;b<=2;b++){
   if(!a||!b)continue;
   block(o+x*(a*2.7f-.86f)+z*(b*2.7f-.86f),1.72f,1.5f+.65f*((a*13+b*7+100)%6),2);
  }
  for(int i=-6;i<=6;i++)face(o+x*(-.055f)+z*i+y*.02f,x*.11f,z*.5f,6);
  block(o+x*(-.92f)+z*(5*s-.45f),.9f,.55f,4);
  block(o+x*.1f+z*(-5*s-.45f),.9f,.55f,4);
 }
};
static bool present(Device&d){
 return d.glGetError()==GL_NO_ERROR&&d.eglSwapBuffers(d.display,d.surface);
}
static int run(const char*path,int frames,bool planesOnly){
 Device d;
 auto err=d.open(1920,1080);
 if(err!=Failure::None){
  logline("error=%s stage=%s",result(err),d.stage);
  notice(d.stage);return 2;
 }
 const char*r=(const char*)d.glGetString(GL_RENDERER);
 const char*v=(const char*)d.glGetString(GL_VERSION);
 if(!r||!v){notice("E03 renderer identification");return 3;}
 logline("renderer=%s version=%s depth=%d surface=%dx%d",r,v,d.depth,d.width,d.height);
 GLboolean compiler=0;d.glGetBooleanv(GL_SHADER_COMPILER,&compiler);
 if(d.glGetError()!=GL_NO_ERROR)compiler=0;
 logline("compiler=%d",compiler);
 bool planePass=false;
 {
  Planes planes(d);
  if(planes.init()&&planes.check()){
   planePass=true;
   notice("A PASS | 3D depth control. Orbit starting");
   auto start=Clock::now();
   for(int i=0;i<frames;++i){
    planes.city(float(ms(start)*.00064+.42));
#ifndef POLLO_PS4
    if(i==0){
     std::vector<Pixel>pixels(d.width*d.height);d.glReadPixels(0,0,d.width,d.height,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
     FILE*f=fopen("orbit.rgba","wb");if(f){fwrite(pixels.data(),4,pixels.size(),f);fclose(f);}
    }
#endif
    if(!present(d)){notice("E04 orbit swap failed");return 4;}
    if(i%120==119)logline("orbit_swaps=%d elapsed_ms=%.3f",i+1,ms(start));
   }
   d.glFinish();double elapsed=ms(start);
   logline("orbit_complete=%d wall_ms=%.3f swaps_per_second=%.2f",frames,elapsed,frames*1000/elapsed);
   char msg[128];snprintf(msg,sizeof msg,"A | %d swaps at %.1f/s | %s",frames,frames*1000/elapsed,compiler?"Starting Hackney":"B unavailable: no GLSL compiler");
   notice(msg);
  }else{
   notice("A failed | built-in shader or depth");logline("gl_error=%u",d.glGetError());
  }
  if(planes.slot>=0)d.glDisableVertexAttribArray(planes.slot);
 }
 if(!compiler||planesOnly)return planePass?0:5;
 Native n(d);
 if(!n.init()||!n.depth_control()){notice("B failed | custom shader or depth");return 6;}
 auto closeFile=[](FILE* file){fclose(file);}; std::unique_ptr<FILE,decltype(closeFile)> f(fopen(path,"rb"),closeFile);
 if(!f){notice("B failed | missing junction");return 7;}
 struct Mesh{GLuint vb=0,ib=0;GLsizei count=0;};
 std::vector<std::vector<Mesh>> resident(24);
 std::vector<Batch>b;size_t bytes=0,indices=0,total=0;
 for(auto&frame:resident){
  if(next(f.get(),b,bytes,indices)!=1||bytes>64*1024*1024-total){notice("E08 invalid stream");return 8;}
  total+=bytes;
  for(auto&batch:b){
   Mesh m;d.glGenBuffers(1,&m.vb);d.glGenBuffers(1,&m.ib);
   d.glBindBuffer(GL_ARRAY_BUFFER,m.vb);d.glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,m.ib);
   d.glBufferData(GL_ARRAY_BUFFER,batch.v.size()*sizeof(Vertex),batch.v.data(),0x88E4);
   d.glBufferData(GL_ELEMENT_ARRAY_BUFFER,batch.i.size()*2,batch.i.data(),0x88E4);
   if(!m.vb||!m.ib||d.glGetError()!=GL_NO_ERROR){notice("E09 buffer allocation");return 9;}
   m.count=GLsizei(batch.i.size());frame.push_back(m);
  }
 }
 if(next(f.get(),b,bytes,indices)!=0){notice("E10 trailing data");return 10;}
 logline("junction_resident_payload=%zu replay_upload_bytes=0",total);
 auto start=Clock::now();
 for(int i=0;i<frames;i++){
  n.clear();int k=i%46;
  for(auto&m:resident[k<24?k:46-k]){
   d.glBindBuffer(GL_ARRAY_BUFFER,m.vb);d.glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,m.ib);
   d.glVertexAttribPointer(n.pos,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),nullptr);
   d.glVertexAttribPointer(n.col,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(12));
   d.glDrawElements(GL_TRIANGLES,m.count,GL_UNSIGNED_SHORT,nullptr);
  }
  if(!present(d)){notice("E11 junction swap");return 11;}
  if(i%120==119)logline("junction_swaps=%d elapsed_ms=%.3f",i+1,ms(start));
 }
 d.glFinish();double elapsed=ms(start);
 logline("junction_complete=%d wall_ms=%.3f swaps_per_second=%.2f",frames,elapsed,frames*1000/elapsed);
 for(auto&frame:resident)for(auto&m:frame){d.glDeleteBuffers(1,&m.vb);d.glDeleteBuffers(1,&m.ib);}
 char msg[128];snprintf(msg,sizeof msg,"B PASS | Hackney %d swaps at %.1f/s",frames,frames*1000/elapsed);
 notice(msg);return 0;
}
int main(int argc,char**argv){
#ifdef POLLO_PS4
 (void)argc;(void)argv;
 report=fopen("/data/RGDT00001.log","w");if(!report)report=stderr;
 logline("platform=PS4 build=1.00");
 int code=run("/app0/assets/misc/junction.indexed",900,false);
 logline("exit=%d",code);if(report!=stderr)fclose(report);
 sceKernelUsleep(8000000);
#else
 report=stdout;logline("platform=host simulation_only=1");
 int code=run(argc>1?argv[1]:"junction.indexed",48,argc>2);
#endif
 return code;
}
