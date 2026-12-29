#pragma once
// Observer-independent shape, geometry only. One stable canonical biological leaf ID.
// Leaflet ordinals are render-local and never become independent persistent objects.
namespace compound {
static constexpr float outlineLeft[35]={0.500000000f,0.451417452f,0.427495668f,0.395389655f,0.382464461f,0.351083881f,0.345069459f,0.313629153f,0.313337141f,0.281998230f,0.286841677f,0.256045451f,0.265623263f,0.235930911f,0.249895177f,0.221929369f,0.239932023f,0.214350000f,0.236020050f,0.213500432f,0.238436496f,0.219675503f,0.247448888f,0.233167563f,0.263336506f,0.254306675f,0.286449085f,0.283559639f,0.317349290f,0.321779298f,0.357200539f,0.370972436f,0.409211119f,0.438238057f,0.500000000f};
struct Counts{unsigned leaflets=0,lamina=0,stem=0;float minArea=1e9f,maxAttach=0;};
inline unsigned leaflets(uint64_t id){return T::mix(id^0x63706c64ull)%5==0?5:7;}
inline V safe(V v,V fallback){return v.length()>1e-5f?v.normal():fallback;}
template<class Emit>
Counts emit(uint64_t id,V twig,V palm_hint,V axis,V edge,V normal,float sz,bool fine,Emit&& out){
 Counts c;c.leaflets=leaflets(id);unsigned n=c.leaflets;V radial=safe(palm_hint-twig,edge);float l=sz*.52f;
 V hub=twig+radial*l+axis*(sz*.065f);
 V bend=(twig+hub)*.5f+normal*(sz*.09f);
 auto submit=[&](V a,V b,V d,float ua,float va,float ub,float vb,float ud,float vd,bool lamina){
  float area=cross(b-a,d-a).length()*.5f;if(area<1e-12f)return;
  c.minArea=std::min(c.minArea,area);if(lamina)c.lamina++;else c.stem++;
  out(a,b,d,ua,va,ub,vb,ud,vd,lamina);
 };
 // Single, closed three-ring stalk mesh. Rings shared geometrically at the
 // bend, internal cap omitted; ends cap at exact woody point and palm hub.
 constexpr unsigned N=6;
 V centers[3]={twig,bend,hub};float radii[3]={sz*.009f,sz*.007f,sz*.010f};
 V rings[3][N];for(unsigned i=0;i<3;i++){
  V d=safe(centers[std::min(i+1,2u)]-centers[i?i-1:0],axis);
  V side=safe(cross(d,normal),edge),up=safe(cross(d,side),normal);
  for(unsigned j=0;j<N;j++){float t=2*pi*j/N;rings[i][j]=centers[i]+(side*cosf(t)+up*sinf(t))*radii[i];}
 }
 for(unsigned j=0;j<N;j++){
  unsigned k=(j+1)%N;
  for(unsigned i=0;i<2;i++){V a=rings[i][j],b=rings[i][k],d=rings[i+1][k],e=rings[i+1][j];
   submit(a,b,d,0,0,1,0,1,1,false);submit(a,d,e,0,0,1,1,0,1,false);}
  submit(twig,rings[0][k],rings[0][j],.5,.5,1,0,0,0,false);
  submit(hub,rings[2][j],rings[2][k],.5,.5,0,1,1,1,false);
 }
 for(unsigned j=0;j<n;j++){
  int k=int(j)-int(n/2);float r=float(k)/float(n/2);float angle=r*1.64f;V dir=axis*cosf(angle)+edge*sinf(angle),side=safe(cross(dir,normal),edge);
  // Outer leaflets are smaller, narrow basally, splayed with gently drooping margins.
  float jitter=.94f+.12f*float(T::mix(id^uint64_t(j+1)*9382317ull)&65535)/65535.f;
  float len=sz*(1.f-.47f*std::abs(r))*jitter,width=len*(.56f-.12f*std::abs(r));
  auto point=[&](float u,float v){float t=std::clamp((v-.04f)/.92f,0.f,1.f),w=(u-.5f)*width;
   if(t<1e-5f)return hub;
   return hub+dir*(t*len)+side*w+normal*(len*(.13f*sinf(pi*t)-.085f*t*t)-.38f*std::abs(w)*sinf(pi*t));
  };
  // Matched serrated lamina strips with explicit centreline: no interpolated
  // midrib hovering above ear-clipped long chords. Same authored UV outline.
  unsigned step=fine?1:9;unsigned last=0;
  auto vAt=[](unsigned k){return .04f+.92f*k/34.f;};
  auto uAt=[](unsigned k,int side){return side<0?outlineLeft[k]:1.f-outlineLeft[k];};
  for(unsigned ix=step;last<34;ix+=step){
   unsigned k=std::min(ix,34u);float va=vAt(last),vb=vAt(k);
   V ca=point(.5f,va),cb=point(.5f,vb);
   for(int q:{-1,1}){float ua=uAt(last,q),ub=uAt(k,q);V a=point(ua,va),b=point(ub,vb);
    if(q<0){submit(ca,a,b,.5f,va,ua,va,ub,vb,true);submit(ca,b,cb,.5f,va,ub,vb,.5f,vb,true);}
    else{submit(ca,b,a,.5f,va,ub,vb,ua,va,true);submit(ca,cb,b,.5f,va,.5f,vb,ub,vb,true);}
   }
   // Raised midrib strips, sharing the exact centreline stations with lamina.
   if(fine){float w0=sz*.004f*(1.f-float(last)/34)+(last==34?0:sz*.0007f),w1=sz*.004f*(1.f-float(k)/34)+(k==34?0:sz*.0007f);
    V r0=ca+normal*w0,r1=cb+normal*w1;
    for(int q:{-1,1}){V a=ca+side*(w0*q),b=cb+side*(w1*q);submit(a,r0,r1,0,0,.5,0,.5,1,false);submit(a,r1,b,0,0,.5,1,1,1,false);}
   }
   last=k;
  }
  c.maxAttach=std::max(c.maxAttach,(point(.5f,.04f)-hub).length());
 }
 return c;
}
}
