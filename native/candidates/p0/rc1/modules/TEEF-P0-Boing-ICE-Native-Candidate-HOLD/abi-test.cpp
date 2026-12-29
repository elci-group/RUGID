#include <cassert>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <array>
extern "C" int hh_init(),hh_step(double,double,double,int,int),hh_reset(),hh_select_generic_ice(int);
extern "C" unsigned hh_ice_pcm_count(),hh_ice_pcm_rate();
extern "C" const int16_t*hh_ice_pcm();
extern "C" double* hh_metrics();
extern "C" int hh_draw(int,int),hh_width(),hh_height();extern "C" unsigned*hh_pixels();
uint64_t frame(){assert(hh_draw(1,1));auto*p=hh_pixels();assert(p);uint64_t k=1469598103934665603ull;for(int i=0;i<hh_width()*hh_height();i++){k^=p[i];k*=1099511628211ull;}return k;}
int main(){
 assert(hh_init());assert(hh_step(0,0,0,480,1));assert(hh_ice_pcm_count()==0);
 std::array<double,22> old{};uint64_t oldFrame=frame();memcpy(old.data(),hh_metrics(),sizeof(old));
 assert(hh_select_generic_ice(1)&&hh_ice_pcm_rate()==24000&&hh_ice_pcm_count()==0);
 assert(hh_step(0,0,0,480,1)&&hh_ice_pcm_count()==48000);
 std::array<int16_t,48000> pcm{};memcpy(pcm.data(),hh_ice_pcm(),sizeof(pcm));unsigned nonzero=0;int maxSample=0;for(auto s:pcm){nonzero+=s!=0;maxSample=std::max(maxSample,std::abs(int(s)));}assert(nonzero>40000&&maxSample>1000);
 std::array<double,22> metrics{};uint64_t iceFrame=frame();memcpy(metrics.data(),hh_metrics(),sizeof(metrics));assert(iceFrame!=oldFrame);
 assert(metrics[3]!=old[3]);assert(hh_reset());assert(hh_step(0,0,0,480,1));
 assert(frame()==iceFrame);assert(hh_ice_pcm_count()==48000&&memcmp(pcm.data(),hh_ice_pcm(),sizeof(pcm))==0&&memcmp(metrics.data(),hh_metrics(),sizeof(metrics))==0);
 assert(!hh_select_generic_ice(2));assert(hh_select_generic_ice(0));assert(hh_step(0,0,0,480,1));
 assert(frame()==oldFrame);assert(hh_ice_pcm_count()==0&&memcmp(old.data(),hh_metrics(),sizeof(old))==0);
 printf("Actual 1280x720 native Luminar frame hashes old %016llx / new %016llx exact restore; TexMat samples %.0f / %.0f\n", (unsigned long long)oldFrame,(unsigned long long)iceFrame,old[19],metrics[19]);
 printf("PASS actual hh_init / hh_step / hh_reset: legacy exact restored; 48000 deterministic PCM samples, %u nonzero, peak %d; 24kHz; opt-in reset only. oldU %.9f newU %.9f\n",nonzero,maxSample,old[3],metrics[3]);
}
