#include <cassert>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <array>
extern "C" int hh_init(),hh_step(double,double,double,int,int),hh_reset(),hh_select_generic_ice(int),hh_select_ice_assist(int),hh_select_ice_transmission(int),hh_request_ice_gear(int);
extern "C" const double*hh_ice_assist_metrics(),*hh_ice_transmission_metrics();
extern "C" unsigned hh_ice_pcm_count(),hh_ice_pcm_rate();
extern "C" const int16_t*hh_ice_pcm();extern "C" double*hh_metrics();
extern "C" int hh_draw(int,int),hh_width(),hh_height();extern "C" unsigned*hh_pixels();
uint64_t frame(){assert(hh_draw(1,1));const auto*p=hh_pixels();assert(p);uint64_t hash=1469598103934665603ull;for(int i=0;i<hh_width()*hh_height();i++){hash^=p[i];hash*=1099511628211ull;}return hash;}
struct Result{uint64_t hash;std::array<double,22> metrics;std::array<double,12> trans;std::array<double,10> assist;std::array<int16_t,48000> pcm;};
Result run(){
 assert(hh_ice_transmission_metrics()&&hh_ice_assist_metrics()&&hh_ice_pcm_rate()==24000);
 assert(hh_step(0,0,0,480,1));assert(hh_ice_transmission_metrics()[0]==1);
 assert(!hh_request_ice_gear(7));assert(hh_request_ice_gear(2));
 assert(hh_step(0,0,0,480,1));assert(hh_ice_transmission_metrics()[0]==2&&hh_ice_transmission_metrics()[5]==1);
 assert(hh_request_ice_gear(0));assert(hh_step(0,0,0,120,1));assert(hh_ice_transmission_metrics()[0]==0&&hh_ice_transmission_metrics()[3]==0.);
 assert(hh_request_ice_gear(1));assert(hh_step(0,0,0,480,1));assert(hh_ice_transmission_metrics()[0]==1&&hh_ice_transmission_metrics()[5]==3);
 assert(hh_ice_pcm_count()==48000);
 Result r{};r.hash=frame();memcpy(r.metrics.data(),hh_metrics(),sizeof(r.metrics));memcpy(r.trans.data(),hh_ice_transmission_metrics(),sizeof(r.trans));memcpy(r.assist.data(),hh_ice_assist_metrics(),sizeof(r.assist));memcpy(r.pcm.data(),hh_ice_pcm(),sizeof(r.pcm));return r;
}
int main(){
 assert(hh_init()&&!hh_ice_transmission_metrics());
 assert(!hh_request_ice_gear(1)&&!hh_select_ice_transmission(2));
 assert(hh_select_ice_transmission(1));auto a=run();
 assert(hh_reset());auto b=run();
 assert(a.hash==b.hash&&a.metrics==b.metrics&&a.trans==b.trans&&a.assist==b.assist&&a.pcm==b.pcm);
 assert(hh_select_ice_transmission(0)&&!hh_ice_transmission_metrics()&&hh_ice_assist_metrics());assert(hh_step(0,0,0,480,1)&&hh_ice_pcm_count()==48000);assert(frame()==0xaf0c75288975da89ull);
 assert(hh_select_ice_assist(0)&&!hh_ice_assist_metrics());assert(hh_step(0,0,0,480,1)&&hh_ice_pcm_count()==48000);assert(frame()==0xaddcff579fef6325ull);
 assert(hh_select_generic_ice(0)&&!hh_ice_assist_metrics());assert(hh_step(0,0,0,480,1)&&hh_ice_pcm_count()==0);assert(frame()==0x1bfb54c2aecea851ull);
 printf("Actual hh_step native three shifts incl neutral, 1560 ticks; frame %016llx, speed %.8fm/s, RPM %.6f, shifts %.0f, zero-clutch ticks %.0f, residual %.3g; 48000 sample PCM, exact reset replay; prior assist/ICE/legacy RGB exact. TexMat %.0f samples.\n",(unsigned long long)a.hash,a.metrics[3],a.trans[10],a.trans[5],a.trans[9],a.trans[8],a.metrics[19]);
}
