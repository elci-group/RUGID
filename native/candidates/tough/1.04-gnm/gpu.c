#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "gnm_commandbuffer.h"
#include "gnm_drawcommandbuffer.h"
#include "gnmdriver.h"
#ifdef POLLO_PS4
#include <orbis/libkernel.h>
#endif
enum { pixels=1920*1080, stripe=pixels/6, capacity=16384 };
static const uint32_t palette[]={0xff123451,0xff007b86,0xff2ee4c4,0xffffca55,0xffec674b,0xff622e77};
static uint32_t color(unsigned phase,unsigned j){return palette[(j+phase)%6];}
static bool verify(const volatile uint32_t *p,unsigned phase){
 for(unsigned j=0;j<6;j++)
  for(unsigned k=0;k<3;k++)
   if(p[j*stripe+(k==2?stripe-1:k*stripe/2)]!=color(phase,j))return false;
 return true;
}
static unsigned build(void *mem, uint32_t *out,volatile uint64_t *fence,unsigned phase){
 GnmCommandBuffer cmd=sceGnmCmdInit(mem,capacity,NULL,NULL);
 for(unsigned j=0;j<6;j++)
  if(!sceGnmDrawCmdFillMemory(&cmd,(uintptr_t)(out+j*stripe),stripe*4,color(phase,j)))return 0;
 uint32_t *last=cmd.cmdptr;
 sceGnmDrawCmdEventWriteEop(&cmd,GNM_CACHE_FLUSH_AND_INV_TS_EVENT,(uintptr_t)fence,GNM_DATA_SEL_SEND_DATA64,phase+1);
 if(cmd.cmdptr<=last||cmd.cmdptr>cmd.endptr)return 0;
 return (unsigned)(cmd.cmdptr-cmd.beginptr)*4;
}
#ifdef POLLO_PS4
extern void gpu_log(const char*,int);
int render_bands(void*memory,uint32_t*back,unsigned phase){
 volatile uint64_t *fence=(volatile uint64_t*)((uint8_t*)memory+capacity);
 *fence=0;
 unsigned size=build(memory,back,fence,phase);
 if(!size||size>capacity){gpu_log("G1 build",-1);return 0;}
 __builtin_ia32_sfence();
 gpu_log("G2 submit",(int)size);
 void *buffers[]={memory};
 int r=sceGnmSubmitCommandBuffers(1,buffers,&size,NULL,NULL);
 if(r!=0){gpu_log("G2 rejected",r);return 0;}
 r=sceGnmSubmitDone();
 if(r!=0){gpu_log("G3 submitDone",r);return 0;}
 for(int i=0;i<2000;i++){
  if(*fence==phase+1){
   __builtin_ia32_lfence();
   if(!verify(back,phase)){gpu_log("G5 pixels differ",-1);return 0;}
   gpu_log("G6 verified",phase+1);return 1;
  }
  sceKernelUsleep(1000);
 }
 gpu_log("G4 timeout",-1);return 0;
}
#else
#include <assert.h>
#include <stdio.h>
int main(void){
 static uint32_t mem[capacity/4],out[pixels];static uint64_t fence;
 for(unsigned i=0;i<24;i++){
  assert(build(mem,out,&fence,i)==(6*7+6)*4);
  assert(!verify(out,i));
  for(unsigned j=0;j<6;j++){
   uint32_t* p=mem+7*j;
   uintptr_t addr=(uint64_t)p[5]<<32|p[4];
   assert(addr==(uintptr_t)&out[j*stripe] && p[6]==stripe*4 && p[2]==color(i,j));
   for(unsigned k=0;k<stripe;k++)out[j*stripe+k]=p[2];
  }
  assert(verify(out,i));out[pixels-1]^=1;assert(!verify(out,i));
 }
 puts("Host command layout, 24 phases, bounds and negative controls passed");
}
#endif
