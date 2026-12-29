#include "render-piccadilly.hpp"
#include <chrono>
#include <cassert>
#include <memory>
double now(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
void Frame::lensBand(int lo,int hi){}
int main(){
 auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});
 f->useLuminar=true;f->eye={0,0,0};f->forward={0,0,1};f->right={1,0,0};f->up={0,1,0};f->focus=480;
 auto card=[&](float x,float y,float z,int tex,V col,float angle=0){V p[4]={{x-.50f,y-.50f,z-.50f*angle},{x+.50f,y-.50f,z+.50f*angle},{x+.50f,y+.50f,z+.50f*angle},{x-.50f,y+.50f,z-.50f*angle}};auto q=[&](int j){return Point{f->camera(p[j]),float(j%2),float(j/2),col};};f->tri(q(0),q(1),q(2),tex,.5f);f->tri(q(0),q(2),q(3),tex,.5f);};
 auto run=[&](bool opaque,bool green){(void)opaque;f->tris.clear();for(auto& b:f->bins)b.clear();f->texmatShaded.fill(0);std::fill(f->depth.begin(),f->depth.end(),0.f);std::fill(f->image.begin(),f->image.end(),pack(green?V{20,230,35}:V{240,28,40}));
 card(-1.4f,0,4,Frame::VEHICLE_OPAQUE_GLASS,{209,227,237},.35f);
 card(0,0,4,Frame::CAR_LAMP,{209,227,237});
 card(1.4f,0,4,Frame::BRIXTON_GLASS,{209,227,237}); f->raster();
 return std::make_pair(f->image,f->depth);};
 auto red=run(true,false),green=run(true,true);size_t window=0,delta=0,lamps=0,lampDelta=0,shopDelta=0;
 for(int y=0;y<f->height;y++)for(int x=0;x<f->width;x++){size_t i=y*f->width+x;
 if(red.second[i]>0&&x<410){window++;delta+=red.first[i]!=green.first[i];}
 if(red.second[i]>0&&x>415&&x<545){lamps++;lampDelta+=red.first[i]!=green.first[i];}
 if(x>600&&x<700&&y>210&&y<330)shopDelta+=red.first[i]!=green.first[i];}
 uint64_t samples=0;for(auto i:f->carMaterialPixels)samples+=i;
 printf("picc_window_pixels=%zu background_delta=%zu lamp_pixels=%zu lamp_delta=%zu shop_delta=%zu native_car_texmat_samples=%llu\n",window,delta,lamps,lampDelta,shopDelta,(unsigned long long)samples);
 assert(window>1000&&delta==0&&lamps>1000&&lampDelta==0&&shopDelta>1000&&samples>1000);return 0;
}
