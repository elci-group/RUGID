#pragma once
// Minimal Linux EGL 1.x ABI declarations needed by the existing Tough Device.
// Use official platform headers in production and OpenOrbis on PS4.
using EGLDisplay=void*;using EGLSurface=void*;using EGLContext=void*;using EGLConfig=void*;using EGLNativeDisplayType=void*;using EGLBoolean=unsigned;using EGLenum=unsigned;using EGLint=int;
#define EGL_NO_DISPLAY nullptr
#define EGL_NO_SURFACE nullptr
#define EGL_NO_CONTEXT nullptr
#define EGL_DEFAULT_DISPLAY nullptr
#define EGL_OPENGL_ES_API 0x30A0
#define EGL_SURFACE_TYPE 0x3033
#define EGL_PBUFFER_BIT 1
#define EGL_RENDERABLE_TYPE 0x3040
#define EGL_OPENGL_ES2_BIT 4
#define EGL_RED_SIZE 0x3024
#define EGL_GREEN_SIZE 0x3023
#define EGL_BLUE_SIZE 0x3022
#define EGL_ALPHA_SIZE 0x3021
#define EGL_DEPTH_SIZE 0x3025
#define EGL_STENCIL_SIZE 0x3026
#define EGL_NONE 0x3038
#define EGL_WIDTH 0x3057
#define EGL_HEIGHT 0x3056
#define EGL_CONTEXT_CLIENT_VERSION 0x3098
extern "C"{
EGLDisplay eglGetDisplay(EGLNativeDisplayType); EGLBoolean eglInitialize(EGLDisplay,EGLint*,EGLint*); EGLBoolean eglBindAPI(EGLenum);
EGLBoolean eglChooseConfig(EGLDisplay,const EGLint*,EGLConfig*,EGLint,EGLint*);
EGLContext eglCreateContext(EGLDisplay,EGLConfig,EGLContext,const EGLint*); EGLBoolean eglMakeCurrent(EGLDisplay,EGLSurface,EGLSurface,EGLContext);
EGLBoolean eglDestroyContext(EGLDisplay,EGLContext); EGLBoolean eglDestroySurface(EGLDisplay,EGLSurface); EGLBoolean eglTerminate(EGLDisplay);
EGLint eglGetError(); EGLBoolean eglQuerySurface(EGLDisplay,EGLSurface,EGLint,EGLint*); EGLContext eglGetCurrentContext(); EGLBoolean eglSwapBuffers(EGLDisplay,EGLSurface); EGLBoolean eglSwapInterval(EGLDisplay,EGLint);
EGLSurface eglCreatePbufferSurface(EGLDisplay,EGLConfig,const EGLint*);
}
