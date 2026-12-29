#include <cassert>
#include <stdexcept>
#include "render-piccadilly.hpp"
#include "adapters/fleetdraw.hpp"
#include "fleetmesh-candidate.hpp"
#include "fleet-data-candidate.hpp"
#include <chrono>
#include <cassert>
#include <fstream>
#include <iostream>
double now(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
void ppm(Frame&f,const std::string&path){gzFile o=gzopen(path.c_str(),"wb5");assert(o);std::string h="P6\n"+std::to_string(f.width)+" "+std::to_string(f.height)+"\n255\n";assert(gzwrite(o,h.data(),h.size())==int(h.size()));std::vector<unsigned char> row(f.width*3);for(int y=0;y<f.height;y++){for(int x=0;x<f.width;x++){auto q=f.image[y*f.width+x];row[x*3]=q;row[x*3+1]=q>>8;row[x*3+2]=q>>16;}assert(gzwrite(o,row.data(),row.size())==int(row.size()));}assert(gzclose(o)==Z_OK);}
int main(){
 auto w=std::make_unique<Park>();auto f=std::make_unique<Frame>(*w,Frame::DistrictProbeTag{});f->resolution(1);f->useLuminar=true;assert(f->texmatActive());f->t=12;f->wet=0;f->fogRamp=0;f->haze={137,153,164};f->cycleAmbient={1.1f,1.12f,1.15f};f->cycleSunDir=V{.25f,.9f,.2f}.normal();f->cycleSunTint={.8f,.78f,.7f};f->cycleNight=0;
 auto old=loadAll(true,false),newv=loadAll(true,true);
 for(int idx=0;idx<(int)old.size();idx++){
  auto&a=old[idx];auto&b=newv[idx];if(!terra_commercial::find(a.name.c_str()))continue;
  bool truck=a.name=="Truck";V target{0,truck?1.4f:.8f,0};V eye=target+(truck?V{7,3.9f,12}:V{4,2.0f,7});f->eye=eye;f->forward=(target-eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=f->width*.8f;
  std::vector<unsigned> prior;std::vector<float> priorDepth;
  for(int on=0;on<=1;on++)for(int variant=0;variant<=1;variant++){
   f->useLuminar=on;f->tris.clear();for(auto& bin:f->bins)bin.clear();f->image.assign(f->width*f->height,pack(V{52,64,80}));f->depth.assign(f->width*f->height,0.f);f->texmatShaded.fill(0);f->carMaterialPixels.fill(0);f->dltPixels.fill(0);
   teef_lamps::Input ctl;ctl.ignition=true;ctl.dipped=true;ctl.signal=teef_lamps::Hazard;ctl.serviceBrake=1;auto&m=variant?b:a;m.draw(*f,{},0,.64f,ctl,{},0);
   f->raster();uint64_t px=0;for(auto q:f->carMaterialPixels)px+=q;size_t visible=0;for(auto q:f->depth)visible+=q>0;std::cout<<m.name<<" corrected="<<variant<<" luminar="<<on<<" triangles="<<m.faces.size()<<" submitted="<<f->tris.size()<<" visible="<<visible<<" texmat="<<f->texmatPixels()<<" car="<<px<<"\n";assert(visible>1000);
   if(on)assert(f->texmatPixels()>0&&px>0);else assert(f->texmatPixels()==0);
   if(variant&& !on){prior=f->image;priorDepth=f->depth;}
   if(variant&&on){size_t d=0;for(size_t i=0;i<prior.size();i++)d+=prior[i]!=f->image[i];assert(d>100&&priorDepth==f->depth);std::cout<<m.name<<" ON/OFF corrected RGB changed="<<d<<" depth exact\n";}
   if(on)ppm(*f,std::string("/tmp/terra-commercial-0800/")+m.name+(variant?"-corrected":"-legacy")+".ppm.gz");
  }
 }
}
