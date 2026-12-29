#pragma once
// The renderer only consumes an immutable per-frame Wakefield sample grid.
struct WakeVisual{
 static constexpr int nx=96,nz=96; static constexpr float dx=.75f, ox=-36.f,oz=-36.f;
 struct S{float h=0,sx=0,sz=0,vx=0,vz=0;};
 std::array<S,nx*nz> samples{}; bool active=false; std::array<uint64_t,1440> wetPixels{},LEDreflection{};
 S sample(float x,float z)const{
  float u=(x-ox)/dx-.5f,v=(z-oz)/dx-.5f;if(u<0||v<0||u>nx-1||v>nz-1)return{};
  int ix=std::min(nx-2,int(u)),iz=std::min(nz-2,int(v));float tx=u-ix,tz=v-iz;
  S a=samples[iz*nx+ix],b=samples[iz*nx+ix+1],c=samples[(iz+1)*nx+ix],d=samples[(iz+1)*nx+ix+1];
  auto m=[&](float S::*q){return mix(mix(a.*q,b.*q,tx),mix(c.*q,d.*q,tx),tz);};return{m(&S::h),m(&S::sx),m(&S::sz),m(&S::vx),m(&S::vz)};
 }
 V shade(V rgb0,V pos,V eye,V normal,int band) {
  if(!active||fabsf(normal.y)<.91f||pos.y<-.025f||pos.y>.14f)return rgb0;
  S w=sample(pos.x,pos.z);if(w.h<.00008f)return rgb0;
  ++wetPixels[band];float wet=clamp(w.h/.002f);
  V N=V{-w.sx,1.f,-w.sz}.normal();V view=(eye-pos).normal();float dotN=clamp(view.dot(N));float fresnel=.0204f+.9796f*powf(1.f-dotN,5.f);
  // Surface depth increases continuous water coverage. Reflected ray samples
  // the actual board film at its mean frontage plane, not a duplicated bitmap.
  // This approximation deliberately omits reflected facade/vehicle occluders.
  float film=clamp(w.h/.005f);V refl=N*(2*dotN)-view;V incident{31,44,62};
  if(refl.z<-.001f){float t=(-20.f-pos.z)/refl.z;V hit=pos+refl*t;
   if(t>0&&fabsf(hit.x)<21.6f&&hit.y>6.53f&&hit.y<24.09f){
    float U=clamp((hit.x+21.6f)/43.2f,0.f,.9999f),W=clamp((24.09f-hit.y)/17.56f,0.f,.9999f);int j=(int(W*adH)*adW+int(U*adW))*3;
    incident={};float norm=0;int ix=int(U*adW),iy=int(W*adH);
    for(int y=-2;y<=2;y++)for(int x=-2;x<=2;x++){int k=(std::clamp(iy+y*4,0,adH-1)*adW+std::clamp(ix+x*4,0,adW-1))*3;float w=1.f/(1+x*x+y*y);incident=incident+V{float(adPixels[k]),float(adPixels[k+1]),float(adPixels[k+2])}*w;norm+=w;}incident=incident/norm;++LEDreflection[band];
   }
  }
  float reflect=wet*(.16f+.84f*film)*fresnel;
  return rgb0*(1.f-wet*.29f)*(1-reflect)+incident*reflect;
 }
 uint64_t count(const std::array<uint64_t,1440>&a)const{uint64_t s=0;for(auto v:a)s+=v;return s;}
};
inline WakeVisual wakeVisual;
