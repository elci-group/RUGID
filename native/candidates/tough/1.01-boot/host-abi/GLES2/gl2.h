#pragma once
#include <cstddef>
using GLenum=unsigned;using GLuint=unsigned;using GLint=int;using GLsizei=int;using GLboolean=unsigned char;using GLfloat=float;using GLchar=char;using GLubyte=unsigned char;using GLsizeiptr=std::ptrdiff_t;using GLbitfield=unsigned;
#define GL_DEPTH_BITS 0x0D56
#define GL_RED_BITS 0x0D52
#define GL_GREEN_BITS 0x0D53
#define GL_BLUE_BITS 0x0D54
#define GL_ALPHA_BITS 0x0D55
#define GL_NO_ERROR 0
#define GL_TRUE 1
#define GL_FALSE 0
#define GL_VERTEX_SHADER 0x8B31
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_SHADER_COMPILER 0x8DFA
#define GL_ARRAY_BUFFER 0x8892
#define GL_ELEMENT_ARRAY_BUFFER 0x8893
#define GL_STREAM_DRAW 0x88E0
#define GL_FLOAT 0x1406
#define GL_TRIANGLES 4
#define GL_UNSIGNED_SHORT 0x1403
#define GL_UNSIGNED_BYTE 0x1401
#define GL_RGBA 0x1908
#define GL_DEPTH_TEST 0x0B71
#define GL_LESS 0x0201
#define GL_COLOR_BUFFER_BIT 0x4000
#define GL_DEPTH_BUFFER_BIT 0x100
#define GL_RENDERER 0x1F01
#define GL_VERSION 0x1F02
extern "C"{
void glUniform1f(GLint,GLfloat);
GLenum glGetError(); const GLubyte*glGetString(GLenum); void glGetIntegerv(GLenum,GLint*);void glGetBooleanv(GLenum,GLboolean*);void glViewport(GLint,GLint,GLsizei,GLsizei);
GLuint glCreateShader(GLenum);void glGetShaderiv(GLuint,GLenum,GLint*);void glGetShaderInfoLog(GLuint,GLsizei,GLsizei*,GLchar*);void glDeleteShader(GLuint);
GLuint glCreateProgram();void glAttachShader(GLuint,GLuint);void glLinkProgram(GLuint);void glGetProgramiv(GLuint,GLenum,GLint*);void glGetProgramInfoLog(GLuint,GLsizei,GLsizei*,GLchar*);void glDeleteProgram(GLuint);void glUseProgram(GLuint);GLint glGetAttribLocation(GLuint,const GLchar*);GLint glGetUniformLocation(GLuint,const GLchar*);
void glUniformMatrix4fv(GLint,GLsizei,GLboolean,const GLfloat*);void glUniform1i(GLint,GLint);void glUniform4f(GLint,GLfloat,GLfloat,GLfloat,GLfloat);
void glGenBuffers(GLsizei,GLuint*);void glDeleteBuffers(GLsizei,const GLuint*);void glBindBuffer(GLenum,GLuint);void glBufferData(GLenum,GLsizeiptr,const void*,GLenum);void glVertexAttribPointer(GLuint,GLint,GLenum,GLboolean,GLsizei,const void*);void glEnableVertexAttribArray(GLuint);void glDisableVertexAttribArray(GLuint);
void glDrawElements(GLenum,GLsizei,GLenum,const void*);void glGenTextures(GLsizei,GLuint*);void glDeleteTextures(GLsizei,const GLuint*);void glActiveTexture(GLenum);void glBindTexture(GLenum,GLuint);void glTexParameteri(GLenum,GLenum,GLint);void glTexImage2D(GLenum,GLint,GLint,GLsizei,GLsizei,GLint,GLenum,GLenum,const void*);
void glClearColor(GLfloat,GLfloat,GLfloat,GLfloat);void glClearDepthf(GLfloat);void glClear(GLbitfield);void glDepthFunc(GLenum);void glDepthMask(GLboolean);void glReadPixels(GLint,GLint,GLsizei,GLsizei,GLenum,GLenum,void*);
void glEnable(GLenum);void glDisable(GLenum);void glBlendFunc(GLenum,GLenum);void glScissor(GLint,GLint,GLsizei,GLsizei);void glFrontFace(GLenum);void glCullFace(GLenum);void glFinish();
void glShaderSource(GLuint,GLsizei,const GLchar*const*,const GLint*);void glCompileShader(GLuint);void glShaderBinary(GLsizei,const GLuint*,GLenum,const void*,GLsizei);
}
