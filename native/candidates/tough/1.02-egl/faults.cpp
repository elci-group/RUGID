#include "platform.hpp"
#include <cassert>
static void mark(const char*){}
static int fail,called,errors,terminated;
static EGLDisplay display(EGLNativeDisplayType){assert(++called==1);return fail==1?nullptr:reinterpret_cast<EGLDisplay>(1);}
static EGLBoolean init(EGLDisplay,EGLint*,EGLint*){assert(++called==2);return fail!=2;}
static EGLBoolean bind(EGLenum api){assert(api==EGL_OPENGL_ES_API);assert(++called==3);return fail!=3;}
static EGLint error(){++errors;return 0x3001;}
static EGLBoolean end(EGLDisplay){++terminated;return 1;}
int main(){
 for(fail=1;fail<=4;fail++){
  called=errors=terminated=0;
  {
   Device d;d.eglGetDisplay=display;d.eglInitialize=init;d.eglBindAPI=bind;d.eglGetError=error;d.eglTerminate=end;
   auto f=d.startDisplay();
   if(fail<=3){
    assert(called==fail&&errors==1&&f==Failure::Platform);
    assert(d.stage[2]=='A'+fail-1&&strstr(d.stage,"0x3001"));puts(d.stage);
   }else assert(f==Failure::None&&called==3&&!errors);
  }
  assert(terminated==(fail>=3));
 }
}
