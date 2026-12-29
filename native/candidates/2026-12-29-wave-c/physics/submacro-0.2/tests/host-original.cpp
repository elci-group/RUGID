#include <render.hpp>
#include <fstream>
#include <memory>
#include <cassert>
double now(){return 0;}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
int main(){
 auto park=std::make_unique<Park>();auto frame=std::make_unique<Frame>(*park);auto&f=*frame;f.resolution(1);
 f.useLuminar=true;f.useLuminarMoving=false;f.useCharacterShadows=false;f.useLuminarTransport=false;f.wallTexmatEnabled=true;f.brixtonMode=false;f.fogRamp=0;f.wet=0;
 assert(f.texmatBank.enabled()&&f.texmatBank.tile(9));f.focus=800;const V O{40,3,40};f.eye=O+V{0,0,2.5f};f.forward={0,0,-1};f.right={1,0,0};f.up={0,1,0};f.regionalLights={{O+V{.2f,1.f,1.8f},5.f}};
 f.texmatShaded.fill(0);f.wallTexmatShaded.fill(0);f.tris.clear();for(auto&b:f.bins)b.clear();f.glow.clear();f.image.assign(f.width*f.height,pack(V{38,42,50}));f.depth.assign(f.image.size(),0);
 auto quad=[&](float x){V a=O+V{x,-.7f,0},b=O+V{x+1.2f,-.7f,0},c=O+V{x+1.2f,.7f,0},d=O+V{x,.7f,0};f.wallFace(a,b,c,d,{.82f,.82f,.82f},9);};quad(-1.35f);quad(.15f);
 f.raster();std::ofstream r("proof/native-original.ppm",std::ios::binary);r<<"P6\n"<<f.width<<" "<<f.height<<"\n255\n";for(auto p:f.image){unsigned char c[]={uint8_t(p),uint8_t(p>>8),uint8_t(p>>16)};r.write((char*)c,3);}
}
