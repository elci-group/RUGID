#pragma once
#include <map>
#include <tuple>
// RUGID Tough live backend. All GL calls go through the owning context's
// supplied API. No OS/SDK library or shader sources are guessed on PS4.
#define TEEF_TOUGH_GL(X) \
 X(glGetIntegerv) X(glGetBooleanv) X(glGetError) X(glCreateShader) \
 X(glGetShaderiv) X(glGetShaderInfoLog) X(glDeleteShader) X(glCreateProgram) X(glAttachShader) X(glBindAttribLocation) \
 X(glLinkProgram) X(glGetProgramiv) X(glGetProgramInfoLog) X(glDeleteProgram) X(glUseProgram) X(glGetUniformLocation) \
 X(glUniform1f) X(glUniform1i) X(glUniform3f) X(glUniform4f) X(glGenBuffers) X(glBindBuffer) X(glDeleteBuffers) \
 X(glBufferData) X(glGenTextures) X(glDeleteTextures) X(glActiveTexture) X(glBindTexture) X(glTexParameteri) X(glTexImage2D) \
 X(glEnable) X(glDisable) X(glBlendFunc) X(glDepthFunc) X(glDepthMask) X(glClearDepthf) X(glClear) X(glClearColor) X(glViewport) \
 X(glVertexAttribPointer) X(glEnableVertexAttribArray) X(glDisableVertexAttribArray) X(glDrawArrays) X(glDrawElements)
