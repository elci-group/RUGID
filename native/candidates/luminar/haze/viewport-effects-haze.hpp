#pragma once
struct FxStats{size_t reflection=0,bloom=0,reflectionRays=0,reflectionBlocked=0;};
template<class T> FxStats applyEffects(Frame&f,const std::vector<T>&scene,bool reflection=true,bool bloom=true){
 FxStats st;
 struct Edge {float ax,az,bx,bz,u0,u1,lo,hi;};
 std::vector<Edge> panels;
 // Physical source geometry: exact vertical segments from role77 triangles, no rectangular billboard overlay.
 for(auto&t:scene)if(t.role==77){auto a=t.p[0],b=t.p[1],c=t.p[2];if(fabsf(a.y-b.y)<.001f&&fabsf(b.x-c.x)<.001f&&fabsf(b.z-c.z)<.001f&&fabsf(c.y-b.y)>1.f)panels.push_back({a.x,a.z,b.x,b.z,a.u,b.u,a.y,c.y});}
 assert(panels.size()==60);
 auto lin=[](float x){x=std::clamp(x,0.f,255.f)/255.f;return x<=.04045f?x/12.92f:powf((x+.055f)/1.055f,2.4f);};
 auto srgb=[](float x){x=clamp(x);return 255.f*(x<=.0031308f?12.92f*x:1.055f*powf(x,1.f/2.4f)-.055f);};
 auto sampleAd=[](float u,float v){V col{};for(int a=-1;a<=1;a++)for(int b=-1;b<=1;b++){float x=clamp(u+a*.009f,0.f,.99999f),y=clamp(v+b*.012f,0.f,.99999f);size_t k=(size_t(y*adH)*adW+int(x*adW))*3;col=col+V{float(adPixels[k]),float(adPixels[k+1]),float(adPixels[k+2])};}return col*(1.f/9.f);};
 constexpr int stride=3;if(reflection)for(int y=0;y<f.height;y+=stride)for(int x=0;x<f.width;x+=stride){
  int xx=-1,yy=-1;for(int j=0;j<stride&&yy<0;++j)for(int i=0;i<stride;i++){int a=x+i,b=y+j;if(a<f.width&&b<f.height&&f.wetVisible[size_t(b)*f.width+a]>0){xx=a;yy=b;break;}}
  if(yy<0)continue;size_t ip=size_t(yy)*f.width+xx;float depth=f.depth[ip];if(depth<=0)continue;float d=1.f/depth;
  V p=f.eye+f.forward*d+f.right*((xx+.5f-f.cx)*d/f.focus)-f.up*((yy+.5f-f.cy)*d/f.focus);
  V view=(f.eye-p).normal(),ray={-view.x,view.y,-view.z};if(ray.y<.015f)continue;
  float nearest=1e9f,u=0,v=0;for(auto&e:panels){float bx=e.bx-e.ax,bz=e.bz-e.az,qx=e.ax-p.x,qz=e.az-p.z;float det=ray.x*bz-ray.z*bx;if(fabsf(det)<1e-8f)continue;float t=(qx*bz-qz*bx)/det,w=(qx*ray.z-qz*ray.x)/det;if(t<=.01f||w<0||w>1||t>=nearest)continue;float h=p.y+ray.y*t;if(h<e.lo||h>e.hi)continue;nearest=t;u=e.u0+(e.u1-e.u0)*w;v=1-(h-e.lo)/(e.hi-e.lo);}
  if(nearest>1e8f)continue;
  // Same static scene BVH as existing direct Luminar, omit source screen itself from blocker list.
  V rp=p+V{0,.015f,0};V target=p+ray*nearest;V rd=target-rp;++st.reflectionRays;
  if(f.brixtonField.dltHit(0,rp,rd,.00015f,.9990f)){++st.reflectionBlocked;continue;}
  V ad=sampleAd(u,v);V src{lin(ad.x),lin(ad.y),lin(ad.z)};
  // Reserved wet specular fraction capped at 0.105, not a second diffuse/area light.
  float fres=.04f+.96f*powf(1-clamp(view.y),5.f);float strength=std::min(.105f,.028f+.078f*fres)*(f.wetVisible[ip]/255.f);
  for(int j=y;j<std::min(y+stride,f.height);j++)for(int i=x;i<std::min(x+stride,f.width);i++){size_t k=size_t(j)*f.width+i;if(!f.wetVisible[k])continue;V base=pix(f.image[k]);V q={srgb(lin(base.x)+src.x*strength),srgb(lin(base.y)+src.y*strength),srgb(lin(base.z)+src.z*strength)};U old=f.image[k];f.image[k]=pack(q);st.reflection+=old!=f.image[k];}
 }
 if(!bloom)return st;
 // Glare from the depth-tested actual LED/lamp pixel mask, not a pasted layer.
 constexpr int block=8;int nx=(f.width+block-1)/block,ny=(f.height+block-1)/block;std::vector<V> em(size_t(nx)*ny),blur(em.size()),final(em.size());
 for(int y=0;y<f.height;y++)for(int x=0;x<f.width;x++){size_t k=size_t(y)*f.width+x;if(f.fullEmission[k]){V c=pix(f.image[k]);em[size_t(y/block)*nx+x/block]=em[size_t(y/block)*nx+x/block]+V{lin(c.x),lin(c.y),lin(c.z)}*(1.f/64.f);}}
 constexpr float w[]={.055f,.12f,.2f,.25f,.2f,.12f,.055f};
 for(int y=0;y<ny;y++)for(int x=0;x<nx;x++)for(int k=-3;k<=3;k++)blur[size_t(y)*nx+x]=blur[size_t(y)*nx+x]+em[size_t(y)*nx+std::clamp(x+k,0,nx-1)]*w[k+3];
 for(int y=0;y<ny;y++)for(int x=0;x<nx;x++)for(int k=-3;k<=3;k++)final[size_t(y)*nx+x]=final[size_t(y)*nx+x]+blur[size_t(std::clamp(y+k,0,ny-1))*nx+x]*w[k+3];
 for(int y=0;y<f.height;y++)for(int x=0;x<f.width;x++){size_t k=size_t(y)*f.width+x;if(f.fullEmission[k])continue;V v=final[size_t(y/block)*nx+x/block];if(v.dot(v)<.000003f)continue;V b=pix(f.image[k]);U old=f.image[k];f.image[k]=pack({srgb(lin(b.x)+v.x*.075f),srgb(lin(b.y)+v.y*.075f),srgb(lin(b.z)+v.z*.075f)});st.bloom+=old!=f.image[k];}
 return st;
}
