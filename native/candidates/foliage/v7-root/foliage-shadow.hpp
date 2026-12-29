#pragma once
// Bounded orthographic sunlight optical-depth grid; view independent, derived at logical tick.
// 144x144x64 quantised optical-depth cells, front-to-back prefix; no persistent per-leaf mesh.
struct FoliageShadow{
 static constexpr int W=144,H=144,D=64;
 static constexpr float q=.14f, dz=.30f, scale=256.f;
 V origin{},light{},u{},v{}; std::vector<uint16_t> tau;std::vector<float> transmission;
 unsigned nLeaf=0,nWood=0,overflow=0,leafOverflow=0,woodOverflow=0; float area=0,projected=0;
 size_t bytes()const{return tau.capacity()*sizeof(uint16_t)+transmission.capacity()*sizeof(float);}
 void init(V center,V sun){light=(sun-center).normal();u=cross(light,Y).normal();v=cross(light,u).normal();origin=center-u*(W*q*.5f)-v*(H*q*.5f)-light*2.0f;tau.assign(W*H*D,0);if(transmission.empty()){transmission.resize(65536);for(unsigned k=0;k<65536;k++)transmission[k]=expf(-float(k)/scale);}nLeaf=nWood=overflow=leafOverflow=woodOverflow=0;area=projected=0;}
 size_t idx(int x,int y,int z)const{return size_t(z)*W*H+y*W+x;}
 // Projected area is distributed as optical depth: isolated thin leaves contribute projected coverage,
 // not one fully opaque voxel. Fractional bilinear footprint preserves total contribution.
 void splat(V p,float A,float extinction,bool leaf){
   V r=p-origin;float x=r.dot(u)/q-.5f,y=r.dot(v)/q-.5f,z=r.dot(light)/dz;
   int X=floorf(x),Y0=floorf(y),Z=floorf(z);float fx=x-X,fy=y-Y0;
   if(leaf){nLeaf++;projected+=A;area+=A*extinction;}else nWood++;
   if(Z<0||Z>=D||X<0||X>=W-1||Y0<0||Y0>=H-1){overflow++;if(leaf)leafOverflow++;else woodOverflow++;return;}
   for(int j=0;j<2;j++)for(int i=0;i<2;i++){float w=(i?fx:1-fx)*(j?fy:1-fy);size_t k=idx(X+i,Y0+j,Z);unsigned d=unsigned(std::lround(std::max(0.f,A*extinction*w/(q*q)*scale)));tau[k]=uint16_t(std::min(65535u,unsigned(tau[k])+d));}
 }
 void finish(){for(int z=D-2;z>=0;z--)for(int y=0;y<H;y++)for(int x=0;x<W;x++){auto i=idx(x,y,z);tau[i]=uint16_t(std::min(65535u,unsigned(tau[i])+unsigned(tau[i+W*H])));}}
 // Query only layers facing the sun, skip the receiver's own layer; bilinear PCF in light plane.
 float query(V p)const {
   if(tau.empty())return 1;V r=p-origin;float x=r.dot(u)/q-.5f,y=r.dot(v)/q-.5f,z=r.dot(light)/dz;
   int X=floorf(x),Y0=floorf(y),Z=int(floorf(z))+1;if(X<0||X>=W-1||Y0<0||Y0>=H-1||Z>=D)return 1;
   Z=std::max(0,Z);float fx=x-X,fy=y-Y0;
   // Integrate transmittance rather than averaging τ before exponentiation.
   size_t k=idx(X,Y0,Z);uint16_t a=tau[k],b=tau[k+1],c=tau[k+W],d=tau[k+W+1];if(a==b&&a==c&&a==d)return transmission[a];
   return std::clamp(mix(mix(transmission[a],transmission[b],fx),mix(transmission[c],transmission[d],fx),fy),0.f,1.f);
 }
};