#define TEEF_TOUGH_SHADER_GL(X) X(glGetString) X(glShaderSource) X(glCompileShader) X(glShaderBinary)
#include "texmat.hpp"
namespace rugid_tough {
struct WorldGL {
#define ENTRY(n) decltype(&::n) n=nullptr;
 TEEF_TOUGH_GL(ENTRY)
 TEEF_TOUGH_SHADER_GL(ENTRY) // optional; no source compiler assumed on target
#undef ENTRY
 bool available()const{
#define CHECK(n) if(!n)return false;
 TEEF_TOUGH_GL(CHECK)
#undef CHECK
 return true;
 }
};
struct ToughWorld {
 // On the single graphics thread, retained cells are immutable once published.
 // ES2 driver-owned buffers are requested residency, not physical VRAM counters.
 struct Geometry{
    std::array<GLuint,SurfaceKinds> gpu{};
    std::array<GLsizei,SurfaceKinds> size{};
    size_t bytes=0;
 };
 struct ModelBuffer{
    std::shared_ptr<const Mesh> mesh;
    uint8_t paint=0;GLuint vbo=0,ibo=0;GLsizei indices=0;size_t bytes=0;uint64_t used=0;
 };
 std::array<ModelBuffer,128> models{};
 size_t modelBytes=0;
 struct Cell{WorldCell key{};Geometry geo{};GLuint roadLight=0;int lightX=0,lightZ=0;uint64_t used=0;bool valid=false;};
 WorldGL gl{};
 std::array<Cell,3> cells{};
 std::array<Geometry,3> dynamic{};
 std::array<GLuint,SurfaceKinds> texture{};
 size_t texBytes=0;
 GLuint program=0,sky=0,landBank=0,landGrid=0;
 GLint locLandBank=-1,locLandGrid=-1,locScene=-1,locDistrictABI=-1;
 GLint maxPageWidth=0;
 GLuint texmatTex=0;
 GLint locRegionalLight=-1,locRegionalCfg=-1,locCrushEnd=-1,locCrushSide=-1;
 bool regionalLightActive=false;
 size_t regionalLightUpload=0;
 GLint locTexmat=-1,locTexmatOn=-1,locTexmatLight=-1;
 bool texmatTried=false,texmatEnabled=true,texmatActive=false;
 size_t texmatBytes=0,texmatUpload=0,texmatTiles=0;
 V texmatLight{-.25f,.39f,-.28f};
 uint64_t serial=0;
 bool ready=false;
 GLint locEye=-1,locRight=-1,locUp=-1,locForward=-1,locProj=-1,locFog=-1,locMode=-1,locSky=-1,locTex=-1,locInst=-1,locOrigin=-1,locOrient=-1;
 WorldTelemetry stats{};
 int pixelW=0,pixelH=0;
 GLuint makeShader(GLenum kind,const char*source){
    GLuint s=gl.glCreateShader(kind);if(!s)return 0;
    gl.glShaderSource(s,1,&source,nullptr);gl.glCompileShader(s);
    GLint ok=0;gl.glGetShaderiv(s,GL_COMPILE_STATUS,&ok);
    if(ok)return s;
    char log[256]{};gl.glGetShaderInfoLog(s,sizeof log,nullptr,log);
    fprintf(stderr,"Tough world shader unavailable: %s\n",log);gl.glDeleteShader(s);return 0;
 }
 GLuint makeTargetShader(GLenum kind){
#ifdef POLLO_PS4
    if(!gl.glShaderBinary)return 0;
    const char* path=kind==GL_VERTEX_SHADER?TEEF_MAP_FILE("tough-e20.vertex"):TEEF_MAP_FILE("tough-e20.fragment");
    FILE* in=fopen(path,"rb");if(!in)return 0;
    unsigned char h[16]{};
    const auto le=[](const unsigned char* p){return unsigned(p[0])|unsigned(p[1])<<8|unsigned(p[2])<<16|unsigned(p[3])<<24;};
    if(fread(h,1,sizeof h,in)!=sizeof h||memcmp(h,"TGFXBIN3",8)){fclose(in);return 0;}
    const auto bin=le(h+8),size=le(h+12);
    GLint count=0;gl.glGetIntegerv(GL_NUM_SHADER_BINARY_FORMATS,&count);
    if(!size||size>256u*1024||count<=0||count>32){fclose(in);return 0;}
    GLint formats[32]{};gl.glGetIntegerv(GL_SHADER_BINARY_FORMATS,formats);
    if(std::find(formats,formats+count,GLint(bin))==formats+count){fclose(in);return 0;}
    std::vector<unsigned char> data(size);
    const bool read=fread(data.data(),1,size,in)==size&&fgetc(in)==EOF&&!ferror(in);
    fclose(in);if(!read)return 0;
    GLuint shader=gl.glCreateShader(kind);if(!shader)return 0;
    gl.glShaderBinary(1,&shader,GLenum(bin),data.data(),GLsizei(size));
    GLint ok=0;gl.glGetShaderiv(shader,GL_COMPILE_STATUS,&ok);
    if(ok&&gl.glGetError()==GL_NO_ERROR)return shader;
    gl.glDeleteShader(shader);
#else
    (void)kind;
#endif
    return 0;
 }
 bool init(WorldGL api){
    gl=api;if(!gl.available())return false;
    GLint depth=0,maxTex=0;GLboolean compiler=GL_FALSE;
    gl.glGetIntegerv(GL_DEPTH_BITS,&depth);gl.glGetIntegerv(GL_MAX_TEXTURE_SIZE,&maxTex);
    gl.glGetBooleanv(GL_SHADER_COMPILER,&compiler);
    maxPageWidth=maxTex;
    if(depth<24||maxTex<1024||gl.glGetError()!=GL_NO_ERROR){fprintf(stderr,"Tough needs depth24 and 1024-pixel pages (depth=%d maxTexture=%d)\n",depth,maxTex);return false;}
    const char* v=R"(
attribute vec3 aP; attribute vec2 aUV; attribute vec3 aColour; attribute float aLod;
uniform vec3 eye,rAxis,uAxis,fAxis;
uniform vec4 pr; uniform highp int mode,instance;
uniform vec3 instanceOrigin,orient;
uniform vec4 crushEnd,crushSide;
vec3 deformCar(vec3 p){
   float halfW=max(.55,crushSide.z),halfL=max(1.30,crushSide.w);
   float zn=p.z/halfL,xn=abs(p.x)/halfW;
   float y=smoothstep(.14,.39,p.y)*(1.0-smoothstep(1.05,1.45,p.y));
   float left=step(0.,p.x);
   float tip=smoothstep(.52,.94,abs(zn))*smoothstep(0.,.24,abs(p.x))*y;
   float side=smoothstep(.69,.99,xn)*(1.0-smoothstep(.34,.52,abs(zn)))*y;
   float a=(zn>=0.?mix(crushEnd.x,crushEnd.y,left):mix(crushEnd.z,crushEnd.w,left))*tip;
   float b=mix(crushSide.x,crushSide.y,left)*side;
   return p+vec3((left<.5?1.:-1.)*b+a*.15*sin(p.z*11.+p.x*8.),
          a*.27*sin(p.x*24.+p.z*7.)+b*.17*sin(p.z*17.+p.y*7.),
          (zn>=0.?-1.:1.)*a);
}
varying highp vec3 rgb; varying highp vec2 uv;
varying highp float d,lod;
#ifdef TEEF_ROAD_LIGHT
varying highp vec2 roadP;
#endif
#ifdef TEEF_TEXMAT_TBN
varying highp vec3 texmatP;
#endif
void main(){
 rgb=aColour; uv=aUV; lod=aLod;
 vec3 P=aP;
 if(instance!=0){
    vec3 side=vec3(-orient.z,0.0,orient.x);
    float eligible=step(1.5,aLod);
    vec3 P0=aP;
    if(eligible>.5&&dot(crushEnd,crushEnd)+dot(crushSide.xy,crushSide.xy)>1.e-10)P0=deformCar(P0);
    P=instanceOrigin+side*P0.x+vec3(0.0,P0.y,0.0)+orient*P0.z;
    vec3 n=normalize(side*aUV.x+vec3(0.0,aUV.y,0.0)+orient*(aLod-eligible*3.0));
    rgb*=clamp(.87+dot(n,vec3(-.25,.39,-.28))*.41,.49,1.0);
 }
 #ifdef TEEF_TEXMAT_TBN
 texmatP=P;
 #endif
 #ifdef TEEF_ROAD_LIGHT
 roadP=P.xz;
 #endif
 vec3 x=P-eye;
 float z=dot(x,fAxis); d=z;
 if(mode<0)gl_Position=vec4(aP.xy,0.0,1.0);
 else {
   float bias=(mode==0&&instance==0)?max(0.0,-aLod):0.0;
   gl_Position=vec4(dot(x,rAxis)*pr.x,dot(x,uAxis)*pr.y,z*(pr.z+bias)+pr.w,z);
 }
}
)";
    const char* f=R"(
#ifdef TEEF_TEXMAT_TBN
#extension GL_OES_standard_derivatives : enable
#endif
precision highp float;
varying highp vec3 rgb;
varying highp vec2 uv;
varying highp float d,lod;
#ifdef TEEF_ROAD_LIGHT
varying highp vec2 roadP;
#endif
uniform vec4 fog;
uniform vec3 sky;
uniform highp int mode,districtABI;
uniform sampler2D material,landBank,landGrid;
uniform vec3 scene;
#ifdef TEEF_ROAD_LIGHT
uniform sampler2D regionalLight;
uniform vec4 regionalCfg;
#endif
#ifdef TEEF_TEXMAT_TBN
varying highp vec3 texmatP;
uniform sampler2D texmatBank;
uniform highp int texmatOn;
uniform highp vec3 texmatLight,eye;
vec4 texmatSample(float tileID,vec2 coord,float mip){
 float n=64.0*exp2(-mip);
 vec2 base=vec2(mod(tileID,4.0)*128.0,floor(tileID/4.0)*64.0);
 vec2 p=mod(floor(coord*n),n)+vec2(128.0-2.0*n,0.0);
 return texture2D(texmatBank,(base+p+0.5)/vec2(512.0,1088.0));
}
vec3 texmatResponse(vec3 base,float tileID,vec2 tu){
 // Evaluated with fixed-function triangle interpolation and explicit UV
 // footprint. No microgeometry, camera-position albedo bake or CPU ray path.
 vec3 dx=dFdx(texmatP),dy=dFdy(texmatP);
 vec2 ux=dFdx(tu),uy=dFdy(tu);
 float area=ux.x*uy.y-ux.y*uy.x;
 vec3 nr=cross(dx,dy);
 if(dot(nr,nr)<1.e-15||abs(area)<1.e-13)return base;
 vec3 n=normalize(nr),v=normalize(eye-texmatP),l=normalize(texmatLight);
 if(dot(n,v)<0.0)n=-n;
 vec3 t=(dx*uy.y-dy*ux.y)/area; t-=n*dot(t,n);
 if(dot(t,t)<1.e-13)return base;
 t=normalize(t);
 vec3 bv=(dy*ux.x-dx*uy.x)/area,b=normalize(cross(n,t));
 if(dot(b,bv)<0.0)b=-b;
 float rho=max(dot(ux,ux),dot(uy,uy))*4096.0;
 float m=clamp(floor(log2(max(rho,1.0))*.5),0.0,6.0);
 vec4 sample0=texmatSample(tileID,tu,m);
 if(all(equal(floor(sample0*255.0+.5),vec4(128.0,128.0,255.0,255.0))))return base;
 vec2 xy=(sample0.rg*255.0-128.0)/127.0;
 float xy2=min(dot(xy,xy),1.0);
 vec3 nn=normalize(t*xy.x+b*xy.y+n*sqrt(max(.015,1.0-xy2)));
 float geo=clamp(dot(n,l),0.0,1.0),detail=clamp(dot(nn,l),0.0,1.0);
 float cavity=clamp(sample0.a,0.0,1.0);
 float smoothness=1.0-sample0.b;
 vec3 h=normalize(l+v+vec3(.000001,0.0,0.0));
 float specPower=mix(4.0,45.0,smoothness);
 float specDelta=pow(max(0.0,dot(nn,h)),specPower)-pow(max(0.0,dot(n,h)),specPower);
 // Modulate existing shaded RGB only. No additive emitter; zero stays zero.
 float gain=clamp((1.0+.85*(detail-geo)+smoothness*smoothness*.18*specDelta*geo)*
                        mix(.65,1.0,cavity),.52,1.55);
 return base*gain;
}
#endif
float tile(vec2 p){
 vec2 a=clamp(p,vec2(0.0),vec2(4095.0,5631.0));
 float b=floor(texture2D(landGrid,(vec2(floor(a.x*0.5)+mod(a.y,2.0)*2048.0,floor(a.y*0.5))+0.5)/vec2(4096.0,2816.0)).r*255.0+0.5);
 return mod(floor(b/(mod(a.x,2.0)>0.5?16.0:1.0)),16.0);
}
float visual(vec2 uv){
 vec2 xy=max(2.0*uv,vec2(0.0));
 vec2 a=floor(xy),off=fract(xy)-0.5;
 float c=tile(a);
 if(abs(off.x)+abs(off.y)<=0.5||(c>=7.0&&c<=9.0)||any(lessThan(a,vec2(2.0)))||any(greaterThanEqual(a,vec2(4094.0,5630.0))))return c;
 vec2 dx=vec2(sign(off.x),0.0),dy=vec2(0.0,sign(off.y));
 float n=tile(a+dx);
 return n!=c&&n==tile(a+dy)&&n==tile(a+dx+dy)?n:c;
}
vec4 groundSample(float id,vec2 uv,float m){
 float base=id>=6.0?512.0:1024.0;
 float n=base*exp2(-m);
 vec2 origin=id>=6.0?vec2(3072.0+mod(id-6.0,2.0)*512.0,floor((id-6.0)*0.5)*768.0):
                      vec2(mod(id,3.0)*1024.0,floor(id/3.0)*1536.0);
 vec2 q=uv*n;
 vec2 at=mod(sign(q)*floor(abs(q)),n);
 if(m>0.0)at+=vec2(base-2.0*n,base);
 return texture2D(landBank,(origin+at+0.5)/vec2(4096.0,3072.0));
}
bool shallow(vec2 p){
 return (p.x>=1225.0&&p.x<1242.0&&p.y>=1746.0&&p.y<1755.0)||
 (p.x>=1149.5&&p.x<1155.5&&p.y>=1296.0&&p.y<1317.0)||
 (p.x>=903.0&&p.x<919.0&&p.y>=2019.5&&p.y<2025.5)||
 (p.x>=1415.5&&p.x<1421.5&&p.y>=1126.0&&p.y<1139.0);
}
void main(){
 if(mode<0){
   float r=clamp((gl_FragCoord.y-sky.x)*sky.y+sky.z,0.0,1.0);
   gl_FragColor=vec4(floor(mix(fog.rgb,(scene.x>0.5?vec3(3.0,7.0,19.0):vec3(23.0,40.0,66.0)),clamp(r*(scene.x>0.5?2.52:2.6),0.0,1.0)))/255.0,1.0);
   return;
 }
 if(mode==23){
    float jitter=fract(sin(floor(gl_FragCoord.y)*12.9898)*43758.5453);
    vec2 p=uv;
    if(lod>.5)p.x-=.35*(jitter-.5);
    float q=dot(p,p);
    if(q>1.0)discard;
    float v=(1.0-q)*(1.0-q)/(1.0+38.0*q);
    if(lod>.5)v*=mix(.2,1.0,jitter)*(1.0-p.y*p.y);
    gl_FragColor=vec4(clamp(rgb*v/255.0,0.0,1.0),1.0);return;
 }
 if(mode==22){
   vec2 p=2.0*uv-1.0;
   float a=max(0.0,1.0-dot(p,p));
   gl_FragColor=vec4(0.0,0.0,0.0,clamp(rgb.r*a*a,0.0,1.0));return;
 }
 float mm=clamp(floor(log2(max(1.0,lod*d*fog.w))),0.0,6.0);
 vec3 c=rgb;
 #ifdef TEEF_TEXMAT_TBN
 float texmatID=-1.0;
 vec2 texmatUv=uv;
 vec3 texmatAccent=vec3(0.0);
 #endif
 if(mode==21){
   float id=visual(uv);
   float m=id<=5.0?id:id==8.0?4.0:id==9.0?1.0:0.0;
   float sc=m==1.0?0.222222:m==0.0?0.245:0.20;
   float page=(scene.y>0.5&&id>=7.0&&id<=11.0)?id-1.0:m;
   vec4 gs=groundSample(page,uv*sc,mm);
   #ifdef TEEF_TEXMAT_TBN
   if(id!=6.0){texmatID=page>=6.0?page+17.0:page;texmatUv=uv*sc;}
   #endif
   float hi=gs.a*0.9945;
   vec3 diff=gs.rgb*255.0;
   if(id==2.0)diff*=vec3(0.78,0.89,0.86);
   if(id==6.0){
      float rip=groundSample(scene.y>0.5?11.0:0.0,vec2(uv.x*.083+scene.z*.0075,uv.y*.37),2.0).r;
      diff=(shallow(uv)?vec3(45.0,83.0,78.0):vec3(31.0,59.0,82.0))*(0.67+rip*0.82);
   }
   if(page==m){
      if(id==7.0)diff=diff*1.22+vec3(76.0,69.0,58.0);
      if(id==8.0)diff*=1.28;
      if(id==9.0&&mod(floor((uv.x+uv.y)*4.0),2.0)==0.0)diff*=0.57;
      if(id==10.0)diff*=vec3(1.31,0.65,0.55);
   }
   if(id!=2.0&&id!=6.0&&d<40.0){
     float wet=clamp((groundSample(4.0,uv*.034,2.0).g*255.0-148.0)*.047,0.0,1.0)*clamp((40.0-d)*.1,0.0,1.0);
     diff=diff*(1.0-.23*wet)+vec3(28.0,40.0,52.0)*(wet*clamp(.22+hi*1.35,0.0,1.0));
     hi+=wet*.48;
   }
   vec3 groundAccent=(id==2.0?vec3(0.0):vec3(7.0,10.0,12.0)*hi);
   c=diff*c*(id==6.0?.79:1.0)+groundAccent;
   #ifdef TEEF_TEXMAT_TBN
   texmatAccent=groundAccent;
   #endif
 }else if(mode>0){
   float m=clamp(floor(log2(max(1.0,lod*d*fog.w))),0.0,6.0);
   float base=mode>=74?256.0:(mode==9||(mode>=24&&mode<39)?1024.0:512.0);
   float n=base*exp2(-m);
   vec2 q=uv*n;
   vec2 pixel=mod(sign(q)*floor(abs(q)),n);
   vec4 texel=texture2D(material,(vec2(2.0*(base-n),0.0)+pixel+0.5)/vec2(2.0*base,base));
   if(mode==9)c*=0.55+texel.g*1.02;
   else if(mode==19||mode==20)c=c*(0.52+texel.r*0.6783)+vec3(9.0,8.0,7.0)*(1.0-texel.a);
   else if(mode>=24){
     int id=mode-24;
     #ifdef TEEF_TEXMAT_TBN
     // A proof-gated structural material subset. Vegetation, glass, people,
     // transparent overlays and signage are kept on the legacy path.
     if((id>=0&&id<=10&&id!=8)||(id>=15&&id<=18)||
        (id>=23&&id<=28)||id==34||id==35||id==37||id==38||
        (id>=42&&id<=56)||id==58||id==60||id==61||id==62||id==64||id==65)
       texmatID=float(id);
     #endif
     if(id==11&&texel.a<.34)discard;
     if(id>=50&&districtABI==1)c*=vec3(.52)+texel.rgb*.68;
     else if(id==41)c*=texel.rgb;
     else if(id>=39)c=c*(.52+texel.r*.6783)+vec3(9.0,8.0,7.0)*(1.0-texel.a);
     else if(id>=15)c*=vec3(.37)+texel.rgb*.8925;
     else if(id>=8&&id<=10){
       vec3 facadeEmission=texel.rgb*(255.0*texel.a*.94);
       c=c*texel.rgb*255.0+facadeEmission;
       #ifdef TEEF_TEXMAT_TBN
       texmatAccent=facadeEmission;
       #endif
     }
     else c*=texel.rgb*255.0;
   }
   else if(mode>9)c*=vec3(0.37)+texel.rgb*0.8925;
   else {
     float metal=(mode==3||mode==7||mode==8)?0.14:0.032;
     vec3 riverAccent=vec3(34.0,41.0,47.0)*((1.0-texel.a)*metal);
     c=texel.rgb*255.0*c+riverAccent;
     #ifdef TEEF_TEXMAT_TBN
     // Surface modes 1--8 bypass the generic Frame-ID mapping.
     texmatID=float(mode+41);texmatAccent=riverAccent;
     #endif
   }
 }
 #ifdef TEEF_TEXMAT_TBN
 if(texmatOn==1 && (mode==21||texmatID>=0.0)){
    // Every fragment of an active program computes derivatives in common
    // flow before masking the material; E20 art categories may vary per pixel.
    vec3 response=texmatResponse(c-texmatAccent,max(texmatID,0.0),texmatUv)+texmatAccent;
    if(texmatID>=0.0)c=response;
 }
 #endif
 #ifdef TEEF_ROAD_LIGHT
 // Multiply the original shaded/texmatted material before fog. Only road,
 // paving and explicitly flagged solid ground receive this light field.
 if(regionalCfg.w>0.5 &&
   ((mode==0&&uv.x< -8000.0)||mode==84||mode==85||mode==86||mode==88)){
    vec2 q=roadP-regionalCfg.xy;
    float edge=1.0-smoothstep(76.0,95.0,max(abs(q.x),abs(q.y)));
    float energy=texture2D(regionalLight,(q+vec2(96.5))*regionalCfg.z).r*edge;
    c*=vec3(1.0)+vec3(1.67,1.42,0.97)*energy;
 }
 #endif
 float factor=clamp((d-4.0)*0.0033,0.0,0.99);
 gl_FragColor=vec4(floor(clamp(mix(c,fog.rgb,factor),0.0,255.0))/255.0,1.0);
}
)";
    GLuint a=0,b=0;
    if(compiler&&gl.glShaderSource&&gl.glCompileShader){
       const auto* ext=gl.glGetString?(const char*)gl.glGetString(GL_EXTENSIONS):nullptr;
       GLint units=0;gl.glGetIntegerv(GL_MAX_TEXTURE_IMAGE_UNITS,&units);
       auto hasExtension=[&](const char* key){
          if(!ext)return false;
          const size_t n=strlen(key);
          for(const char* p=ext;(p=strstr(p,key));p+=n)
             if((p==ext||p[-1]==' ')&&(p[n]==0||p[n]==' '))return true;
          return false;
       };
       if(texmat::Bank::shared().enabled()&&units>=4&&maxTex>=1088&&hasExtension("GL_OES_standard_derivatives")){
          const std::string define=units>=5?
              "#define TEEF_TEXMAT_TBN 1\n#define TEEF_ROAD_LIGHT 1\n":
              "#define TEEF_TEXMAT_TBN 1\n";
          const std::string vx=define+v,fx=define+f;
          a=makeShader(GL_VERTEX_SHADER,vx.c_str());b=makeShader(GL_FRAGMENT_SHADER,fx.c_str());
          if(!a||!b){if(a)gl.glDeleteShader(a);if(b)gl.glDeleteShader(b);a=b=0;}
       }
       if((!a||!b)&&units>=5){
          const std::string d="#define TEEF_ROAD_LIGHT 1\n";
          const auto vx=d+v,fx=d+f;
          a=makeShader(GL_VERTEX_SHADER,vx.c_str());b=makeShader(GL_FRAGMENT_SHADER,fx.c_str());
          if(!a||!b){if(a)gl.glDeleteShader(a);if(b)gl.glDeleteShader(b);a=b=0;}
       }
       if(!a||!b){a=makeShader(GL_VERTEX_SHADER,v);b=makeShader(GL_FRAGMENT_SHADER,f);}
    }
    if(!a||!b){
       if(a)gl.glDeleteShader(a);
       if(b)gl.glDeleteShader(b);
       // Optional blobs must have been created with the target's authorised
       // shader tooling from this exact player-owned shader ABI.
       a=makeTargetShader(GL_VERTEX_SHADER);b=makeTargetShader(GL_FRAGMENT_SHADER);
    }
    if(!a||!b){if(a)gl.glDeleteShader(a);if(b)gl.glDeleteShader(b);return false;}
    program=gl.glCreateProgram();gl.glAttachShader(program,a);gl.glAttachShader(program,b);
    gl.glBindAttribLocation(program,0,"aP");gl.glBindAttribLocation(program,1,"aUV");
    gl.glBindAttribLocation(program,2,"aColour");gl.glBindAttribLocation(program,3,"aLod");
    gl.glLinkProgram(program);gl.glDeleteShader(a);gl.glDeleteShader(b);
    GLint ok=0;gl.glGetProgramiv(program,GL_LINK_STATUS,&ok);
    if(!ok){char message[256]{};gl.glGetProgramInfoLog(program,sizeof message,nullptr,message);
       fprintf(stderr,"Tough world link unavailable: %s\n",message);return false;}
    locEye=gl.glGetUniformLocation(program,"eye");locRight=gl.glGetUniformLocation(program,"rAxis");
    locUp=gl.glGetUniformLocation(program,"uAxis");locForward=gl.glGetUniformLocation(program,"fAxis");
    locProj=gl.glGetUniformLocation(program,"pr");locFog=gl.glGetUniformLocation(program,"fog");
    locMode=gl.glGetUniformLocation(program,"mode");locSky=gl.glGetUniformLocation(program,"sky");
    locTex=gl.glGetUniformLocation(program,"material");
    locLandBank=gl.glGetUniformLocation(program,"landBank");locLandGrid=gl.glGetUniformLocation(program,"landGrid");
    locScene=gl.glGetUniformLocation(program,"scene");
    locDistrictABI=gl.glGetUniformLocation(program,"districtABI");
    locRegionalLight=gl.glGetUniformLocation(program,"regionalLight");
    locCrushEnd=gl.glGetUniformLocation(program,"crushEnd");
    locCrushSide=gl.glGetUniformLocation(program,"crushSide");
    locRegionalCfg=gl.glGetUniformLocation(program,"regionalCfg");
    locTexmat=gl.glGetUniformLocation(program,"texmatBank");
    locTexmatOn=gl.glGetUniformLocation(program,"texmatOn");
    locTexmatLight=gl.glGetUniformLocation(program,"texmatLight");
    locInst=gl.glGetUniformLocation(program,"instance");locOrigin=gl.glGetUniformLocation(program,"instanceOrigin");
    locOrient=gl.glGetUniformLocation(program,"orient");
    if(locInst<0||locOrigin<0||locOrient<0)return false;
    if(locEye<0||locRight<0||locUp<0||locForward<0||locProj<0||locFog<0||locMode<0||locSky<0||locTex<0)return false;
    const WorldVertex triangle[]={{-1,-1,0,0,0,0,0,0,0},{3,-1,0,0,0,0,0,0,0},{-1,3,0,0,0,0,0,0,0}};
    gl.glGenBuffers(1,&sky);gl.glBindBuffer(GL_ARRAY_BUFFER,sky);
    gl.glBufferData(GL_ARRAY_BUFFER,sizeof triangle,triangle,GL_STATIC_DRAW);
    gl.glBindBuffer(GL_ARRAY_BUFFER,0);
    ready=sky&&gl.glGetError()==GL_NO_ERROR;return ready;
 }
 const Cell* find(const WorldCell& k)const{
    for(const auto& a:cells)if(a.valid&&a.key==k)return &a;
    return nullptr;
 }
 void clear(Geometry& g){
    gl.glDeleteBuffers(SurfaceKinds,g.gpu.data());g={};
 }
 void shutdown(){
    if(!gl.available())return;
    ready=false;
    for(auto& a:cells){clear(a.geo);if(a.roadLight)gl.glDeleteTextures(1,&a.roadLight);a={};}
    for(auto& a:dynamic)clear(a);
    for(auto& m:models)clearModel(m);
    gl.glDeleteTextures(SurfaceKinds,texture.data());texture={};texBytes=0;
    if(texmatTex)gl.glDeleteTextures(1,&texmatTex);
    texmatTex=0;texmatBytes=texmatUpload=texmatTiles=0;texmatTried=texmatActive=false;
    if(landBank)gl.glDeleteTextures(1,&landBank);
    if(landGrid)gl.glDeleteTextures(1,&landGrid);
    landBank=landGrid=0;
    if(sky)gl.glDeleteBuffers(1,&sky);
    if(program)gl.glDeleteProgram(program);
    sky=program=0;
 }
 bool send(Geometry& g,const WorldPacket& p,bool fixed,bool e20=false){
    if(p.invalid||p.bytes()>(fixed?StaticLimit:e20?E20DynamicLimit:DynamicLimit))return false;
    g.bytes=0;
    for(int m=0;m<SurfaceKinds;++m){
       const auto& list=p.pages[m];g.size[m]=GLsizei(list.size());
       if(list.empty()){
          if(g.gpu[m]){gl.glDeleteBuffers(1,&g.gpu[m]);g.gpu[m]=0;}
          continue;
       }
       if(!g.gpu[m])gl.glGenBuffers(1,&g.gpu[m]);
       if(!g.gpu[m])return false;
       const auto n=list.size()*sizeof(WorldVertex);
       gl.glBindBuffer(GL_ARRAY_BUFFER,g.gpu[m]);
       gl.glBufferData(GL_ARRAY_BUFFER,GLsizeiptr(n),list.data(),fixed?GL_STATIC_DRAW:GL_STREAM_DRAW);
       stats.geometryUpload+=n;g.bytes+=n;
       if(gl.glGetError()!=GL_NO_ERROR)return false;
    }
    return true;
 }
 bool material(Frame& f,int m){
    if(m<0||m>=SurfaceKinds)return false;
    if(m==0||m==E20Ground||m==E20Shadow||m==E20Effect||texture[m])return true;
    if(m<BaseCloth&&!f.useRiverMaterials)return false;
    const bool general=m>=E20Start;
    if(!general&&(m>=FirstCharacter?!f.useCharacterArt:(m>BaseCloth&&!f.useExtra)))return false;
    const int id=general?m-E20Start:m<BaseCloth?Frame::riverFirst+m-1:m==BaseCloth?6:OutfitSheets[m-BaseCloth-1];
    const int H=id>=DistrictFirst?DistrictSize:id<Frame::extraFirst?1024:Frame::extraSize,W=2*H;
    if(texBytes+texmatBytes+size_t(W)*H*sizeof(U)>WorldMaterialLimit)return false;
    if(W>maxPageWidth||Frame::extraSize!=512)return false;
    std::vector<U> page(W*H,0);
    for(int l=0;l<7;l++){
       int n=H>>l,dx=W-2*n;
       if(f.art[id][l].size()!=size_t(n*n))return false;
       for(int y=0;y<n;y++)memcpy(page.data()+y*W+dx,f.art[id][l].data()+y*n,n*sizeof(U));
    }
    gl.glGenTextures(1,&texture[m]);if(!texture[m])return false;
    gl.glBindTexture(GL_TEXTURE_2D,texture[m]);gl.glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    gl.glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    gl.glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);gl.glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    gl.glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,W,H,0,GL_RGBA,GL_UNSIGNED_BYTE,page.data());
    if(gl.glGetError()!=GL_NO_ERROR){gl.glDeleteTextures(1,&texture[m]);texture[m]=0;return false;}
    texBytes+=page.size()*sizeof(U);stats.materialUpload+=page.size()*sizeof(U);return true;
 }
 bool upload2D(GLuint& target,int w,int h,GLenum format,const void* bytes){
    gl.glGenTextures(1,&target);if(!target)return false;
    gl.glBindTexture(GL_TEXTURE_2D,target);
    gl.glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    gl.glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    gl.glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    gl.glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    gl.glTexImage2D(GL_TEXTURE_2D,0,format,w,h,0,format,GL_UNSIGNED_BYTE,bytes);
    if(gl.glGetError()==GL_NO_ERROR)return true;
    gl.glDeleteTextures(1,&target);target=0;return false;
 }
 bool texmatAtlas(){
    if(locTexmat<0||locTexmatOn<0||locTexmatLight<0)return false;
    if(texmatTried)return texmatTex!=0;
    texmatTried=true;
    constexpr int W=512,H=1088,S=64,N=66;
    constexpr size_t bytes=size_t(W)*H*4;
    // No per-frame work; preserve pre-existing material memory contract.
    if(maxPageWidth<H||texBytes+bytes>WorldMaterialLimit)return false;
    const auto& bank=texmat::Bank::shared();
    if(!bank.enabled())return false;
    std::vector<uint8_t> raw(bytes,0);
    for(size_t i=0;i<raw.size();i+=4){
       raw[i]=raw[i+1]=128;raw[i+2]=raw[i+3]=255;
    }
    size_t tiles=0;
    for(unsigned id=0;id<N;id++){
       if(!bank.tile(id))continue;
       ++tiles;
       const int baseX=int(id%4)*128,baseY=int(id/4)*S;
       for(int n=S,mip=0;n;n>>=1,++mip){
          const uint8_t* level=bank.tile(id,mip);
          // Exact same cooked mip bytes as the CPU TexMat sampler. An
          // incomplete tile family cannot be exposed as a material.
          if(!level)return false;
          const int x=baseX+2*(S-n);
          for(int y=0;y<n;y++)memcpy(raw.data()+(size_t(baseY+y)*W+x)*4,
                                      level+size_t(y)*n*4,n*4);
       }
    }
    if(!tiles)return false;
    gl.glActiveTexture(GL_TEXTURE3);
    const bool accepted=upload2D(texmatTex,W,H,GL_RGBA,raw.data());
    gl.glActiveTexture(GL_TEXTURE0);
    if(!accepted)return false;
    texmatBytes=texmatUpload=bytes;texmatTiles=tiles;
    return true;
 }
 bool e20Land(Frame& f){
    if(landBank&&landGrid)return true;
    constexpr int W=4096,H=3072;
    constexpr size_t bytes=size_t(W)*H*4+size_t(MW)*MH*2;
    if(maxPageWidth<W||texBytes+bytes>WorldMaterialLimit||f.w.surface.size()!=size_t(MW)*MH*2)return false;
    std::vector<U> page(size_t(W)*H);
    const int count=f.useExtra?12:6;
    for(int m=0;m<count;m++){
       const int id=m<6?m:m==11?22:m+17;
       const int base=m<6?1024:512;
       int x=m<6?(m%3)*1024:3072+((m-6)%2)*512;
       int y=m<6?(m/3)*1536:((m-6)/2)*768;
       for(int l=0;l<7;l++){
          const int n=base>>l;
          if(f.art[id][l].size()!=size_t(n)*n)return false;
          const int px=x+(l?base-2*n:0),py=y+(l?base:0);
          for(int row=0;row<n;row++)memcpy(page.data()+size_t(py+row)*W+px,f.art[id][l].data()+size_t(row)*n,size_t(n)*4);
       }
    }
    if(!upload2D(landBank,W,H,GL_RGBA,page.data()))return false;
    if(!upload2D(landGrid,MW*2,MH,GL_LUMINANCE,f.w.surface.data())){
      gl.glDeleteTextures(1,&landBank);landBank=0;return false;
    }
    texBytes+=bytes;stats.materialUpload+=bytes;return true;
 }
 void vertex(GLuint buffer){
    gl.glBindBuffer(GL_ARRAY_BUFFER,buffer);
    gl.glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(WorldVertex),nullptr);
    gl.glVertexAttribPointer(1,2,GL_FLOAT,GL_FALSE,sizeof(WorldVertex),reinterpret_cast<void*>(offsetof(WorldVertex,u)));
    gl.glVertexAttribPointer(2,3,GL_FLOAT,GL_FALSE,sizeof(WorldVertex),reinterpret_cast<void*>(offsetof(WorldVertex,r)));
    gl.glVertexAttribPointer(3,1,GL_FLOAT,GL_FALSE,sizeof(WorldVertex),reinterpret_cast<void*>(offsetof(WorldVertex,lod)));
 }
 void paint(const Geometry& geo,int pass=0){
    for(int m=0;m<SurfaceKinds;m++)if(geo.size[m]&&((m==E20Shadow?1:m==E20Effect?2:0)==pass)){
       gl.glUniform1i(locMode,m);
       if(m&&m!=E20Ground&&m!=E20Shadow&&m!=E20Effect)gl.glBindTexture(GL_TEXTURE_2D,texture[m]);
       vertex(geo.gpu[m]);gl.glDrawArrays(GL_TRIANGLES,0,geo.size[m]);
       stats.draws++;stats.triangles+=size_t(geo.size[m])/3;
    }
 }
 void clearModel(ModelBuffer& m){
    if(m.vbo)gl.glDeleteBuffers(1,&m.vbo);
    if(m.ibo)gl.glDeleteBuffers(1,&m.ibo);
    modelBytes-=m.bytes;m={};
 }
 ModelBuffer* prepareModel(const WorldInstance& i){
    for(auto& m:models)if(m.mesh==i.mesh&&m.paint==i.paint&&m.vbo){m.used=serial;return &m;}
    if(!i.mesh)return nullptr;
    using Key=std::tuple<uint16_t,uint8_t,int,int,int>;
    std::map<Key,uint16_t> ids;
    std::vector<WorldVertex> v;std::vector<uint16_t> index;
    v.reserve(i.mesh->vertices.size());index.reserve(i.mesh->triangles.size()*3);
    auto point=[&](uint16_t j){const auto& p=i.mesh->vertices[j];return V{p.x,p.y,p.z};};
    for(auto tri:i.mesh->triangles){
       const auto a=point(tri.a),b=point(tri.b),c=point(tri.c);
       const auto n=cross(b-a,c-a).normal();const auto rgb=i.palette[tri.material];
       const int x=int(roundf(n.x*4096)),y=int(roundf(n.y*4096)),z=int(roundf(n.z*4096));
       for(auto j:{tri.a,tri.b,tri.c}){
          const Key k{j,tri.material,x,y,z};
          auto p=ids.emplace(k,uint16_t(v.size()));
          if(p.second){const auto q=point(j);v.push_back({q.x,q.y,q.z,n.x,n.y,rgb[0],rgb[1],rgb[2],n.z+(locCrushEnd>=0&&tri.material<=2?3.f:0.f)});}
          index.push_back(p.first->second);
       }
    }
    const size_t bytes=v.size()*sizeof(WorldVertex)+index.size()*sizeof(uint16_t);
    if(!bytes||bytes>VehicleWorldLimit)return nullptr;
    auto victim=[&]()->ModelBuffer*{
       auto* least=static_cast<ModelBuffer*>(nullptr);
       for(auto& m:models)if(m.used!=serial&&(!least||m.used<least->used))least=&m;
       return least;
    };
    auto* slot=victim();if(!slot)return nullptr;
    // Validate and upload a complete destination before publishing its mesh.
    // Keep enough budget for old + new while a replacement is staged.
    while(modelBytes+bytes>VehicleWorldLimit){
       auto* old=victim();if(!old||!old->vbo){
          old=nullptr;
          for(auto& m:models)if(m.vbo&&m.used!=serial&&(!old||m.used<old->used))old=&m;
          if(!old)return nullptr;
       }
       clearModel(*old);
    }
    GLuint b[2]{};gl.glGenBuffers(2,b);
    gl.glBindBuffer(GL_ARRAY_BUFFER,b[0]);
    gl.glBufferData(GL_ARRAY_BUFFER,GLsizeiptr(v.size()*sizeof(WorldVertex)),v.data(),GL_STATIC_DRAW);
    gl.glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,b[1]);
    gl.glBufferData(GL_ELEMENT_ARRAY_BUFFER,GLsizeiptr(index.size()*sizeof(uint16_t)),index.data(),GL_STATIC_DRAW);
    if(!b[0]||!b[1]||gl.glGetError()!=GL_NO_ERROR){gl.glDeleteBuffers(2,b);return nullptr;}
    clearModel(*slot);
    *slot={i.mesh,i.paint,b[0],b[1],GLsizei(index.size()),bytes,serial};
    modelBytes+=bytes;stats.modelUpload+=bytes;return slot;
 }
 bool cars(const std::vector<WorldInstance>& I){
    gl.glUniform1i(locInst,1);gl.glUniform1i(locMode,0);
    for(const auto& i:I){
       const auto* model=prepareModel(i);if(!model)return false;
       gl.glUniform3f(locOrigin,i.x,i.y,i.z);gl.glUniform3f(locOrient,i.fx,0,i.fz);
       if(locCrushEnd>=0&&locCrushSide>=0){
          gl.glUniform4f(locCrushEnd,i.crush[0],i.crush[1],i.crush[2],i.crush[3]);
          gl.glUniform4f(locCrushSide,i.crush[4],i.crush[5],i.halfWidth,i.halfLength);
       }
       vertex(model->vbo);gl.glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,model->ibo);
       gl.glDrawElements(GL_TRIANGLES,model->indices,GL_UNSIGNED_SHORT,nullptr);
       stats.modelDraws++;stats.draws++;stats.triangles+=model->indices/3;
    }
    stats.modelBytes=modelBytes;
    gl.glUniform1i(locInst,0);gl.glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,0);
    return true;
 }
 bool draw(Frame& f,const WorldPlan& p,int w,int h){
    stats={};texmatActive=regionalLightActive=false;texmatUpload=regionalLightUpload=0;if(!ready||f.width!=w||f.height!=h||f.toughDynamic.invalid||f.toughStatic.invalid)return false;
    ++serial;Cell* cell=nullptr;
    for(auto& a:cells)if(a.valid&&a.key==p.cell){cell=&a;break;}
    if(!p.e20&&!cell){
       if(!p.buildStatic||!f.toughStatic.count)return false;
       auto& a=*std::min_element(cells.begin(),cells.end(),[](const Cell& x,const Cell& y){return x.used<y.used;});
       // CPU geometry builds in a staging packet; old residents remain on a
       // failed upload. No entry is published until every buffer was accepted.
       Geometry staged{};
       if(!send(staged,f.toughStatic,true)){clear(staged);return false;}
       GLuint light=0;
       if(locRegionalCfg>=0&&f.regionalRoadLightPixels){
          constexpr int side=193;
          gl.glActiveTexture(GL_TEXTURE0);
          // Pack exact 8-bit radiance into RGBA rows to avoid ES2 unpack
          // alignment surprises at the odd texture dimensions.
          std::vector<uint32_t> bytes(side*side);
          for(size_t i=0;i<bytes.size();i++)bytes[i]=0xff000000u+f.regionalRoadLightPixels[i]*0x010101u;
          if(!upload2D(light,side,side,GL_RGBA,bytes.data())){clear(staged);return false;}
          gl.glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
          gl.glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
          if(gl.glGetError()!=GL_NO_ERROR){gl.glDeleteTextures(1,&light);clear(staged);return false;}
          regionalLightUpload=bytes.size()*4;
       }
       clear(a.geo);if(a.roadLight)gl.glDeleteTextures(1,&a.roadLight);
       a.geo=staged;a.key=p.cell;a.valid=true;cell=&a;a.roadLight=light;
       a.lightX=f.regionalRoadLightX;a.lightZ=f.regionalRoadLightZ;
    }else if(cell)stats.cacheHits=1;
    if(cell)cell->used=serial;
    auto& update=dynamic[serial%dynamic.size()];
    if(!send(update,f.toughDynamic,false,p.e20))return false;
    gl.glActiveTexture(GL_TEXTURE0);
    if(p.e20&&!e20Land(f))return false;
    for(int m=1;m<SurfaceKinds;m++)if(((cell&&cell->geo.size[m])||update.size[m])&&!material(f,m))return false;
    for(const auto& a:cells)stats.staticBytes+=a.geo.bytes;
    texmatActive=texmatEnabled&&f.useLuminar&&texmatAtlas();
    stats.materialBytes=texBytes+texmatBytes;
    for(const auto& a:cells)if(a.roadLight)stats.materialBytes+=193u*193u*4u;
    stats.materialUpload+=texmatUpload+regionalLightUpload;
    const V eye=f.eye-V{p.x,0,p.z};
    gl.glUseProgram(program);
    gl.glViewport(0,0,w,h);gl.glDisable(GL_BLEND);gl.glDisable(GL_SCISSOR_TEST);gl.glDisable(GL_CULL_FACE);
    gl.glEnable(GL_DEPTH_TEST);gl.glDepthMask(GL_TRUE);gl.glDepthFunc(GL_GREATER);gl.glClearDepthf(0.f);
    gl.glClearColor(0,0,0,1);gl.glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    gl.glUniform3f(locEye,eye.x,eye.y,eye.z);
    gl.glUniform3f(locRight,f.right.x,f.right.y,f.right.z);gl.glUniform3f(locUp,f.up.x,f.up.y,f.up.z);
    gl.glUniform3f(locForward,f.forward.x,f.forward.y,f.forward.z);
    constexpr float near=.148f,far=900.f;
    gl.glUniform4f(locProj,f.focus/f.cx,f.focus/f.cy,-(far+near)/(far-near),2*far*near/(far-near));
    gl.glUniform4f(locFog,f.haze.x,f.haze.y,f.haze.z,1280.f/f.width);
    gl.glUniform3f(locSky,f.cy,1.f/f.focus,f.forward.y);gl.glUniform1i(locTex,0);
    gl.glUniform3f(locScene,p.e20?1.f:0.f,f.useExtra?1.f:0.f,p.e20?f.t:0.f);
    if(locDistrictABI>=0)gl.glUniform1i(locDistrictABI,1);
    gl.glUniform1i(locLandBank,1);gl.glUniform1i(locLandGrid,2);
    gl.glActiveTexture(GL_TEXTURE1);gl.glBindTexture(GL_TEXTURE_2D,landBank);
    gl.glActiveTexture(GL_TEXTURE2);gl.glBindTexture(GL_TEXTURE_2D,landGrid);
    if(locTexmat>=0){
       gl.glUniform1i(locTexmat,3);gl.glUniform1i(locTexmatOn,texmatActive?1:0);
       gl.glUniform3f(locTexmatLight,texmatLight.x,texmatLight.y,texmatLight.z);
       gl.glActiveTexture(GL_TEXTURE3);gl.glBindTexture(GL_TEXTURE_2D,texmatTex);
    }
    if(locRegionalCfg>=0&&locRegionalLight>=0){
       regionalLightActive=cell&&cell->roadLight&&f.useLuminar;
       gl.glUniform4f(locRegionalCfg,regionalLightActive?cell->lightX-p.x:0.f,
          regionalLightActive?cell->lightZ-p.z:0.f,1.f/193.f,regionalLightActive?1.f:0.f);
       gl.glUniform1i(locRegionalLight,4);
       gl.glActiveTexture(GL_TEXTURE4);gl.glBindTexture(GL_TEXTURE_2D,regionalLightActive?cell->roadLight:0);
    }
    gl.glActiveTexture(GL_TEXTURE0);
    for(GLuint i=0;i<4;i++)gl.glEnableVertexAttribArray(i);
    gl.glDisable(GL_DEPTH_TEST);gl.glDepthMask(GL_FALSE);
    gl.glUniform1i(locInst,0);gl.glUniform1i(locMode,-1);vertex(sky);gl.glDrawArrays(GL_TRIANGLES,0,3);
    gl.glEnable(GL_DEPTH_TEST);gl.glDepthMask(GL_TRUE);
    if(cell)paint(cell->geo);paint(update);
    const bool actors=cars(f.toughVehicles);
    if(p.e20&&update.size[E20Shadow]){
      gl.glDepthFunc(GL_GEQUAL);gl.glDepthMask(GL_FALSE);gl.glEnable(GL_BLEND);
      gl.glBlendFunc(GL_ZERO,GL_ONE_MINUS_SRC_ALPHA);
      paint(update,true);
      gl.glDisable(GL_BLEND);gl.glDepthMask(GL_TRUE);gl.glDepthFunc(GL_GREATER);
    }
    if(p.e20&&update.size[E20Effect]){
      gl.glDepthMask(GL_FALSE);gl.glEnable(GL_BLEND);gl.glBlendFunc(GL_ONE,GL_ONE);
      paint(update,2);
      gl.glDisable(GL_BLEND);gl.glDepthMask(GL_TRUE);
    }
    gl.glDisable(GL_DEPTH_TEST);gl.glBindBuffer(GL_ARRAY_BUFFER,0);
    for(GLuint i=0;i<4;i++)gl.glDisableVertexAttribArray(i);
    return actors&&gl.glGetError()==GL_NO_ERROR;
 }
};
}
