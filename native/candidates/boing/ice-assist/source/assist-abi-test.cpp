#include <cassert>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <array>
extern "C" int hh_init(),hh_step(double,double,double,int,int),hh_reset(),hh_select_generic_ice(int),hh_select_ice_assist(int);
extern "C" const double*hh_ice_assist_metrics();
extern "C" unsigned hh_ice_pcm_count(),hh_ice_pcm_rate();
extern "C" const int16_t*hh_ice_pcm();
extern "C" double* hh_metrics();
extern "C" int hh_draw(int,int),hh_width(),hh_height();extern "C" unsigned*hh_pixels();
uint64_t frame(){assert(hh_draw(1,1));auto*p=hh_pixels();assert(p);uint64_t k=1469598103934665603ull;for(int i=0;i<hh_width()*hh_height();i++){k^=p[i];k*=1099511628211ull;}return k;}
int main(){
 assert(hh_init()&&hh_ice_assist_metrics()==nullptr);
 assert(!hh_select_generic_ice(2)&&!hh_select_ice_assist(2));
 assert(hh_select_ice_assist(1)&&hh_ice_assist_metrics());
 assert(hh_step(0,0,0,480,1)&&hh_ice_pcm_count()==48000);
 uint64_t hash=frame();std::array<double,22> metrics{};memcpy(metrics.data(),hh_metrics(),sizeof(metrics));
 std::array<double,10> control{};memcpy(control.data(),hh_ice_assist_metrics(),sizeof(control));assert(control[3]>0&&control[6]<=.160001&&control[7]<1e-9);
 std::array<int16_t,48000> pcm{};memcpy(pcm.data(),hh_ice_pcm(),sizeof(pcm));assert(hh_reset()&&hh_ice_assist_metrics());
 assert(hh_step(0,0,0,480,1)&&hh_ice_pcm_count()==48000);assert(frame()==hash&&memcmp(metrics.data(),hh_metrics(),sizeof(metrics))==0&&memcmp(control.data(),hh_ice_assist_metrics(),sizeof(control))==0&&memcmp(pcm.data(),hh_ice_pcm(),sizeof(pcm))==0);
 assert(hh_select_ice_assist(0)&&!hh_ice_assist_metrics());
 assert(hh_step(0,0,0,480,1)&&hh_ice_pcm_count()==48000);assert(frame()==0xaddcff579fef6325ull);
 assert(hh_select_generic_ice(0)&&!hh_ice_assist_metrics());assert(hh_step(0,0,0,480,1)&&hh_ice_pcm_count()==0);assert(frame()==0x1bfb54c2aecea851ull);
 printf("Actual native assist Frame hash %016llx, rpm %.9f, TC %.0f, ABS %.0f, max rolling slip %.9f, prediction error %.3g; legacy ICE and original exact. Reset repeat control/PCM/metrics/RGB exact.\n",(unsigned long long)hash,control[0],control[3],control[4],control[6],control[7]);
}
