#include "/tmp/rugid-retina-astra/retina.hpp"
#include <cassert>
#include <random>
#include <iostream>
using namespace retina;
// Independent six-face planar intersections, rather than Retina's slab interval.
double faces(Box b,Vec p,Vec d){
 double best=1e100;
 for(int k=0;k<3;k++)for(auto boundary:{coord(b.lo,k),coord(b.hi,k)}){
  if(std::abs(coord(d,k))<1e-12)continue;
  double t=(boundary-coord(p,k))/coord(d,k);if(t<nearClip||t>maxRange)continue;
  auto q=p+d*t;bool in=true;
  for(int j=0;j<3;j++)if(j!=k&&(coord(q,j)<coord(b.lo,j)-1e-9||coord(q,j)>coord(b.hi,j)+1e-9))in=false;
  if(in)best=std::min(best,t);
 }return best;
}
int main(){
 std::mt19937 rng(458431);std::uniform_real_distribution<double> un(-1,1),pos(.08,9);
 size_t rays=0,workers=0;double maxMM=0;uint64_t firstHits=0;
 for(int n=0;n<75;n++){
  Scene s;for(int k=0;k<12;k++){Vec o{un(rng)*5,un(rng)*2,pos(rng)+.5},size{.04+pos(rng)*.13,.04+pos(rng)*.13,.04+pos(rng)*.08};s.add({uint32_t(k+1),o,o+size,{uint8_t(k*11),100,160},0});}
  Eye e({un(rng),un(rng)*.5,0},{un(rng)*.4,un(rng)*.2,1});
  auto f=observe(s,e,n,1),f2=observe(s,e,n,4),f8=observe(s,e,n,8);
  assert(canonical(f)==canonical(f2)&&canonical(f)==canonical(f8));workers+=2;
  for(auto r:f.samples){auto d=e.ray(r.dir.x,r.dir.y);uint32_t near=0;double min=1e100;for(auto b:s.boxes){double v=faces(b,e.p,d);if(v<min){min=v;near=b.token;}}
   assert(r.first==near&&r.observed==near);if(near){firstHits++;maxMM=std::max(maxMM,std::abs(r.observedMM-min*1000.));assert(std::abs(r.observedMM-min*1000.)<=.50001);}rays++;
  }
 }
 Scene a;a.add({1,{-10,-10,1},{10,10,1.2},{80,100,130},0});a.add({99,{-.4,-.5,2},{.4,.5,2.3},{215,100,60},0});Scene b=a;b.boxes[1].token=123456;b.boxes[1].color={1,2,3};b.boxes[1].lo={-8,-5,2};b.boxes[1].hi={8,5,10};
 Eye eye({0,0,0},{0,0,1});auto fa=observe(a,eye,1),fb=observe(b,eye,1);assert(canonical(fa)==canonical(fb));assert(infPacket(fa)==infPacket(fb));assert(infPacket(fb).find("123456")==std::string::npos);
 a.boxes.erase(a.boxes.begin());auto fc=observe(a,eye,2);assert(canonical(fa)!=canonical(fc));assert(infPacket(fc).find("99")!=std::string::npos);
 Scene translucent;translucent.add({201,{-1,-1,1},{1,1,1.1},{120,140,160},.5});translucent.add({202,{-.5,-.5,2},{.5,.5,2.4},{210,60,20},0});
 auto glass=senseRay(translucent,eye,{0,0,0});assert(glass.first==201&&glass.observed==202&&(glass.flags&Transmitted)&&glass.confidence==128);
 Scene cap;for(int i=0;i<4;i++)cap.add({uint32_t(300+i),{-1,-1,1.+i*.2},{1,1,1.08+i*.2},{20,40,60},.8});cap.add({500,{-1,-1,3},{1,1,3.5},{200,30,30},0});auto capped=senseRay(cap,eye,{0,0,0});assert((capped.flags&LayerBudget)&&!capped.observed);
 assert(queryRegion(fa,{0,0,2}).status==Status::Occluded);assert(queryRegion(fa,{0,0,-1}).status==Status::OutOfView);assert(queryRegion(fa,{0,0,30}).status==Status::Unknown);
 auto base=canonical(fa),next=canonical(fc);assert(applyDelta(base,delta(base,next))==next);
 size_t rgbTests=0,corruptReject=0;for(int n=0;n<100;n++){Bytes raw(64*48*3),raw2;for(auto&x:raw)x=uint8_t(rng());raw2=raw;for(int k=0;k<n;k++)raw2[rng()%raw2.size()]=uint8_t(rng());auto p=imageRGB(64,48,raw),q=imageRGB(64,48,raw2);auto d=delta(p,q);assert(imagePixels(applyDelta(p,d),64,48)==raw2);rgbTests++;
  auto wrong=d;wrong.back()^=1;try{auto z=applyDelta(p,wrong);assert(false);}catch(std::invalid_argument&){corruptReject++;}
 }
 std::cout<<"Independent planar-ray samples="<<rays<<" nonempty rays="<<firstHits<<" max_depth_rounding_mm="<<maxMM<<" exact_worker_replays="<<workers<<" hidden mutation exact=1 reveal changes=1 rgb_delta_roundtrips="<<rgbTests<<" corrupt_rejected="<<corruptReject<<" lattice rays="<<lattice().size()<<"\n";
}
