#include "retina.hpp"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <fstream>
using namespace retina;
uint64_t rndState=0x729541a1c31b9bd2ULL;
double rnd(){rndState^=rndState<<13;rndState^=rndState>>7;rndState^=rndState<<17;return (rndState>>11)*0x1p-53;}
struct Tri{Vec a,b,c;uint32_t tok;};
std::vector<Tri> triangles(const Scene&s){
 std::vector<Tri> t;for(auto b:s.boxes){
  auto p=[&](int i){return Vec{i&1?b.hi.x:b.lo.x,i&2?b.hi.y:b.lo.y,i&4?b.hi.z:b.lo.z};};
  for(auto face:{std::array<int,4>{0,1,3,2},{4,6,7,5},{0,4,5,1},{2,3,7,6},{0,2,6,4},{1,5,7,3}}){t.push_back({p(face[0]),p(face[1]),p(face[2]),b.token});t.push_back({p(face[0]),p(face[2]),p(face[3]),b.token});}
 }return t;
}
Hit oracle(const std::vector<Tri>&tri,Vec p,Vec d){
 Hit best;for(auto t:tri){Vec e1=t.b-t.a,e2=t.c-t.a,a=cross(d,e2);double det=e1.dot(a);if(fabs(det)<1e-12)continue;Vec q=p-t.a;double u=q.dot(a)/det;if(u<-1e-12||u>1+1e-12)continue;Vec b=cross(q,e1);double v=d.dot(b)/det;if(v<-1e-12||u+v>1+1e-12)continue;
  double k=e2.dot(b)/det;if(k<nearClip||k>maxRange)continue;Hit h;h.t=k;h.token=t.tok;if(before(h,best))best=h;
 }return best;
}
Scene fixture(bool blocked=true,int mutation=0){
 Scene s;s.add({1,{-6,-.15,-4},{6,0,10},{138,138,138},0});
 s.add({2,blocked?Vec{-.9,0,1.8}:Vec{1.5,0,1.8},blocked?Vec{.9,2.05,1.95}:Vec{3.3,2.05,1.95},{213,115,40},0});
 s.add({uint32_t(3+mutation),{-.25+.03*mutation,.85,4.1},{.25+.03*mutation,1.35,4.6},mutation?Color{12,226,70}:Color{22,85,235},0});
 return s;
}
void save(const char*p,const Bytes&b){std::ofstream o(p,std::ios::binary);o.write((char*)b.data(),b.size());assert(o.good());}
int main(){
 Eye eye({0,1.45,0},{0,0,1});auto vox=fixture();auto tri=triangles(vox);
 uint64_t compared=0,hitCount=0,oracleMiss=0;double residual=0;
 // Independent oracle uses twelve original triangles per cuboid, not slabs.
 for(int i=0;i<32000;i++){
  Vec o,d;if(i<16000){o={-1+2*rnd(),.8+1.2*rnd(),-.8+.6*rnd()};d=Vec{-1.5+3*rnd(),-.9+1.8*rnd(),1.3}.unit();}
  else{o={-2+4*rnd(),-.4+2.7*rnd(),-1+7*rnd()};d=Vec{-1+2*rnd(),-1+2*rnd(),-1+2*rnd()}.unit();}
  Hit a;for(auto b:vox.boxes){Hit h;if(intersect(b,o,d,maxRange,h)&&before(h,a))a=h;}
  auto b=oracle(tri,o,d);assert(a.token==b.token);if(a.token){hitCount++;residual=std::max(residual,fabs(a.t-b.t));assert(fabs(a.t-b.t)<1e-8);}else oracleMiss++;compared++;
 }
 // Explicit inside, parallel, tangent and maximum range fixtures compare
 // slab exit distance to independent face intersections.
 for(auto [o,d]:{std::pair<Vec,Vec>{{0,1.,1.87},{0,0,1}},{{-.9,1.,-1},{0,0,1}},{{3,1.,0},{0,0,1}},{{0,1.,-23},{0,0,1}}}){
  Hit a;for(auto b:vox.boxes){Hit h;if(intersect(b,o,d,maxRange,h)&&before(h,a))a=h;}auto b=oracle(tri,o,d);assert(a.token==b.token);if(a.token)assert(fabs(a.t-b.t)<1e-8);compared++;
 }
 printf("independent_triangle_oracle rays=%llu matched=%llu hits=%llu empty=%llu max_depth_residual_m=%.12g\n",(unsigned long long)compared,(unsigned long long)compared,(unsigned long long)hitCount,(unsigned long long)oracleMiss,residual);
 auto hidden=observe(vox,eye,0),mutated=observe(fixture(true,1),eye,0),clear=observe(fixture(false),eye,0);
 assert(canonical(hidden)==canonical(mutated)&&infPacket(hidden)==infPacket(mutated)&&canonical(hidden)!=canonical(clear));
 auto c=queryRegion(hidden,{0,1.1,4.1},2.5,.2),v=queryRegion(clear,{0,1.1,4.1},2.5,.2),out=queryRegion(hidden,{10,1.1,1},2.5,.2),unknown=queryRegion(hidden,{0,2.9,4},.01,.2);
 assert(c.status==Status::Occluded&&v.status==Status::Visible&&out.status==Status::OutOfView&&unknown.status==Status::Unknown&&c.evidence==2&&v.evidence==3);
 printf("queries hidden=%s evidence=%u visible=%s evidence=%u away=%s unsampled=%s hidden_mutation_bytes_exact=1\n",name(c.status),c.evidence,name(v.status),v.evidence,name(out.status),name(unknown.status));
 Scene glass;glass.add({11,{-.6,.7,1.8},{.6,2.1,1.85},{90,160,185},.75});glass.add({12,{-.3,1.,3.8},{.3,1.9,4.2},{25,80,220},0});
 auto g=senseRay(glass,eye,{0,0,0});assert(g.first==11&&g.observed==12&&g.firstMM==1800&&g.observedMM==3800&&(g.flags&Transmitted)&&g.confidence==191);
 Scene dark;for(int i=0;i<5;i++)dark.add({uint32_t(20+i),{-.8,0,1.+i*.4},{.8,2.2,1.1+i*.4},{200,200,200},.8});dark.add({30,{-.8,0,4.},{.8,2.2,4.4},{0,0,255},0});
 auto trunc=senseRay(dark,eye,{0,0,0});assert(trunc.first==20&&trunc.observed==0&&trunc.flags&LayerBudget&&!trunc.confidence);
 Scene darkOne;darkOne.add({44,{-.8,0,1.5},{.8,2.2,1.6},{15,15,15},.04});
 auto darkBefore=canonical(observe(darkOne,eye,0));darkOne.add({99,{-.25,1.,3.},{.25,1.9,3.2},{0,0,255},0});
 assert(darkBefore==canonical(observe(darkOne,eye,0)));
 Scene thin;Vec centre=eye.p+eye.ray(1,1)*4.;thin.add({77,centre-Vec{.009,.009,.009},centre+Vec{.009,.009,.009},{40,60,230},0});
 auto fine=observe(thin,eye,0);assert(contextualize(fine).empty());assert(queryRegion(fine,centre,.4,.2).status==Status::Unknown);
 assert(queryRegion(fine,eye.p+eye.f*30,2,.2).status==Status::Unknown);
 printf("low_transmission_hidden_invariance=1 thin_off_grid_unknown=1 beyond_range_unknown=1\n");
 auto gaze=observe(fixture(false),Eye(eye.p,{1,0,0}),0);auto away=queryRegion(gaze,{0,1.1,4.1},2.5,.2);assert(away.status==Status::OutOfView);
 printf("slab transmission first=%u rear=%u conf=%u flags=%u cap_first=%u cap_rear=%u cap_flags=%u gaze_away=%s\n",g.first,g.observed,g.confidence,g.flags,trunc.first,trunc.observed,trunc.flags,name(away.status));
 std::ofstream("inf-opaque.json")<<infPacket(hidden)<<'\n';std::ofstream("inf-clear.json")<<infPacket(clear)<<'\n';std::ofstream("inf-glass.json")<<infPacket(observe(glass,eye,0))<<'\n';save("observed-opaque.ret",canonical(hidden));save("observed-clear.ret",canonical(clear));
 unsigned zones[3]{};for(auto p:lattice())zones[p.zone]++;
 uint64_t nFrames=0,rayCount=0,bytes=0,deltaBytes=0,opaqueLeak=0;Bytes prev;auto start=std::chrono::steady_clock::now();
 for(int i=0;i<240;i++){
  bool block=i<120;Eye e({.003*sin(i*.02),1.45,.001*i},Vec{.006*sin(i*.08),.005*cos(i*.07),1});auto x=observe(fixture(block),e,i),y=observe(fixture(block),e,i,4),z=observe(fixture(block),e,i,8);
  Bytes b=canonical(x);assert(b==canonical(y)&&b==canonical(z));auto dt=delta(prev,b),restored=applyDelta(prev,dt);assert(restored==b);auto decoded=decodeCanonical(restored);assert(canonical(decoded)==b&&infPacket(decoded)==infPacket(x));bytes+=b.size();deltaBytes+=dt.size();rayCount+=x.samples.size();prev=b;nFrames++;
 }
 printf("perception frames=%llu rays_per_frame=%zu zones=%u/%u/%u byte_packets=%llu delta_bytes=%llu 1_4_8_worker_exact=1 exact_decode_and_context=1 elapsed_ms=%.3f\n",(unsigned long long)nFrames,lattice().size(),zones[0],zones[1],zones[2],(unsigned long long)bytes,(unsigned long long)deltaBytes,std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count());
 // Exact input image bytes: arbitrary RGB patterns, dimension checks, lossless
 // full-frame fallback and sparse delta (including zero changes).
 Bytes pix(160*120*3);for(size_t i=0;i<pix.size();i++)pix[i]=uint8_t(i*17+(i/997));auto p=imageRGB(160,120,pix);auto pix2=pix;for(int x=0;x<30;x++)pix2[804+x]=uint8_t(x+1);auto p2=imageRGB(160,120,pix2);auto d=delta(p,p2);assert(imagePixels(applyDelta(p,d),160,120)==pix2);assert(applyDelta(p2,delta(p2,p2))==p2);auto im=sampleImage(p2,160,120);assert(im.size()==lattice().size());for(auto q:im){size_t i=3*(size_t(q.y)*160+q.x);assert(q.rgb.r==pix2[i]&&q.rgb.g==pix2[i+1]&&q.rgb.b==pix2[i+2]);}
 unsigned invalid=0;auto deny=[&](auto fn){try{fn();assert(false);}catch(std::invalid_argument const&){invalid++;}};
 deny([&]{applyDelta(p2,d);});for(auto i:{0,20,28,29,35}){auto bad=d;if(size_t(i)<bad.size()){bad[i]^=127;deny([&]{applyDelta(p,bad);});}}
 auto shortd=d;shortd.pop_back();deny([&]{applyDelta(p,shortd);});auto longd=d;longd.push_back(0);deny([&]{applyDelta(p,longd);});
 deny([&]{decodeCanonical(Bytes{1,2,3});});auto bad=canonical(hidden);bad[110]=7;deny([&]{decodeCanonical(bad);});
 deny([&]{imageRGB(160,121,pix);});deny([&]{imageRGB(UINT32_MAX,UINT32_MAX,pix);});deny([&]{imagePixels(p,120,160);});deny([&]{Eye({0,0,0},{0,0,0});});
 Scene bads;deny([&]{bads.add({0,{0,0,0},{1,1,1},{1,1,1},0});});deny([&]{bads.add({1,{0,0,0},{1,1,1},{1,1,1},NAN});});
 Scene over;over.boxes.resize(maxBoxes+1);deny([&]{observe(over,eye,0);});
 printf("image_rgb_bytes=%zu image_sample_values=%zu sparse_delta_bytes=%zu invalid_inputs_rejected=%u image_exact=1\n",pix.size(),im.size(),d.size(),invalid);
 // Single worker benchmark; no misleading gain from ephemeral thread creation.
 Scene perf;for(int i=0;i<12;i++)for(int j=0;j<10;j++)perf.add({uint32_t(100+i*10+j),{-7.+i*1.2,0.,2.+j*1.9},{-6.6+i*1.2,.5+((i+j)%4)*.25,2.4+j*1.9},{100,120,140},0});
 for(unsigned worker:{1,4,8}){std::vector<double>times;uint64_t h=0;for(int i=0;i<60;i++){auto a=std::chrono::steady_clock::now();auto b=canonical(observe(perf,eye,i,worker));times.push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-a).count());h+=digest(b);}
  std::sort(times.begin(),times.end());printf("host_boxes=120 workers=%u frames=60 median_ms=%.6f p95_ms=%.6f digest_sum=%016llx\n",worker,times[30],times[57],(unsigned long long)h);}
}
