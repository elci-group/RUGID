#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#ifdef POLLO_PS4
#include <orbis/Pigletv2VSH.h>
#include <orbis/libkernel.h>
#else
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#endif

#define RT_EGL_COMMON(X) X(eglGetDisplay) X(eglInitialize) X(eglBindAPI) X(eglChooseConfig) \
 X(eglCreateContext) X(eglMakeCurrent) X(eglDestroyContext) X(eglDestroySurface) X(eglTerminate) \
 X(eglGetError) X(eglQuerySurface) X(eglGetCurrentContext) X(eglSwapBuffers) X(eglSwapInterval)
#ifdef POLLO_PS4
#define RT_EGL_PLATFORM(X) X(scePigletSetConfigurationVSH) X(eglCreateWindowSurface)
#else
#define RT_EGL_PLATFORM(X) X(eglCreatePbufferSurface)
#endif
#define RT_SHADER_OPTIONAL(X) X(glShaderSource) X(glCompileShader) X(glShaderBinary)
#define RT_GL(X) X(glGetError) X(glGetString) X(glGetIntegerv) X(glGetBooleanv) X(glViewport) \
 X(glCreateShader) X(glGetShaderiv) X(glGetShaderInfoLog) \
 X(glDeleteShader) X(glCreateProgram) X(glAttachShader) X(glLinkProgram) \
 X(glGetProgramiv) X(glGetProgramInfoLog) X(glDeleteProgram) X(glUseProgram) X(glGetAttribLocation) \
 X(glGetUniformLocation) X(glUniformMatrix4fv) X(glUniform1f) X(glUniform1i) X(glUniform4f) \
 X(glGenBuffers) X(glDeleteBuffers) X(glBindBuffer) X(glBufferData) X(glVertexAttribPointer) \
 X(glEnableVertexAttribArray) X(glDisableVertexAttribArray) X(glDrawElements) X(glGenTextures) \
 X(glDeleteTextures) X(glActiveTexture) X(glBindTexture) X(glTexParameteri) X(glTexImage2D) \
 X(glClearColor) X(glClearDepthf) X(glClear) X(glDepthFunc) X(glDepthMask) X(glReadPixels) \
 X(glEnable) X(glDisable) X(glBlendFunc) X(glScissor) X(glFrontFace) X(glCullFace) X(glFinish)

