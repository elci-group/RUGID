#pragma once
// Host GLES2-only shader experiment. PS4's admitted built-in presentation
// shader does not contain this fragment program.
#ifndef POLLO_PS4
struct GpuLens {
 GLuint program=0,texture=0,fbo=0;
 GLint vertex=-1,size=-1,seed=-1;
 int width=0,height=0;
 bool enabled=false;
 static GLuint compile(GLenum kind,const char*src){
   GLuint sh=glCreateShader(kind);
   glShaderSource(sh,1,&src,nullptr);glCompileShader(sh);
   GLint ok=0;glGetShaderiv(sh,GL_COMPILE_STATUS,&ok);
   if(!ok){char why[768]{};glGetShaderInfoLog(sh,sizeof why,nullptr,why);fprintf(stderr,"GPU lens shader: %s\n",why);glDeleteShader(sh);return 0;}
   return sh;
 }
 bool init(){
   const char*vs="attribute vec4 a_vertex; varying highp vec2 uv; void main(){uv=a_vertex.zw;gl_Position=vec4(uv*2.0-1.0,0.0,1.0);}";
   const char*fs=R"GLSL(
      precision highp float;
      varying highp vec2 uv;
      uniform sampler2D scene;
      uniform vec2 size;
      uniform float seed;
      void main(){
        vec4 c=texture2D(scene,uv);
        if(c.a>0.5){gl_FragColor=vec4(c.rgb,1.0);return;}
        vec2 pixel=floor(gl_FragCoord.xy);
        vec2 q=(pixel-size*0.5)/(size*0.5);
        float k=1.0-0.203*dot(q,q);
        // Deterministic GPU white grain; not a bit-exact port of CPU PRNG.
        float noise=(fract(sin(dot(pixel+vec2(seed,seed*0.371),vec2(12.9898,78.233)))*43758.5453)-0.5)*3.25;
        gl_FragColor=vec4(floor(clamp(c.rgb*255.0*k+noise,0.0,255.0))/255.0,1.0);
      }
   )GLSL";
   GLuint a=compile(GL_VERTEX_SHADER,vs),b=compile(GL_FRAGMENT_SHADER,fs);
   if(!a||!b){if(a)glDeleteShader(a);if(b)glDeleteShader(b);return false;}
   program=glCreateProgram();glAttachShader(program,a);glAttachShader(program,b);glLinkProgram(program);
   glDeleteShader(a);glDeleteShader(b);
   GLint ok=0;glGetProgramiv(program,GL_LINK_STATUS,&ok);
   if(!ok)return false;
   vertex=glGetAttribLocation(program,"a_vertex");size=glGetUniformLocation(program,"size");seed=glGetUniformLocation(program,"seed");
   if(vertex<0||size<0||seed<0)return false;
   glUseProgram(program);glUniform1i(glGetUniformLocation(program,"scene"),0);
   glGenTextures(1,&texture);glGenFramebuffers(1,&fbo);
   if(texture==0||fbo==0)return false;
   glBindTexture(GL_TEXTURE_2D,texture);
   glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
   glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
   enabled=glGetError()==GL_NO_ERROR;return enabled;
 }
 bool prepare(int w,int h){
   if(!enabled)return false;
   if(width==w&&height==h)return true;
   glBindTexture(GL_TEXTURE_2D,texture);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
   glBindFramebuffer(GL_FRAMEBUFFER,fbo);glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,texture,0);
   const bool complete=glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE;
   glBindFramebuffer(GL_FRAMEBUFFER,0);
   const bool clean=glGetError()==GL_NO_ERROR;
   if(!(complete&&clean)){
     glDeleteFramebuffers(1,&fbo);glDeleteTextures(1,&texture);fbo=texture=0;
     enabled=false;width=height=0;return false;
   }
   width=w;height=h;return true;
 }
 void apply(GLuint source,const float*quad,float noiseSeed){
   glBindFramebuffer(GL_FRAMEBUFFER,fbo);glViewport(0,0,width,height);
   glUseProgram(program);glUniform2f(size,float(width),float(height));glUniform1f(seed,noiseSeed);
   glBindTexture(GL_TEXTURE_2D,source);
   // One source texel per destination pixel. Never interpolate coverage.
   glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
   glEnableVertexAttribArray(vertex);glVertexAttribPointer(vertex,4,GL_FLOAT,GL_FALSE,16,quad);glDrawArrays(GL_TRIANGLES,0,6);
   glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
   glBindFramebuffer(GL_FRAMEBUFFER,0);
 }
 size_t bytes()const{return size_t(width)*height*4;}
};
#endif
