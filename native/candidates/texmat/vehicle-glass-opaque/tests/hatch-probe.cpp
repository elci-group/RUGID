#include "render.hpp"
#include <chrono>
#include <cassert>
#include <memory>
double now(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
void Frame::lensBand(int lo,int hi){}
int main(){
 auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});
 assert(f->opaqueVehicleWindows);f->useLuminar=true;f->eye={0,0,0};f->forward={0,0,1};f->right={1,0,0};f->up={0,1,0};f->focus=480;
 auto card=[&](float x,float y,float z,int tex,V col,float angle=0){V p[4]={{x-.50f,y-.50f,z-.50f*angle},{x+.50f,y-.50f,z+.50f*angle},{x+.50f,y+.50f,z+.50f*angle},{x-.50f,y+.50f,z-.50f*angle}};auto q=[&](int j){return Point{f->camera(p[j]),float(j%2),float(j/2),col};};f->tri(q(0),q(1),q(2),tex,.5f);f->tri(q(0),q(2),q(3),tex,.5f);};
 auto run=[&](bool opaque,bool green){f->opaqueVehicleWindows=opaque;f->tris.clear();for(auto& b:f->bins)b.clear();f->hatchGlassSamples.fill(0);f->texmatShaded.fill(0);std::fill(f->depth.begin(),f->depth.end(),0.f);std::fill(f->image.begin(),f->image.end(),pack(green?V{20,230,35}:V{240,28,40}));
 card(-1.4f,0,4,Frame::HATCH_GLASS,{209,227,237},.35f);
 card(0,0,4,Frame::HATCH_LAMP_GLASS,{209,227,237});
 card(1.4f,0,4,Frame::BRIXTON_GLASS,{209,227,237}); f->raster();
 return std::make_pair(f->image,f->depth);};
 auto legacyRed=run(false,false),legacyGreen=run(false,true),opRed=run(true,false),opGreen=run(true,true);
 size_t window=0,legacyChange=0,opaqueChange=0,lamp=0,building=0,nonWindowChanged=0;
 for(int y=0;y<f->height;y++)for(int x=0;x<f->width;x++){size_t i=y*f->width+x;
 if(opRed.second[i]>0){window++;legacyChange+=legacyRed.first[i]!=legacyGreen.first[i];opaqueChange+=opRed.first[i]!=opGreen.first[i];assert(opRed.second[i]==opGreen.second[i]&&legacyRed.second[i]==0);}
 else {nonWindowChanged+=opRed.first[i]!=legacyRed.first[i]||opGreen.first[i]!=legacyGreen.first[i];if(x>420&&x<540&&y>210&&y<330)lamp+=opRed.first[i]!=opGreen.first[i];if(x>600&&x<700&&y>210&&y<330)building+=opRed.first[i]!=opGreen.first[i];}
 }
 printf("opaque_window_pixels=%zu legacy_background_delta=%zu opaque_background_delta=%zu non_window_regression_delta=%zu lamp_background_sensitive=%zu shop_background_sensitive=%zu texmat_samples=%llu\n",window,legacyChange,opaqueChange,nonWindowChanged,lamp,building,(unsigned long long)f->hatchGlassPixels());
 assert(window>1000&&legacyChange>1000&&opaqueChange==0&&nonWindowChanged==0&&lamp>1000&&building>1000&&f->hatchGlassPixels()>1000);return 0;
}