enum class Failure { None, Symbol, Platform, Surface, Depth, Shader, Allocation, Raster, Present, Cleanup };
inline const char* result(Failure value){
 constexpr const char* names[]={"OK","MISSING_REQUIRED_SYMBOL","PLATFORM_UNAVAILABLE",
   "SURFACE_UNSUPPORTED","DEPTH_UNAVAILABLE","SHADER_3D_UNAVAILABLE","OUT_OF_BUDGET",
   "RASTER_NEGATIVE_CONTROL_FAILED","PRESENT_FAILED","CLEANUP_FAILED"};
 return names[unsigned(value)];
}
static void mark(const char*);
struct Device {
#define RT_ENTRY(x) decltype(&::x) x=nullptr;
 RT_EGL_COMMON(RT_ENTRY)
 RT_EGL_PLATFORM(RT_ENTRY)
 RT_GL(RT_ENTRY)
 RT_SHADER_OPTIONAL(RT_ENTRY)
#undef RT_ENTRY
 EGLDisplay display=EGL_NO_DISPLAY;
 EGLSurface surface=EGL_NO_SURFACE;
 EGLContext context=EGL_NO_CONTEXT;
 int width=0,height=0,depth=0,rgba[4]{};
 bool initialized=false,current=false;
 const char* stage="bootstrap";
#ifdef POLLO_PS4
 int pre=-1; OrbisPglWindow window{};
 static int load(const char* name){
   const char* base=sceKernelGetFsSandboxRandomWord();
   if(!base)return -1;
   char path[320];int result=0;
   int n=snprintf(path,sizeof(path),"/%s/common/lib/%s.sprx",base,name);
   if(n<0||size_t(n)>=sizeof(path))return -1;
   return int(sceKernelLoadStartModule(path,0,nullptr,0,nullptr,&result));
 }
#endif
 Device()=default;
 Device(const Device&)=delete;
 Device& operator=(const Device&)=delete;
 ~Device(){close();}
 Failure open(int w,int h,bool inject_symbol=false,bool inject_surface=false){
   stage="symbol resolution";
#ifdef POLLO_PS4
   mark("03 Piglet load");const int module=load("libScePigletv2VSH");
   if(module<0){stage="Piglet startup";return Failure::Platform;}
   mark("04 precompiled shaders");pre=load("libScePrecompiledShaders");
   if(pre<0){stage="shader module";return Failure::Platform;}
   mark("05 symbols");
   // Resolve with the actual C header signatures, no unchecked aliasing of object storage.
#define RT_RESOLVE(x) {void* p=nullptr;if(sceKernelDlsym(module,#x,&p)==0)x=reinterpret_cast<decltype(x)>(p);}
#else
#define RT_RESOLVE(x) x=&::x;
#endif
   RT_EGL_COMMON(RT_RESOLVE)
   RT_EGL_PLATFORM(RT_RESOLVE)
   RT_GL(RT_RESOLVE)
   RT_RESOLVE(glShaderBinary)
#ifndef POLLO_PS4
   RT_RESOLVE(glShaderSource) RT_RESOLVE(glCompileShader)
#endif
#undef RT_RESOLVE
   if(inject_symbol)glDrawElements=nullptr;
#define RT_CHECK(x) if(!x){stage=#x;return Failure::Symbol;}
   RT_EGL_COMMON(RT_CHECK)
   RT_EGL_PLATFORM(RT_CHECK)
   RT_GL(RT_CHECK)
#undef RT_CHECK
#ifdef POLLO_PS4
   mark("06 configure");stage="Piglet configuration";OrbisPglConfig c{};
   c.size=sizeof(c);c.processOrder=1;
   c.flags=ORBIS_PGL_FLAGS_USE_COMPOSITE_EXT|ORBIS_PGL_FLAGS_USE_FLEXIBLE_MEMORY|0x60;
   c.systemSharedMemorySize=250ull<<20;c.videoSharedMemorySize=512ull<<20;
   c.maxMappedFlexibleMemory=170ull<<20;c.drawCommandBufferSize=4u<<20;c.lcueResourceBufferSize=2u<<20;
   c.dbgPosCmd_0x40=w;c.dbgPosCmd_0x44=h;c.unk_0x5C=2;
   if(!scePigletSetConfigurationVSH(&c))return Failure::Platform;
#endif
   stage="EGL display and ES2 API";
   mark("07 EGL display");display=eglGetDisplay(EGL_DEFAULT_DISPLAY);

   if(display==EGL_NO_DISPLAY||!eglInitialize(display,nullptr,nullptr))return Failure::Platform;
   initialized=true;
   if(!eglBindAPI(EGL_OPENGL_ES_API))return Failure::Platform;
   if(inject_surface){stage="injected surface rejection";return Failure::Surface;}
   stage="RGBA8 and depth24 EGL configuration";
#ifdef POLLO_PS4
   constexpr EGLint kind=EGL_WINDOW_BIT;
#else
   constexpr EGLint kind=EGL_PBUFFER_BIT;
#endif
   EGLint attrs[]={EGL_SURFACE_TYPE,kind,EGL_RENDERABLE_TYPE,EGL_OPENGL_ES2_BIT,
      EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_DEPTH_SIZE,24,EGL_STENCIL_SIZE,0,EGL_NONE};
   EGLConfig cfg{};EGLint count=0;
   mark("08 config depth24");
   if(!eglChooseConfig(display,attrs,&cfg,1,&count)||count!=1){
     mark("08b config depth16");attrs[13]=16;
     if(!eglChooseConfig(display,attrs,&cfg,1,&count)||count!=1)return Failure::Depth;
   }
   mark("09 window");stage="EGL surface creation";
#ifdef POLLO_PS4
   window={0,uint32_t(w),uint32_t(h),0};
   const EGLint sa[]={EGL_RENDER_BUFFER,EGL_BACK_BUFFER,EGL_NONE};
   surface=eglCreateWindowSurface(display,cfg,&window,sa);
#else
   const EGLint sa[]={EGL_WIDTH,w,EGL_HEIGHT,h,EGL_NONE};
   surface=eglCreatePbufferSurface(display,cfg,sa);
#endif
   if(surface==EGL_NO_SURFACE)return Failure::Surface;
   const EGLint ca[]={EGL_CONTEXT_CLIENT_VERSION,2,EGL_NONE};
   stage="EGL context/current";
   mark("10 context");context=eglCreateContext(display,cfg,EGL_NO_CONTEXT,ca);
   if(context==EGL_NO_CONTEXT||!eglMakeCurrent(display,surface,surface,context))return Failure::Surface;
   current=true;mark("11 current");
   if(eglGetCurrentContext()!=context)return Failure::Surface;
   stage="EGL size and GL precision";
   if(!eglQuerySurface(display,surface,EGL_WIDTH,&width)||!eglQuerySurface(display,surface,EGL_HEIGHT,&height)
      ||width!=w||height!=h)return Failure::Surface;
   glGetIntegerv(GL_DEPTH_BITS,&depth);
   const GLenum channels[]={GL_RED_BITS,GL_GREEN_BITS,GL_BLUE_BITS,GL_ALPHA_BITS};
   for(int i=0;i<4;i++){glGetIntegerv(channels[i],rgba+i);if(rgba[i]<8)return Failure::Surface;}
   if(glGetError()!=GL_NO_ERROR||depth<16)return Failure::Depth;
#ifdef POLLO_PS4
   if(!eglSwapInterval(display,1))mark("swap interval rejected");
#endif
   glViewport(0,0,width,height);
   return Failure::None;
 }
 bool close(){
   bool ok=true;
   if(current){ok=eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT)&&ok;current=false;}
   if(context!=EGL_NO_CONTEXT){ok=eglDestroyContext(display,context)&&ok;context=EGL_NO_CONTEXT;}
   if(surface!=EGL_NO_SURFACE){ok=eglDestroySurface(display,surface)&&ok;surface=EGL_NO_SURFACE;}
   if(initialized){ok=eglTerminate(display)&&ok;initialized=false;}
   display=EGL_NO_DISPLAY;return ok;
 }
};
