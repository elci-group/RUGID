#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "labels.h"
#ifdef POLLO_PS4
#include <orbis/libkernel.h>
#include <orbis/VideoOut.h>
#include <fcntl.h>
#endif
constexpr int W=1920,H=1080;
constexpr uint32_t ink=0xff091627,white=0xffedf6ff,teal=0xff36dac0,gold=0xffffb052;
static void panel(uint32_t*fb,int active){
 auto rect=[&](int x,int y,int w,int h,uint32_t rgb){
   for(int j=0;j<h;j++)for(int i=0;i<w;i++)fb[(y+j)*W+x+i]=rgb;
 };
 auto text=[&](int x,int y,int w,const auto&mask,uint32_t rgb){
   for(unsigned i=0;i<sizeof mask;i++)if(mask[i]>100)fb[(y+i/w)*W+x+i%w]=rgb;
 };
 rect(0,0,W,H,ink);text(140,80,1120,rt_title,teal);
 rect(140,183,1640,2,0xff30405b);
 text(140,212,1500,rt_header,white);text(144,370,1580,rt_sub,0xffadc1d8);
 for(int i=0;i<2;i++){
  int x=140+840*i;
  rect(x,510,800,288,i==active?(i?gold:teal):0xff213451);
  if(i==0)text(x+360,574,150,rt_one,i==active?ink:white);
  else text(x+360,574,150,rt_two,i==active?ink:white);
 }
 rect(140,880,1640,2,0xff30405b);
 text(140,903,1580,rt_foot,0xffadc1d8);
}
#ifdef POLLO_PS4
static int logfd=-1;
static void note(const char*label,int value=0,bool notify=false){
 char line[128];snprintf(line,sizeof line,"1.04 %s 0x%08X\n",label,unsigned(value));
 if(logfd>=0)sceKernelWrite(logfd,line,strlen(line));
 if(notify){
  OrbisNotificationRequest n{};n.targetId=-1;
  snprintf(n.message,sizeof n.message,"Tough %s",line);
  sceKernelSendNotificationRequest(0,&n,sizeof n,0);
 }
}
static void pause_seconds(int n){for(int i=0;i<2*n;i++)sceKernelUsleep(500000);}
static bool good(const char*label,int r){
 note(label,r,r<0);
 return r>=0;
}
extern "C" int render_bands(void*,uint32_t*,unsigned);
extern "C" void gpu_log(const char* label,int n){note(label,n,n<0);}
static bool scan(){
 constexpr size_t align=2u<<20,stride=8u<<20,total=2*stride+align;
 static_assert(W*H*4<=stride);
 note("V1 open");
 int v=sceVideoOutOpen(ORBIS_VIDEO_USER_MAIN,ORBIS_VIDEO_OUT_BUS_MAIN,0,nullptr);
 if(!good("V1 VideoOut",v))return false;
 off_t off=0;void*base=nullptr;
 if(!good("V2 allocate",sceKernelAllocateDirectMemory(0,sceKernelGetDirectMemorySize(),total,align,3,&off)))return false;
 if(!good("V3 map",sceKernelMapDirectMemory(&base,total,0x33,0,off,align))||!base)return false;
 void* buffers[]={base,static_cast<uint8_t*>(base)+stride};
 for(int i=0;i<2;i++)panel(static_cast<uint32_t*>(buffers[i]),i);
 __builtin_ia32_sfence();
 OrbisVideoOutBufferAttribute attr{};
 sceVideoOutSetBufferAttribute(&attr,0x80000000,ORBIS_VIDEO_OUT_TILING_MODE_LINEAR,0,W,H,W);
 if(!good("V4 register",sceVideoOutRegisterBuffers(v,0,buffers,2,&attr)))return false;
 if(!good("V5 rate",sceVideoOutSetFlipRate(v,ORBIS_VIDEO_OUT_FLIP_60HZ)))return false;
 for(int i=0;i<26;i++){
  if(i==2)note("G0 starting GNM",0,true);
  if(i>=2&&!render_bands(static_cast<uint8_t*>(base)+2*stride,static_cast<uint32_t*>(buffers[i%2]),i-2)){
   note("GNM stopped - close app",i,true);return false;
  }
  int64_t id=10401+i;
  if(!good("V6 submit",sceVideoOutSubmitFlip(v,i%2,ORBIS_VIDEO_OUT_FLIP_VSYNC,id)))return false;
  bool seen=false;
  for(int n=0;n<200;n++){
   OrbisVideoOutFlipStatus status{};
   int rc=sceVideoOutGetFlipStatus(v,&status);
   if(rc<0)return good("V7 status",rc);
   if(status.flipArg==id){seen=true;break;}
   sceKernelUsleep(10000);
  }
  if(!seen){note("V7 timeout",i,true);return false;}
  note("V7 confirmed",i+1);
  pause_seconds(1);
 }
 note("G7 24 frames verified - close app",24,true);
 return true;
}
int main(){
 logfd=sceKernelOpen("/data/RGDT00005.log",O_WRONLY|O_CREAT|O_TRUNC,0644);
 note("V0 direct display",0,true);
 bool ok=scan();
 note(ok?"Hold PASS":"Hold FAIL");
 if(logfd>=0)sceKernelClose(logfd);
 // Keep the final buffer registered until the user closes the title.
 for(;;)sceKernelUsleep(250000);
}
#else
int main(){
 static uint32_t fb[W*H];
 for(int i=0;i<2;i++){
  panel(fb,i);
  if(fb[520*W+150]!=(i?0xff213451:teal)||fb[520*W+990]!=(i?gold:0xff213451))return 1;
  FILE*f=fopen(i?"B.bgra":"A.bgra","wb");if(!f||fwrite(fb,sizeof fb,1,f)!=1)return 2;fclose(f);
 }
}
#endif
