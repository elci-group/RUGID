#include "platform.hpp"
#include <array>
#include <cmath>
#include <chrono>
#ifdef POLLO_PS4
#include <orbis/UserService.h>
#include <orbis/Pad.h>
#include <fcntl.h>
static int fd=-1;
#endif
using Pixel=std::array<uint8_t,4>;
static void mark(const char* msg){
#ifdef POLLO_PS4
 if(fd>=0){sceKernelWrite(fd,msg,strlen(msg));sceKernelWrite(fd,"\n",1);}
#else
 puts(msg);
#endif
}
static void notice(const char*msg){
 mark(msg);
#ifdef POLLO_PS4
 OrbisNotificationRequest req{};req.targetId=-1;
 snprintf(req.message,sizeof req.message,"Tough 1.02 | %s",msg);
 sceKernelSendNotificationRequest(0,&req,sizeof req,0);
#endif
}
static double seconds(){
#ifdef POLLO_PS4
 return sceKernelGetProcessTime()*.000001;
#else
 return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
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
  int lib=d.pre;void* ptr=nullptr;
  if(lib<0||sceKernelDlsym(lib,"scePrecompiledShaderEntries",&ptr)||!ptr||!d.glShaderBinary)return false;
  auto entries=static_cast<const Entry*>(ptr);
#endif
  mark("15 compile pair");prog=d.glCreateProgram();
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
  mark("16 link");GLint linked=0;d.glLinkProgram(prog);d.glGetProgramiv(prog,GL_LINK_STATUS,&linked);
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
  mark("17 buffers");d.glGenBuffers(1,&vbo);d.glBindBuffer(GL_ARRAY_BUFFER,vbo);d.glBufferData(GL_ARRAY_BUFFER,sizeof q,q,0x88E4);
  d.glGenBuffers(1,&ibo);d.glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,ibo);d.glBufferData(GL_ELEMENT_ARRAY_BUFFER,sizeof ix,ix,0x88E4);
  d.glEnableVertexAttribArray(slot);d.glVertexAttribPointer(slot,4,GL_FLOAT,GL_FALSE,16,nullptr);
  mark("18 atlas");d.glGenTextures(1,&tex);d.glBindTexture(0x0DE1,tex);
  d.glTexParameteri(0x0DE1,0x2800,0x2600);d.glTexParameteri(0x0DE1,0x2801,0x2600);
  static Pixel atlas[64][256];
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
   char text[80];snprintf(text,sizeof text,"depth%d=%d,%d,%d",j,p[0],p[1],p[2]);mark(text);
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
static int run(){
 Device d;
 auto e=d.open(1920,1080);
 if(e!=Failure::None){
  mark(result(e));notice(d.stage);
#ifdef POLLO_PS4
  // Keep the primary error available before any teardown or console exit.
  mark("Holding before cleanup for 30 seconds");
  for(int i=0;i<60;i++)sceKernelUsleep(500000);
  mark("Begin cleanup");
#endif
  return 2;
 }
 mark("12 first swap");
#ifdef POLLO_PS4
 constexpr int screens=120,frames=600;
#else
 constexpr int screens=3,frames=48;
#endif
 for(int i=0;i<screens;i++){
  d.glClearColor(.02f,.56f,.57f,1);d.glClear(GL_COLOR_BUFFER_BIT);
  if(!present(d)){notice("12 swap failed");return 3;}
  if(!i)notice("13 teal screen");
 }
 char msg[128];snprintf(msg,sizeof msg,"14 depth=%d shader setup",d.depth);mark(msg);
 Planes planes(d);
 if(!planes.init()){notice("Shader setup failed");return 4;}
 mark("19 first city draw");
 double start=seconds();
 for(int i=0;i<frames;i++){
  planes.city(float((seconds()-start)*.64+.42));
  if(!present(d)){notice("19 draw or swap failed");return 5;}
  if(i==0)notice("20 city running");
 }
 double elapsed=seconds()-start;
 snprintf(msg,sizeof msg,"21 city swaps=%d wall_ms=%d",frames,int(elapsed*1000));mark(msg);
 if(!planes.check()){notice("21 depth readback failed");return 6;}
 notice("22 depth PASS");
 mark("23 release resources");
 return 0;
}
int main(){
#ifdef POLLO_PS4
 fd=sceKernelOpen("/data/RGDT00003.log",O_CREAT|O_TRUNC|O_WRONLY,0644);
 mark("00 main");
 OrbisUserServiceInitializeParams opts{};opts.priority=ORBIS_KERNEL_PRIO_FIFO_LOWEST;
 int rc=sceUserServiceInitialize(&opts);if(rc<0)mark("user init failed");
 int user=-1;sceUserServiceGetInitialUser(&user);
 mark("01 pad");scePadInit();int pad=-1;
 if(user>=0)pad=scePadOpen(user,ORBIS_PAD_PORT_TYPE_STANDARD,0,nullptr);
 notice("02 startup");
 sceKernelUsleep(900000);sceKernelUsleep(900000);
#endif
 int status=run();
 mark("24 graphics closed");
#ifdef POLLO_PS4
 if(pad>=0)scePadClose(pad);
 if(fd>=0)sceKernelClose(fd);
 for(int i=0;i<6;i++)sceKernelUsleep(900000);
#endif
#ifdef POLLO_PS4
 (void)status; // The log and notifications carry the result.
 return 0;
#else
 return status;
#endif
}
